#include <revolution/IPC.h>
#include <revolution/OS.h>
#include <revolution/so/SOInternal.h>
#include <revolution/version.h>

#include "revoex/net_mem.h"

#include <stdio.h>
#include <string.h>

// Socket functions. Each one sends a command to the IP stack in the IOS. The name of the file is that of the library in
// its version string.

// Commands of the IP stack
enum {
    NET_IOCTL_SO_BIND = 0x02,
    NET_IOCTL_SO_CLOSE = 0x03,
    NET_IOCTL_SO_CONNECT = 0x04,
    NET_IOCTL_SO_FCNTL = 0x05,
    NET_IOCTL_SO_GETSOCKNAME = 0x07,
    NET_IOCTL_SO_SETSOCKOPT = 0x09,
    NET_IOCTL_SO_POLL = 0x0B,
    NET_IOCTL_SO_RECVFROM = 0x0C,
    NET_IOCTL_SO_SENDTO = 0x0D,
    NET_IOCTL_SO_SHUTDOWN = 0x0E,
    NET_IOCTL_SO_SOCKET = 0x0F,
    NET_IOCTL_SO_GETHOSTID = 0x10,
    NET_IOCTL_SO_GETHOSTBYNAME = 0x11,
    NET_IOCTL_SO_INETATON = 0x15,
    NET_IOCTL_SO_GETADDRINFO = 0x18,
    NET_IOCTL_SO_GETINTERFACEOPT = 0x1C,
};

#define TRANSFER_SIZE_MAX 0x8000
#define SOCK_ADDR_SIZE_MAX 0x1C // for IPv6
#define SOCK_OPT_SIZE_MAX 20
#define ADDR_INFO_MAX 35

#define IS_BAD_SOCK_ADDR(address)                                                                                      \
    ((address)->len > sizeof(SOSockAddrIn) || (address)->len < sizeof(SOSockAddrIn))

typedef struct SocketArgs {
    int af;       // 0x00
    int type;     // 0x04
    int protocol; // 0x08
} SocketArgs;

// Arguments of SOBind and SOConnect
typedef struct SockAddrArgs {
    int socket;                      // 0x00
    int hasAddress;                  // 0x04
    u8 address[SOCK_ADDR_SIZE_MAX]; // 0x08
} SockAddrArgs;

typedef struct FcntlArgs {
    int socket;  // 0x00
    int command; // 0x04
    int value;   // 0x08
} FcntlArgs;

typedef struct ShutdownArgs {
    int socket; // 0x00
    int how;    // 0x04
} ShutdownArgs;

typedef struct RecvArgs {
    int socket; // 0x00
    int flags;  // 0x04
} RecvArgs;

typedef struct SendArgs {
    int socket;                      // 0x00
    int flags;                       // 0x04
    int hasAddress;                  // 0x08
    u8 address[SOCK_ADDR_SIZE_MAX]; // 0x0C
} SendArgs;

typedef struct SetSockOptArgs {
    int socket;                   // 0x00
    int level;                    // 0x04
    int name;                     // 0x08
    int size;                     // 0x0C
    u8 value[SOCK_OPT_SIZE_MAX]; // 0x10
} SetSockOptArgs;

typedef struct InterfaceOptArgs {
    int level; // 0x00
    int name;  // 0x04
} InterfaceOptArgs;

// Answer of the host functions. The IOS counts its addresses from its own copy of this buffer.
typedef struct HostBuffer {
    SOHostEnt host;    // 0x000
    char data[0x330];  // 0x010
    u8* addrList[72]; // 0x340
} HostBuffer;

typedef struct AddrInfoBuffer {
    SOAddrInfo info[ADDR_INFO_MAX];                  // 0x000
    u8 addresses[ADDR_INFO_MAX][SOCK_ADDR_SIZE_MAX]; // 0x460
} AddrInfoBuffer;

RVL_LIB_VERSION(SOCKET, "Jun  9 2009", "12:00:01", "0x4199_60831");

static BOOL sRegistered = FALSE;


