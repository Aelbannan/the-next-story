#include <revolution/IPC.h>
#include <revolution/OS.h>
#include <revolution/SSL.h>
#include <revolution/ssl/SSLInternal.h>
#include <revolution/version.h>

#include <string.h>

// SSL connections. Each function sends a command to the device in the IOS. The name of the file is that of the library
// in its version string.

#define SSL_DEVICE "/dev/net/ssl"

#define HOST_NAME_SIZE 256
#define READ_SIZE_MAX 0x8000
#define CERT_SIZE_MAX 0x1000

// Commands of the SSL device
enum {
    SSL_IOCTLV_NEW = 1,
    SSL_IOCTLV_CONNECT = 2,
    SSL_IOCTLV_DO_HANDSHAKE = 3,
    SSL_IOCTLV_READ = 4,
    SSL_IOCTLV_WRITE = 5,
    SSL_IOCTLV_SHUTDOWN = 6,
    SSL_IOCTLV_SET_CLIENT_CERT = 7,
    SSL_IOCTLV_SET_ROOT_CA = 10,
    SSL_IOCTLV_SET_BUILTIN_ROOT_CA = 13,
    SSL_IOCTLV_SET_BUILTIN_CLIENT_CERT = 14,
};

RVL_LIB_VERSION(SSL, "May 12 2009", "09:12:41", "0x4199_60831");

static BOOL sRegistered = FALSE;
static BOOL sIsCertInitialized = FALSE;

static OSMutex sCertMutex;
static u8 sClientCert[CERT_SIZE_MAX] ALIGN(32);
static u8 sClientKey[CERT_SIZE_MAX] ALIGN(32);
static u8 sRootCa[CERT_SIZE_MAX] ALIGN(32);

static inline u32 GetHostNameLength(const char* host) {
    u32 i;
    const char* p = host;

    for (i = 0; i < HOST_NAME_SIZE && *p != '\0'; i++, p++) {
    }

    return p - host;
}

int SSLNew(u32 verifyOption, const char* host) {
    IPCIOVector vectors[3] ALIGN(32);
    s32 result[8] ALIGN(32);
    u32 option[8] ALIGN(32);
    char name[HOST_NAME_SIZE] ALIGN(32);
    s32 fd;
    u32 length;

    fd = IOS_Open(SSL_DEVICE, IPC_OPEN_NONE);

    if (!sRegistered) {
        OSRegisterVersion(__SSLVersion);
        sRegistered = TRUE;
    }

    if (fd < 0) {
        return SSL_EFAILED;
    }

    length = GetHostNameLength(host);
    if (length == 0) {
        return SSL_EFAILED;
    }

    memset(name, 0, sizeof(name));
    if (length > HOST_NAME_SIZE) {
        length = HOST_NAME_SIZE;
    }
    memcpy(name, host, length);

    result[0] = SSL_EFAILED;
    option[0] = verifyOption;
    vectors[0].base = result;
    vectors[0].length = sizeof(result);
    vectors[1].base = option;
    vectors[1].length = sizeof(option);
    vectors[2].base = name;
    vectors[2].length = sizeof(name);
    IOS_Ioctlv(fd, SSL_IOCTLV_NEW, 1, 2, vectors);
    IOS_Close(fd);

    return *(s32*)vectors[0].base;
}

int SSLConnect(int ssl, int socket) {
    IPCIOVector vectors[3] ALIGN(32);
    s32 id[8] ALIGN(32);
    s32 socketId[8] ALIGN(32);
    s32 result[8] ALIGN(32);
    s32 fd = IOS_Open(SSL_DEVICE, IPC_OPEN_NONE);

    if (fd < 0) {
        return SSL_EFAILED;
    }

    id[0] = ssl;
    socketId[0] = socket;
    result[0] = SSL_EFAILED;
    vectors[0].base = result;
    vectors[0].length = sizeof(result);
    vectors[1].base = id;
    vectors[1].length = sizeof(id);
    vectors[2].base = socketId;
    vectors[2].length = sizeof(socketId);
    IOS_Ioctlv(fd, SSL_IOCTLV_CONNECT, 1, 2, vectors);
    IOS_Close(fd);

    return result[0];
}

int SSLDoHandshake(int ssl) {
    IPCIOVector vectors[2] ALIGN(32);
    s32 id ALIGN(32);
    s32 result ALIGN(32);
    s32 fd = IOS_Open(SSL_DEVICE, IPC_OPEN_NONE);

    if (fd < 0) {
        return SSL_EFAILED;
    }

    id = ssl;
    result = SSL_EFAILED;
    vectors[0].base = &result;
    vectors[0].length = 32;
    vectors[1].base = &id;
    vectors[1].length = 32;
    IOS_Ioctlv(fd, SSL_IOCTLV_DO_HANDSHAKE, 1, 1, vectors);
    IOS_Close(fd);

    return result;
}

