// IPC (requests to the IOS), SO (sockets) and SSL of a console without a network: no device can
// be opened, so NCD, which is a part of the game, finds no network settings either.
//
// Starting the sockets fails as on a console that finds no network, which the game shows as
// error 51099. NETGetStartupErrorCode does not know "network is down".
// Playing alone in the arena only needs SOInit, which works.

// First, as the SDK headers include it (and with it C++ headers) inside extern "C".
#include <types.h>

#include <revolution/IPC.h>
#include <revolution/SO.h>
#include <revolution/SSL.h>

#include <tns/endian.hpp>

#include <atomic>
#include <stdio.h>
#include <string.h>

namespace {

// NCD takes 0x1B60 bytes of this and panics if they are not there.
ALIGN(32) u8 sIpcBuffer[0x4000];
void* sIpcBufferLo = sIpcBuffer;

std::atomic<bool> sIsSoReady{false};

} // namespace

extern "C" {

// ---- IPC ----

void* IPCGetBufferLo(void) { return sIpcBufferLo; }
void* IPCGetBufferHi(void) { return sIpcBuffer + sizeof(sIpcBuffer); }
void IPCSetBufferLo(void* lo) { sIpcBufferLo = lo; }

// NCD tells this error, a missing device, from the others.
s32 IOS_Open(const char*, IPCOpenMode) { return IPC_RESULT_NOEXISTS_INTERNAL; }
s32 IOS_Close(s32) { return IPC_RESULT_INVALID_INTERNAL; }
s32 IOS_Ioctl(s32, s32, void*, s32, void*, s32) { return IPC_RESULT_INVALID_INTERNAL; }
s32 IOS_Ioctlv(s32, s32, s32, s32, IPCIOVector*) { return IPC_RESULT_INVALID_INTERNAL; }

// ---- SO: state of the library ----

int SOInit(const SOLibraryConfig* config) {
    if (config == nullptr || config->alloc == nullptr || config->free == nullptr) {
        return SO_EINVAL;
    }
    return sIsSoReady.exchange(true) ? SO_EALREADY : SO_SUCCESS;
}

int SOFinish(void) { return sIsSoReady.exchange(false) ? SO_SUCCESS : SO_EALREADY; }

int SOStartup(void) { return sIsSoReady ? SO_ERR_LINK_UP_TIMEOUT : SO_ENETRESET; }

// It never started
int SOCleanup(void) { return sIsSoReady ? SO_EALREADY : SO_ENETRESET; }

// ---- SO: sockets, of which there are none ----

int SOSocket(int, int, int) { return SO_ENETDOWN; }
int SOSocket2(int, int, int) { return SO_ENETDOWN; }
int SOClose(int) { return SO_EBADF; }
int SOShutdown(int, int) { return SO_EBADF; }
int SOBind(int, const void*) { return SO_EBADF; }
int SOConnect(int, const void*) { return SO_EBADF; }
int SOGetSockName(int, void*) { return SO_EBADF; }
int SORecv(int, void*, int, int) { return SO_EBADF; }
int SORecvFrom(int, void*, int, int, void*) { return SO_EBADF; }
int SOSend(int, const void*, int, int) { return SO_EBADF; }
int SOSendTo(int, const void*, int, int, const void*) { return SO_EBADF; }
int SOFcntl(int, int, ...) { return SO_EBADF; }
int SOSetSockOpt(int, int, int, const void*, int) { return SO_EBADF; }
int SOPoll(SOPollFD*, unsigned, s64) { return SO_EBADF; }

// ---- SO: addresses ----

long SOGetHostID(void) { return 0; } // no address
SOHostEnt* SOGetHostByName(const char*) { return nullptr; }
SOHostEnt* SOGetHostByAddr(const void*, int, int) { return nullptr; }

int SOGetAddrInfo(const char*, const char*, const SOAddrInfo*, SOAddrInfo** res) {
    if (res != nullptr) {
        *res = nullptr;
    }
    return SO_ENETDOWN;
}

void SOFreeAddrInfo(SOAddrInfo*) {}

// GameSpy uses the number of addresses even after an error, so the value has to be 0.
int SOGetInterfaceOpt(IPInterface*, int, int, void* optval, int* optlen) {
    if (optval != nullptr && optlen != nullptr && *optlen > 0) {
        memset(optval, 0, static_cast<size_t>(*optlen));
    }
    return SO_ENETDOWN;
}

// Not 0 if the text is an address like "192.168.0.1". The address is in network byte order.
int SOInetAtoN(const char* cp, SOInAddr* inp) {
    if (cp == nullptr) {
        return 0;
    }

    u8 bytes[4];
    for (int i = 0; i < 4; i++) {
        if (i > 0 && *cp++ != '.') {
            return 0;
        }
        u32 value = 0;
        int digits = 0;
        for (; *cp >= '0' && *cp <= '9' && digits < 3; cp++, digits++) {
            value = value * 10 + static_cast<u32>(*cp - '0');
        }
        if (digits == 0 || value > 0xFF) {
            return 0;
        }
        bytes[i] = static_cast<u8>(value);
    }
    if (*cp != '\0') {
        return 0;
    }

    if (inp != nullptr) {
        memcpy(&inp->addr, bytes, sizeof(bytes));
    }
    return 1;
}

// As on the console the text is only valid until the next call.
char* SOInetNtoA(SOInAddr in) {
    static char text[16];
    u8 bytes[4];
    memcpy(bytes, &in.addr, sizeof(bytes));
    snprintf(text, sizeof(text), "%d.%d.%d.%d", bytes[0], bytes[1], bytes[2], bytes[3]);
    return text;
}

// The console has the byte order of the network, a PC does not.
u32 SONtoHl(u32 netlong) { return tns::bswap32(netlong); }
u16 SONtoHs(u16 netshort) { return tns::bswap16(netshort); }
u32 SOHtoNl(u32 hostlong) { return tns::bswap32(hostlong); }
u16 SOHtoNs(u16 hostshort) { return tns::bswap16(hostshort); }

// ---- SSL ----

int SSLNew(u32, const char*) { return SSL_EFAILED; }
int SSLConnect(int, int) { return SSL_EFAILED; }
int SSLDoHandshake(int) { return SSL_EFAILED; }
int SSLRead(int, char*, size_t) { return SSL_EFAILED; }
int SSLWrite(int, const char*, size_t) { return SSL_EFAILED; }
int SSLShutdown(int) { return SSL_EFAILED; }
int SSLSetClientCert(int, const char*, size_t, const char*, size_t) { return SSL_EFAILED; }
int SSLSetRootCA(int, const char*, size_t) { return SSL_EFAILED; }
int SSLSetBuiltinClientCert(int, int) { return SSL_EFAILED; }
int SSLSetBuiltinRootCA(int, int) { return SSL_EFAILED; }

} // extern "C"