static int RecvFrom(const char* funcName, int socket, void* buffer, int size, int flags, SOSockAddr* from);
static int SendTo(const char* funcName, int socket, const void* buffer, int size, int flags,
                       const SOSockAddr* to);

// The IOS can use a buffer in place if it has whole cache lines and lies in the MEM2.
static inline BOOL IsWholeCacheLines(const void* buffer, int size) {
    BOOL result = FALSE;

    if (((u32)buffer & 31) == 0 && size % 32 == 0) {
        result = TRUE;
    }

    return result;
}

static inline BOOL IsMem2(const void* buffer) {
    u32 addr = SOi_PHYSICAL_ADDR(buffer);
    BOOL result = FALSE;

    if (SOi_IS_MEM2(addr)) {
        result = TRUE;
    }

    return result;
}

static inline BOOL IsValidBufferAddr(const void* buffer) {
    BOOL result = TRUE;

    if (SOiIsBufferAddrCheck() && !IsMem2(buffer)) {
        result = FALSE;
    }

    return result;
}

static inline BOOL IsDirectBuffer(const void* buffer, int size) {
    BOOL result = FALSE;

    if (IsWholeCacheLines(buffer, size) && IsValidBufferAddr(buffer)) {
        result = TRUE;
    }

    return result;
}


static inline BOOL IsDirect(const void* buffer, int size) {
    BOOL result = TRUE;

    if (size != 0 && !IsDirectBuffer(buffer, size)) {
        result = FALSE;
    }

    return result;
}

// 0x806A37F4: SOSocket without the registration of the library
int SOSocket2(int af, int type, int protocol) {
    s32 rmFd;
    int result = SOiPrepare(NULL, &rmFd);

    if (result == SO_SUCCESS) {
        SocketArgs* args;

        if (af == SO_PF_INET6) {
            result = SO_EAFNOSUPPORT;
        } else {
            if ((args = SOiAlloc(SO_MEM_COMMAND, SOi_ROUND_UP_32B(sizeof(SocketArgs)))) == NULL) {
                result = SO_ENOMEM;
            } else {
                args->af = af;
                args->type = type;
                args->protocol = protocol;
                result = IOS_Ioctl(rmFd, NET_IOCTL_SO_SOCKET, args, sizeof(SocketArgs), NULL, 0);
                SOiFree(SO_MEM_COMMAND, args, SOi_ROUND_UP_32B(sizeof(SocketArgs)));
            }
        }
        result = SOiConclude(NULL, result);
    }

    return result;
}

int SOSocket(int af, int type, int protocol) {
    if (!sRegistered) {
        OSRegisterVersion(__SOCKETVersion);
        sRegistered = TRUE;
    }

    return SOSocket2(af, type, protocol);
}

int SOClose(int s) {
    s32 rmFd;
    int result = SOiPrepare(NULL, &rmFd);

    if (result == SO_SUCCESS) {
        int* args;

        if ((args = SOiAlloc(SO_MEM_COMMAND, SOi_ROUND_UP_32B(sizeof(int)))) == NULL) {
            result = SO_ENOMEM;
        } else {
            *args = s;
            result = IOS_Ioctl(rmFd, NET_IOCTL_SO_CLOSE, args, sizeof(int), NULL, 0);
            SOiFree(SO_MEM_COMMAND, args, SOi_ROUND_UP_32B(sizeof(int)));
        }
        result = SOiConclude(NULL, result);
    }

    return result;
}

int SOBind(int s, const void* sockAddr) {
    const SOSockAddr* address = sockAddr;
    s32 rmFd;
    int result = SOiPrepare(NULL, &rmFd);

    if (result == SO_SUCCESS) {
        SockAddrArgs* args;

        if (address == NULL || IS_BAD_SOCK_ADDR(address)) {
            result = SO_EINVAL;
        } else {
            if ((args = SOiAlloc(SO_MEM_COMMAND, SOi_ROUND_UP_32B(sizeof(SockAddrArgs)))) == NULL) {
                result = SO_ENOMEM;
            } else {
                args->socket = s;
                args->hasAddress = TRUE;
                NETMemCpy(args->address, address, address->len);
                result = IOS_Ioctl(rmFd, NET_IOCTL_SO_BIND, args, sizeof(SockAddrArgs), NULL, 0);
                SOiFree(SO_MEM_COMMAND, args, SOi_ROUND_UP_32B(sizeof(SockAddrArgs)));
            }
        }
        result = SOiConclude(NULL, result);
    }

    return result;
}