static inline s32 ReadBlock(s32 fd, int ssl, void* buffer, u32 size) {
    IPCIOVector vectors[3] ALIGN(32);
    s32 id[8] ALIGN(32);
    s32 result[8] ALIGN(32);

    id[0] = ssl;
    result[0] = SSL_EFAILED;
    vectors[0].base = result;
    vectors[0].length = sizeof(result);
    vectors[1].base = buffer;
    vectors[1].length = size;
    vectors[2].base = id;
    vectors[2].length = sizeof(id);
    IOS_Ioctlv(fd, SSL_IOCTLV_READ, 2, 1, vectors);

    return result[0];
}

static inline s32 WriteBlock(s32 fd, int ssl, const void* buffer, u32 size) {
    IPCIOVector vectors[3] ALIGN(32);
    s32 id[8] ALIGN(32);
    s32 result[8] ALIGN(32);

    id[0] = ssl;
    result[0] = SSL_EFAILED;
    vectors[0].base = result;
    vectors[0].length = sizeof(result);
    vectors[1].base = id;
    vectors[1].length = sizeof(id);
    vectors[2].base = (void*)buffer;
    vectors[2].length = size;
    IOS_Ioctlv(fd, SSL_IOCTLV_WRITE, 1, 2, vectors);

    return result[0];
}

int SSLRead(int ssl, char* buffer, size_t size) {
    u8 block[32] ALIGN(32);
    s32 fd = IOS_Open(SSL_DEVICE, IPC_OPEN_NONE);
    s32 result;
    u32 head;
    s32 total;

    result = SSL_EFAILED;
    if (fd < 0) {
        return SSL_EFAILED;
    }

    if (size > READ_SIZE_MAX) {
        size = READ_SIZE_MAX;
    }

    if (((u32)buffer & 31) != 0) {
        head = 32 - ((u32)buffer & 31);
    } else {
        head = 0;
    }
    total = 0;
    memset(block, 0, sizeof(block));
    if (head != 0) {
        if (head > size) {
            head = size;
        }
        result = ReadBlock(fd, ssl, block, head);
        if (result > 0) {
            total = result;
            memcpy(buffer, block, result);
            if (result < head) {
                IOS_Close(fd);
                return total;
            }
            buffer += result;
            size -= result;
        } else {
            IOS_Close(fd);
            return result;
        }
    }

    if (size != 0) {
        u32 part = size & ~31;
        if (part != 0) {
            result = ReadBlock(fd, ssl, buffer, part);
            if (result > 0) {
                total += result;
                if (result < part) {
                    IOS_Close(fd);
                    return total;
                }
                buffer += result;
                size -= result;
            } else {
                IOS_Close(fd);
                if (total > 0) {
                    return total;
                }
                return result;
            }
        }
    }

    if (size != 0) {
        u32 part = size & 31;
        if (part != 0) {
            memset(block, 0, sizeof(block));
            result = ReadBlock(fd, ssl, block, part);
            if (result > 0) {
                total += result;
                memcpy(buffer, block, result);
            } else {
                IOS_Close(fd);
                if (total > 0) {
                    return total;
                }
                return result;
            }
        }
    }

    if (total > 0) {
        result = total;
    }
    IOS_Close(fd);
    return result;
}

int SSLWrite(int ssl, const char* data, size_t size) {
    u8 block[32] ALIGN(32);
    s32 fd = IOS_Open(SSL_DEVICE, IPC_OPEN_NONE);
    s32 result;
    u32 head;
    s32 total;

    result = SSL_EFAILED;
    if (fd < 0) {
        return SSL_EFAILED;
    }

    if (((u32)data & 31) != 0) {
        head = 32 - ((u32)data & 31);
    } else {
        head = 0;
    }
    total = 0;
    memset(block, 0, sizeof(block));
    if (head != 0) {
        if (head > size) {
            head = size;
        }
        memcpy(block, data, head);
        result = WriteBlock(fd, ssl, block, head);
        if (result > 0) {
            total = result;
            if (result < head) {
                IOS_Close(fd);
                return result;
            }
            data += result;
            size -= result;
        } else {
            IOS_Close(fd);
            return result;
        }
    }

    if (size != 0) {
        u32 part = size & ~31;
        if (part != 0) {
            result = WriteBlock(fd, ssl, data, part);
            if (result > 0) {
                total += result;
                if (result < part) {
                    IOS_Close(fd);
                    return total;
                }
                data += result;
                size -= result;
            } else {
                IOS_Close(fd);
                if (total > 0) {
                    return total;
                }
                return result;
            }
        }
    }

    if (size != 0) {
        u32 part = size & 31;
        if (part != 0) {
            memset(block, 0, sizeof(block));
            memcpy(block, data, part);
            result = WriteBlock(fd, ssl, block, part);
            if (result > 0) {
                total += result;
            } else {
                IOS_Close(fd);
                if (total > 0) {
                    return total;
                }
                return result;
            }
        }
    }

    if (total > 0) {
        result = total;
    }
    IOS_Close(fd);
    return result;
}