int SOConnect(int s, const void* sockAddr) {
    const SOSockAddr* address = sockAddr;
    s32 rmFd;
    int result = SOiPrepare(NULL, &rmFd);

    if (result == SO_SUCCESS) {
        SockAddrArgs* args;

        if (address == NULL || IS_BAD_SOCK_ADDR(address)) {
            result = SO_EINVAL;
        } else {
            if ((args = SOiAlloc(SO_MEM_COMMAND, SOi_ROUND_UP_32B(sizeof(SockAddrArgs)))) == NULL) {
                result = SO_ENOMEM;
            } else {
                args->socket = s;
                args->hasAddress = TRUE;
                NETMemCpy(args->address, address, address->len);
                result = IOS_Ioctl(rmFd, NET_IOCTL_SO_CONNECT, args, sizeof(SockAddrArgs), NULL, 0);
                SOiFree(SO_MEM_COMMAND, args, SOi_ROUND_UP_32B(sizeof(SockAddrArgs)));
            }
        }
        result = SOiConclude(NULL, result);
    }

    return result;
}

int SOGetSockName(int s, void* sockAddr) {
    s32 rmFd;
    int size;
    int result = SOiPrepare(NULL, &rmFd);

    if (result == SO_SUCCESS) {
        void* block;
        int* args;
        SOSockAddr* out;

        if (sockAddr == NULL || IS_BAD_SOCK_ADDR((SOSockAddr*)sockAddr)) {
            result = SO_EINVAL;
        } else {
            size = SOi_ROUND_UP_32B(SOi_ROUND_UP_32B(sizeof(int)) + ((SOSockAddr*)sockAddr)->len);
            if ((block = SOiAlloc(SO_MEM_COMMAND, size)) == NULL) {
                result = SO_ENOMEM;
            } else {
                args = block;
                out = (SOSockAddr*)((u8*)block + SOi_ROUND_UP_32B(sizeof(int)));
                *args = s;
                NETMemCpy(out, sockAddr, ((SOSockAddr*)sockAddr)->len);
                result = IOS_Ioctl(rmFd, NET_IOCTL_SO_GETSOCKNAME, args, sizeof(int), out, ((SOSockAddr*)sockAddr)->len);
                if (result >= 0) {
                    NETMemCpy(sockAddr, out, out->len);
                }
                SOiFree(SO_MEM_COMMAND, block, size);
            }
        }
        result = SOiConclude(NULL, result);
    }

    return result;
}

int SORecvFrom(int s, void* buf, int len, int flags, void* sockFrom) {
    return RecvFrom(NULL, s, buf, len, flags, sockFrom);
}

int SORecv(int s, void* buf, int len, int flags) {
    return RecvFrom(NULL, s, buf, len, flags, NULL);
}

int SOSendTo(int s, const void* buf, int len, int flags, const void* sockTo) {
    return SendTo(NULL, s, buf, len, flags, sockTo);
}

int SOSend(int s, const void* buf, int len, int flags) {
    return SendTo(NULL, s, buf, len, flags, NULL);
}

int SOFcntl(int s, int cmd, ...) {
    va_list list;
    int value;
    s32 rmFd;
    int result;

    va_start(list, cmd);
    value = va_arg(list, int);
    va_end(list);

    result = SOiPrepare(NULL, &rmFd);
    if (result == SO_SUCCESS) {
        FcntlArgs* args;

        if ((args = SOiAlloc(SO_MEM_COMMAND, SOi_ROUND_UP_32B(sizeof(FcntlArgs)))) == NULL) {
            result = SO_ENOMEM;
        } else {
            args->socket = s;
            args->command = cmd;
            args->value = value;
            result = IOS_Ioctl(rmFd, NET_IOCTL_SO_FCNTL, args, sizeof(FcntlArgs), NULL, 0);
            SOiFree(SO_MEM_COMMAND, args, SOi_ROUND_UP_32B(sizeof(FcntlArgs)));
        }
        result = SOiConclude(NULL, result);
    }

    return result;
}

int SOShutdown(int s, int how) {
    s32 rmFd;
    int result = SOiPrepare(NULL, &rmFd);

    if (result == SO_SUCCESS) {
        ShutdownArgs* args;

        if ((args = SOiAlloc(SO_MEM_COMMAND, SOi_ROUND_UP_32B(sizeof(ShutdownArgs)))) == NULL) {
            result = SO_ENOMEM;
        } else {
            args->socket = s;
            args->how = how;
            result = IOS_Ioctl(rmFd, NET_IOCTL_SO_SHUTDOWN, args, sizeof(ShutdownArgs), NULL, 0);
            SOiFree(SO_MEM_COMMAND, args, SOi_ROUND_UP_32B(sizeof(ShutdownArgs)));
        }
        result = SOiConclude(NULL, result);
    }

    return result;
}

int SOPoll(SOPollFD fds[], unsigned nfds, s64 timeout) {
    s32 rmFd;
    int blockSize;
    int size;
    int result = SOiPrepare(NULL, &rmFd);

    if (result == SO_SUCCESS) {
        s64* args;
        SOPollFD* out;

        if (fds == NULL) {
            result = SO_EINVAL;
        } else {
            size = nfds * sizeof(SOPollFD);
            blockSize = SOi_ROUND_UP_32B(SOi_ROUND_UP_32B(sizeof(s64)) + size);
            if ((args = SOiAlloc(SO_MEM_COMMAND, blockSize)) == NULL) {
                result = SO_ENOMEM;
            } else {
                out = (SOPollFD*)((u8*)args + SOi_ROUND_UP_32B(sizeof(s64)));
                if (timeout <= SO_INFTIM) {
                    NETMemCpy(args, &timeout, sizeof(timeout));
                } else {
                    *args = OS_TICKS_TO_MSEC(timeout);
                }
                NETMemCpy(out, fds, size);
                result = IOS_Ioctl(rmFd, NET_IOCTL_SO_POLL, args, sizeof(s64), out, size);
                if (result >= 0) {
                    NETMemCpy(fds, out, size);
                }
                SOiFree(SO_MEM_COMMAND, args, blockSize);
            }
        }
        result = SOiConclude(NULL, result);
    }

    return result;
}

int SOInetAtoN(const char* cp, SOInAddr* inp) {
    s32 rmFd;
    int isTempRm;
    int blockSize;
    int result = SOiPrepareTempRm(NULL, &rmFd, &isTempRm);

    if (result == SO_SUCCESS) {
        SOInAddr* out;
        char* text;

        if (cp == NULL) {
            result = SO_EINVAL;
        } else {
            blockSize = SOi_ROUND_UP_32B(SOi_ROUND_UP_32B(sizeof(SOInAddr)) + strlen(cp) + 1);
            if ((out = SOiAlloc(SO_MEM_COMMAND, blockSize)) == NULL) {
                result = SO_ENOMEM;
            } else {
                text = (char*)out + SOi_ROUND_UP_32B(sizeof(SOInAddr));
                if (cp != NULL) {
                    strcpy(text, cp);
                }
                result = IOS_Ioctl(rmFd, NET_IOCTL_SO_INETATON, text, strlen(cp), out, sizeof(SOInAddr));
                if (result >= 0 && inp != NULL) {
                    NETMemCpy(inp, out, sizeof(SOInAddr));
                }
                SOiFree(SO_MEM_COMMAND, out, blockSize);
            }
        }
        result = SOiConcludeTempRm(NULL, result, isTempRm);
    }

    return result;
}