int SSLShutdown(int ssl) {
    IPCIOVector vectors[2] ALIGN(32);
    s32 id ALIGN(32);
    s32 result ALIGN(32);
    s32 fd = IOS_Open(SSL_DEVICE, IPC_OPEN_NONE);

    if (fd < 0) {
        return SSL_EFAILED;
    }

    id = ssl;
    result = SSL_EFAILED;
    vectors[0].base = &result;
    vectors[0].length = 32;
    vectors[1].base = &id;
    vectors[1].length = 32;
    IOS_Ioctlv(fd, SSL_IOCTLV_SHUTDOWN, 1, 1, vectors);
    IOS_Close(fd);

    return result;
}

static inline void InitCertBuffers(void) {
    BOOL enabled = OSDisableInterrupts();

    if (!sIsCertInitialized) {
        SSL_InitMutex(&sCertMutex);
        memset(sClientCert, 0, sizeof(sClientCert));
        memset(sClientKey, 0, sizeof(sClientKey));
        memset(sRootCa, 0, sizeof(sRootCa));
        sIsCertInitialized = TRUE;
    }
    OSRestoreInterrupts(enabled);
}

int SSLSetClientCert(int ssl, const char* cert, size_t certSize, const char* key, size_t keySize) {
    IPCIOVector vectors[4] ALIGN(32);
    s32 result[8] ALIGN(32);
    s32 id[8] ALIGN(32);
    s32 fd = IOS_Open(SSL_DEVICE, IPC_OPEN_NONE);

    if (fd < 0) {
        return SSL_EFAILED;
    }

    InitCertBuffers();
    SSL_LockMutex(&sCertMutex);
    memcpy(sClientCert, cert, certSize);
    memcpy(sClientKey, key, keySize);

    result[0] = SSL_EFAILED;
    id[0] = ssl;
    vectors[0].base = result;
    vectors[0].length = sizeof(result);
    vectors[1].base = id;
    vectors[1].length = sizeof(id);
    vectors[2].base = sClientCert;
    vectors[2].length = certSize;
    vectors[3].base = sClientKey;
    vectors[3].length = keySize;
    IOS_Ioctlv(fd, SSL_IOCTLV_SET_CLIENT_CERT, 1, 3, vectors);
    SSL_UnlockMutex(&sCertMutex);
    IOS_Close(fd);

    return result[0];
}

int SSLSetRootCA(int ssl, const char* cert, size_t certSize) {
    IPCIOVector vectors[3] ALIGN(32);
    s32 result[8] ALIGN(32);
    s32 id[8] ALIGN(32);
    s32 fd = IOS_Open(SSL_DEVICE, IPC_OPEN_NONE);

    if (fd < 0) {
        return SSL_EFAILED;
    }

    InitCertBuffers();
    SSL_LockMutex(&sCertMutex);
    memcpy(sRootCa, cert, certSize);

    id[0] = ssl;
    result[0] = SSL_EFAILED;
    vectors[0].base = result;
    vectors[0].length = sizeof(result);
    vectors[1].base = id;
    vectors[1].length = sizeof(id);
    vectors[2].base = sRootCa;
    vectors[2].length = certSize;
    IOS_Ioctlv(fd, SSL_IOCTLV_SET_ROOT_CA, 1, 2, vectors);
    SSL_UnlockMutex(&sCertMutex);
    IOS_Close(fd);

    return result[0];
}

int SSLSetBuiltinRootCA(int ssl, int index) {
    IPCIOVector vectors[3] ALIGN(32);
    s32 result[8] ALIGN(32);
    s32 id[8] ALIGN(32);
    s32 certIndex[8] ALIGN(32);
    s32 fd = IOS_Open(SSL_DEVICE, IPC_OPEN_NONE);

    if (fd < 0) {
        return SSL_EFAILED;
    }

    id[0] = ssl;
    result[0] = SSL_EFAILED;
    certIndex[0] = index;
    vectors[0].base = result;
    vectors[0].length = sizeof(result);
    vectors[1].base = id;
    vectors[1].length = sizeof(id);
    vectors[2].base = certIndex;
    vectors[2].length = sizeof(certIndex);
    IOS_Ioctlv(fd, SSL_IOCTLV_SET_BUILTIN_ROOT_CA, 1, 2, vectors);
    IOS_Close(fd);

    return result[0];
}

int SSLSetBuiltinClientCert(int ssl, int index) {
    IPCIOVector vectors[3] ALIGN(32);
    s32 result[8] ALIGN(32);
    s32 id[8] ALIGN(32);
    s32 certIndex[8] ALIGN(32);
    s32 fd = IOS_Open(SSL_DEVICE, IPC_OPEN_NONE);

    if (fd < 0) {
        return SSL_EFAILED;
    }

    id[0] = ssl;
    result[0] = SSL_EFAILED;
    certIndex[0] = index;
    vectors[0].base = result;
    vectors[0].length = sizeof(result);
    vectors[1].base = id;
    vectors[1].length = sizeof(id);
    vectors[2].base = certIndex;
    vectors[2].length = sizeof(certIndex);
    IOS_Ioctlv(fd, SSL_IOCTLV_SET_BUILTIN_CLIENT_CERT, 1, 2, vectors);
    IOS_Close(fd);

    return result[0];
}