char* SOInetNtoA(SOInAddr in) {
    static char text[16];
    const u8* bytes = (const u8*)&in;

    sprintf(text, "%d.%d.%d.%d", bytes[0], bytes[1], bytes[2], bytes[3]);
    return text;
}

u32 SONtoHl(u32 netlong) {
    return netlong;
}

u16 SONtoHs(u16 netshort) {
    return netshort;
}

u32 SOHtoNl(u32 hostlong) {
    return hostlong;
}

u16 SOHtoNs(u16 hostshort) {
    return hostshort;
}

// 0x806A4278: receives data, and the address of the sender if "from" is given
static int RecvFrom(const char* funcName, int socket, void* buffer, int size, int flags, SOSockAddr* from) {
    s32 rmFd;
    int blockSize;
    int result;
    void* data;
    IPCIOVector* vectors;
    RecvArgs* args;
    SOSockAddr* address;
    BOOL isDirect;

    if (size > TRANSFER_SIZE_MAX) {
        size = TRANSFER_SIZE_MAX;
    }

    result = SOiPrepare(funcName, &rmFd);
    if (result == SO_SUCCESS) {
        if (from != NULL && IS_BAD_SOCK_ADDR(from)) {
            result = SO_EINVAL;
        } else if (size < 0 || (size > 0 && buffer == NULL)) {
            result = SO_EINVAL;
        } else {
            isDirect = IsDirect(buffer, size);

            blockSize = SOi_ROUND_UP_32B(SOi_ROUND_UP_32B(sizeof(IPCIOVector) * 3) + SOi_ROUND_UP_32B(sizeof(RecvArgs)) +
                                         (from == NULL ? 0 : from->len));
            vectors = SOiAlloc(SO_MEM_COMMAND, blockSize);
            data = !isDirect ? SOiAlloc(SO_MEM_RECV, SOi_ROUND_UP_32B(size)) : buffer;
            if (vectors == NULL || data == NULL) {
                result = SO_ENOMEM;
            } else {
                args = (RecvArgs*)((u8*)vectors + SOi_ROUND_UP_32B(sizeof(IPCIOVector) * 3));
                address = (SOSockAddr*)((u8*)args + SOi_ROUND_UP_32B(sizeof(RecvArgs)));
                args->socket = socket;
                args->flags = flags;
                vectors[0].base = args;
                vectors[0].length = sizeof(RecvArgs);
                vectors[1].base = data;
                vectors[1].length = size;
                if (from == NULL) {
                    vectors[2].base = NULL;
                    vectors[2].length = 0;
                    result = IOS_Ioctlv(rmFd, NET_IOCTL_SO_RECVFROM, 1, 2, vectors);
                } else {
                    NETMemCpy(address, from, from->len);
                    vectors[2].base = address;
                    vectors[2].length = from->len;
                    result = IOS_Ioctlv(rmFd, NET_IOCTL_SO_RECVFROM, 1, 2, vectors);
                    if (result >= 0) {
                        NETMemCpy(from, address, from->len > address->len ? address->len : from->len);
                    }
                }
                if (result >= 0 && !isDirect) {
                    NETMemCpy(buffer, data, size);
                }
            }

            if (!isDirect) {
                SOiFree(SO_MEM_RECV, data, SOi_ROUND_UP_32B(size));
            }
            SOiFree(SO_MEM_COMMAND, vectors, blockSize);
        }
        result = SOiConclude(funcName, result);
    }

    return result;
}

// 0x806A4530: sends data, to an address if "to" is given
static int SendTo(const char* funcName, int socket, const void* buffer, int size, int flags,
                       const SOSockAddr* to) {
    s32 rmFd;
    int result;
    void* data;
    IPCIOVector* vectors;
    SendArgs* args;
    BOOL isDirect;

    result = SOiPrepare(funcName, &rmFd);
    if (result == SO_SUCCESS) {
        if (to != NULL && IS_BAD_SOCK_ADDR(to)) {
            result = SO_EINVAL;
        } else if (size < 0 || (size > 0 && buffer == NULL)) {
            result = SO_EINVAL;
        } else {
            isDirect = IsDirect(buffer, size);

            vectors = SOiAlloc(SO_MEM_COMMAND,
                               SOi_ROUND_UP_32B(sizeof(IPCIOVector) * 2) + SOi_ROUND_UP_32B(sizeof(SendArgs)));
            data = !isDirect ? SOiAlloc(SO_MEM_SEND, SOi_ROUND_UP_32B(size)) : (void*)buffer;
            if (vectors == NULL || data == NULL) {
                result = SO_ENOMEM;
            } else {
                args = (SendArgs*)((u8*)vectors + SOi_ROUND_UP_32B(sizeof(IPCIOVector) * 2));
                args->socket = socket;
                args->flags = flags;
                if (to == NULL) {
                    args->hasAddress = FALSE;
                } else {
                    args->hasAddress = TRUE;
                    NETMemCpy(args->address, to, to->len);
                }
                if (!isDirect) {
                    NETMemCpy(data, buffer, size);
                }
                vectors[0].base = data;
                vectors[0].length = size;
                vectors[1].base = args;
                vectors[1].length = sizeof(SendArgs);
                result = IOS_Ioctlv(rmFd, NET_IOCTL_SO_SENDTO, 2, 0, vectors);
            }

            if (!isDirect) {
                SOiFree(SO_MEM_SEND, data, SOi_ROUND_UP_32B(size));
            }
            SOiFree(SO_MEM_COMMAND, vectors,
                    SOi_ROUND_UP_32B(sizeof(IPCIOVector) * 2) + SOi_ROUND_UP_32B(sizeof(SendArgs)));
        }
        result = SOiConclude(funcName, result);
    }

    return result;
}

long SOGetHostID(void) {
    s32 rmFd;
    int result;
    long hostId = 0;

    result = SOiPrepare(NULL, &rmFd);
    if (result == SO_SUCCESS) {
        hostId = IOS_Ioctl(rmFd, NET_IOCTL_SO_GETHOSTID, NULL, 0, NULL, 0);
        SOiConclude(NULL, result);
    }

    return hostId;
}

SOHostEnt* SOGetHostByName(const char* name) {
    s32 rmFd;
    int length;
    int blockSize;
    SOHostEnt* host = NULL;
    int result = SOiPrepare(NULL, &rmFd);

    if (result == SO_SUCCESS) {
        int offset;
        u8** address;
        char* text;
        HostBuffer* out;

        if (name == NULL) {
            result = SO_EINVAL;
        } else {
            length = strlen(name);
            blockSize = SOi_ROUND_UP_32B(length + 1);
            text = SOiAlloc(SO_MEM_COMMAND, blockSize);
            out = SOiGetSysWork()->hostBuffer;
            if (text == NULL) {
                result = SO_ENOMEM;
            } else {
                strcpy(text, name);
                result = IOS_Ioctl(rmFd, NET_IOCTL_SO_GETHOSTBYNAME, text, length + 1, out, SOi_HOST_BUFFER_SIZE);
                if (result >= 0) {
                    offset = out->data - out->host.name;
                    for (address = out->addrList; *address != NULL; address++) {
                        *address += offset;
                    }
                    out->host.aliases = (char**)((u8*)out->host.aliases + offset);
                    out->host.name += offset;
                    out->host.addrList = (u8**)((u8*)out->host.addrList + offset);
                    host = &out->host;
                }
                SOiFree(SO_MEM_COMMAND, text, blockSize);
            }
        }
        SOiConclude(NULL, result);
    }

    return host;
}

int SOGetAddrInfo(const char* nodeName, const char* servName, const SOAddrInfo* hints, SOAddrInfo** res) {
    s32 rmFd;
    int result;
    AddrInfoBuffer* out;
    int blockSize;
    SOAddrInfo* info;
    char* node;
    char* serv;
    IPCIOVector* vectors;
    u8* address;
    SOAddrInfo* hintsIn;

    result = SOiPrepare(NULL, &rmFd);
    if (result == SO_SUCCESS) {
        // The size of the service is taken from the name of the node, here and below.
        blockSize = SOi_ROUND_UP_32B(SOi_ROUND_UP_32B(sizeof(IPCIOVector) * 4) +
                                     SOi_ROUND_UP_32B(nodeName == NULL ? 0 : strlen(nodeName) + 1) +
                                     SOi_ROUND_UP_32B(servName == NULL ? 0 : strlen(nodeName) + 1) +
                                     SOi_ROUND_UP_32B(sizeof(SOAddrInfo)));
        if ((vectors = SOiAlloc(SO_MEM_COMMAND, blockSize)) == NULL) {
            result = SO_ENOMEM;
        } else {
            if ((out = SOiAlloc(SO_MEM_ADDR_INFO, SOi_ROUND_UP_32B(sizeof(AddrInfoBuffer)))) == NULL) {
                SOiFree(SO_MEM_COMMAND, vectors, blockSize);
                result = SO_ENOMEM;
            } else {
                node = (char*)vectors + SOi_ROUND_UP_32B(sizeof(IPCIOVector) * 4);
                serv = node + SOi_ROUND_UP_32B(nodeName == NULL ? 0 : strlen(nodeName) + 1);
                hintsIn = (SOAddrInfo*)(serv + SOi_ROUND_UP_32B(servName == NULL ? 0 : strlen(nodeName) + 1));

                if (nodeName != NULL) {
                    strcpy(node, nodeName);
                }
                vectors[0].base = nodeName != NULL ? node : NULL;
                vectors[0].length = nodeName == NULL ? 0 : strlen(nodeName);

                if (servName != NULL) {
                    strcpy(serv, servName);
                }
                vectors[1].base = servName != NULL ? serv : NULL;
                vectors[1].length = servName == NULL ? 0 : strlen(servName);

                if (hints != NULL) {
                    NETMemCpy(hintsIn, hints, sizeof(SOAddrInfo));
                } else {
                    NETMemSet(hintsIn, 0, sizeof(SOAddrInfo));
                }
                if (hintsIn->family == 0) {
                    hintsIn->family = SO_PF_INET;
                }

                if (hintsIn->family == SO_PF_INET6) {
                    *res = NULL;
                    result = SO_EPROTONOSUPPORT;
                    SOiFree(SO_MEM_ADDR_INFO, out, SOi_ROUND_UP_32B(sizeof(AddrInfoBuffer)));
                } else {
                    vectors[2].base = hintsIn;
                    vectors[2].length = sizeof(SOAddrInfo);
                    vectors[3].base = out;
                    vectors[3].length = sizeof(AddrInfoBuffer);
                    result = IOS_Ioctlv(rmFd, NET_IOCTL_SO_GETADDRINFO, 3, 1, vectors);
                    if (result >= 0) {
                        *res = out->info;
                        address = out->addresses[0];
                        for (info = out->info; info != NULL; info = info->next) {
                            info->addr = address;
                            if (info->next != NULL) {
                                info->next = info + 1;
                            }
                            address += SOCK_ADDR_SIZE_MAX;
                        }
                    } else {
                        *res = NULL;
                        SOiFree(SO_MEM_ADDR_INFO, out, SOi_ROUND_UP_32B(sizeof(AddrInfoBuffer)));
                    }
                }
                SOiFree(SO_MEM_COMMAND, vectors, blockSize);
            }
        }
        result = SOiConclude(NULL, result);
    }

    return result;
}

void SOFreeAddrInfo(SOAddrInfo* head) {
    BOOL enabled = OSDisableInterrupts();

    if (SOiIsInitialized() == TRUE && head != NULL) {
        SOiFree(SO_MEM_ADDR_INFO, head, SOi_ROUND_UP_32B(sizeof(AddrInfoBuffer)));
    }
    OSRestoreInterrupts(enabled);
}

int SOSetSockOpt(int s, int level, int optname, const void* optval, int optlen) {
    s32 rmFd;
    int result = SOiPrepare(NULL, &rmFd);

    if (result == SO_SUCCESS) {
        SetSockOptArgs* args;

        if (optlen < 0 || optlen > SOCK_OPT_SIZE_MAX) {
            result = SO_EINVAL;
        } else {
            if ((args = SOiAlloc(SO_MEM_COMMAND, SOi_ROUND_UP_32B(sizeof(SetSockOptArgs)))) == NULL) {
                result = SO_ENOMEM;
            } else {
                args->socket = s;
                args->level = level;
                args->name = optname;
                args->size = optlen;
                if (optval != NULL) {
                    NETMemCpy(args->value, optval, optlen);
                } else {
                    NETMemSet(args->value, 0, optlen);
                }
                result = IOS_Ioctl(rmFd, NET_IOCTL_SO_SETSOCKOPT, args, sizeof(SetSockOptArgs), NULL, 0);
                SOiFree(SO_MEM_COMMAND, args, SOi_ROUND_UP_32B(sizeof(SetSockOptArgs)));
            }
        }
        result = SOiConclude(NULL, result);
    }

    return result;
}

static inline BOOL IsBadOptLen(const int* optlen) {
    BOOL result = FALSE;

    if (optlen == NULL || *optlen < 0) {
        result = TRUE;
    }

    return result;
}

static inline int GetOptLen(const int* optlen) {
    return IsBadOptLen(optlen) ? 0 : *optlen;
}

int SOGetInterfaceOpt(IPInterface* interface, int level, int optname, void* optval, int* optlen) {
    s32 rmFd;
    int isTempRm;
    int blockSize;
    int result;
    void* block;
    IPCIOVector* vectors;
    InterfaceOptArgs* args;
    int* size;
    void* value;

    result = SOiPrepareTempRm(NULL, &rmFd, &isTempRm);
    if (result == SO_SUCCESS) {
        if (optname == SO_CONFIG_FILTER_INPUT || optname == SO_CONFIG_FILTER_OUTPUT) {
            result = SO_EINVAL;
        } else {
            blockSize = SOi_ROUND_UP_32B(SOi_ROUND_UP_32B(sizeof(IPCIOVector) * 3) +
                                         SOi_ROUND_UP_32B(sizeof(InterfaceOptArgs)) + SOi_ROUND_UP_32B(sizeof(int)) +
                                         GetOptLen(optlen));
            if ((block = SOiAlloc(SO_MEM_COMMAND, blockSize)) == NULL) {
                result = SO_ENOMEM;
            } else {
                vectors = block;
                args = (InterfaceOptArgs*)((u8*)block + SOi_ROUND_UP_32B(sizeof(IPCIOVector) * 3));
                size = (int*)((u8*)args + SOi_ROUND_UP_32B(sizeof(InterfaceOptArgs)));
                value = (u8*)size + SOi_ROUND_UP_32B(sizeof(int));

                args->level = level;
                args->name = optname;
                *size = GetOptLen(optlen);
                vectors[0].base = args;
                vectors[0].length = sizeof(InterfaceOptArgs);
                vectors[1].base = value;
                vectors[1].length = GetOptLen(optlen);
                vectors[2].base = size;
                vectors[2].length = sizeof(int);
                result = IOS_Ioctlv(rmFd, NET_IOCTL_SO_GETINTERFACEOPT, 1, 2, vectors);
                if (result >= 0 && optlen != NULL) {
                    if (*optlen >= *size) {
                        if (optval != NULL) {
                            NETMemCpy(optval, value, *size);
                        }
                        *optlen = *size;
                    } else {
                        *optlen = *size;
                        result = SO_EINVAL;
                    }
                }
                SOiFree(SO_MEM_COMMAND, block, blockSize);
            }
        }
        result = SOiConcludeTempRm(NULL, result, isTempRm);
    }

    return result;
}
