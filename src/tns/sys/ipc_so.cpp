// IPC (requests to the IOS), SO (sockets) and SSL of a console without a network: no device can
// be opened, so NCD, which is a part of the game, finds no network settings either.
//
// Starting the sockets fails as on a console that finds no network, which the game shows as
// error 51099. NETGetStartupErrorCode does not know "network is down".
// Playing alone in the arena only needs SOInit, which works.
//
// With the settings `multiplayer_mode` = wfc or wiimmfi (tns/wfc.h) SOStartup works, and until SOCleanup the sockets are
// those of this computer (src/tns/net/host_socket.hpp). SSL stays away: these servers are asked over http.

// First, as the SDK headers include it (and with it C++ headers) inside extern "C".
#include <types.h>

#include <revolution/IPC.h>
#include <revolution/SO.h>
#include <revolution/SSL.h>

#include <revolution/OS.h>

#include "../net/host_socket.hpp"

#include <tns/endian.hpp>
#include <tns/wfc.h>

#include <atomic>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {

// NCD takes 0x1B60 bytes of this and panics if they are not there.
ALIGN(32) u8 sIpcBuffer[0x4000];
void* sIpcBufferLo = sIpcBuffer;

std::atomic<bool> sIsSoReady{false};

namespace host = tns::net::host_socket;

static_assert(host::error::ACCES == SO_EACCES && host::error::ADDRINUSE == SO_EADDRINUSE &&
              host::error::ADDRNOTAVAIL == SO_EADDRNOTAVAIL && host::error::AGAIN == SO_EAGAIN &&
              host::error::ALREADY == SO_EALREADY && host::error::BADF == SO_EBADF &&
              host::error::CONNABORTED == SO_ECONNABORTED && host::error::CONNREFUSED == SO_ECONNREFUSED &&
              host::error::CONNRESET == SO_ECONNRESET && host::error::DESTADDRREQ == SO_EDESTADDRREQ &&
              host::error::HOSTUNREACH == SO_EHOSTUNREACH && host::error::INPROGRESS == SO_EINPROGRESS &&
              host::error::INVAL == SO_EINVAL && host::error::IO == SO_EIO && host::error::ISCONN == SO_EISCONN &&
              host::error::MFILE == SO_EMFILE && host::error::MSGSIZE == SO_EMSGSIZE &&
              host::error::NETDOWN == SO_ENETDOWN && host::error::NETUNREACH == SO_ENETUNREACH &&
              host::error::NOBUFS == SO_ENOBUFS && host::error::NOPROTOOPT == SO_ENOPROTOOPT &&
              host::error::NOTCONN == SO_ENOTCONN && host::error::OPNOTSUPP == SO_EOPNOTSUPP &&
              host::error::PIPE == SO_EPIPE && host::error::TIMEDOUT == SO_ETIMEDOUT);
static_assert(host::POLL_READ == SO_POLLRDNORM && host::POLL_WRITE == SO_POLLWRNORM && host::POLL_ERROR == SO_POLLERR &&
              host::POLL_HANGUP == SO_POLLHUP && host::POLL_INVALID == SO_POLLNVAL);
static_assert(sizeof(SOSockAddrIn) == 8 && sizeof(IPAddrEntry) == 12, "the game takes these apart itself");

// Flags of the functions that receive and send
constexpr int FLAG_PEEK = 0x02;
constexpr int FLAG_DONTWAIT = 0x04;

// Options that revolution/SO.h does not name
constexpr int OPTION_REUSEADDR = 0x0004;
constexpr int OPTION_ERROR = 0x1009;
constexpr int OPTION_NODELAY = 0x2001;

constexpr int MAX_ADDRESSES = 8; // of a name

bool isOnline() { return tnsWfcIsActive() != FALSE; }

// Addresses lie in memory in the byte order of the network, as on the console.
bool readAddress(const void* data, host::Endpoint& address) {
    if (data == nullptr) {
        return false;
    }
    SOSockAddrIn in;
    memcpy(&in, data, sizeof(in));
    if (in.len != sizeof(in) || in.family != SO_PF_INET) {
        return false;
    }
    address.ip = tns::bswap32(in.addr.addr);
    address.port = tns::bswap16(in.port);
    return true;
}

SOSockAddrIn makeAddress(const host::Endpoint& address) {
    SOSockAddrIn out;
    out.len = sizeof(out);
    out.family = SO_PF_INET;
    out.port = tns::bswap16(address.port);
    out.addr.addr = tns::bswap32(address.ip);
    return out;
}

// The caller says in `len` how much space there is.
void writeAddress(const host::Endpoint& address, void* data) {
    if (data == nullptr) {
        return;
    }
    const SOSockAddrIn out = makeAddress(address);
    const u8 space = *static_cast<const u8*>(data);
    memcpy(data, &out, space < sizeof(out) ? space : sizeof(out));
}

bool getOption(int level, int name, host::Option& option) {
    if (level == SO_SOL_SOCKET) {
        switch (name) {
        case OPTION_REUSEADDR: option = host::Option::ReuseAddress; return true;
        case SO_SO_SNDBUF: option = host::Option::SendBuffer; return true;
        case SO_SO_RCVBUF: option = host::Option::ReceiveBuffer; return true;
        case OPTION_ERROR: option = host::Option::Error; return true;
        }
    } else if (level == SO_SOL_TCP && name == OPTION_NODELAY) {
        option = host::Option::NoDelay;
        return true;
    }
    return false;
}

// What SOGetAddrInfo gives. The first member is what the caller sees.
struct AddrInfoBlock {
    SOAddrInfo info[MAX_ADDRESSES];
    SOSockAddrIn addresses[MAX_ADDRESSES];
};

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

int SOFinish(void) {
    tnsWfcStop();
    return sIsSoReady.exchange(false) ? SO_SUCCESS : SO_EALREADY;
}

int SOStartup(void) {
    if (!sIsSoReady) {
        return SO_ENETRESET;
    }
    return tnsWfcStart() ? SO_SUCCESS : SO_ERR_LINK_UP_TIMEOUT;
}

int SOCleanup(void) {
    if (!sIsSoReady) {
        return SO_ENETRESET;
    }
    const bool wasOnline = isOnline();
    tnsWfcStop(); // also ends a SOStartup() of another thread that still looks for the server
    return wasOnline ? SO_SUCCESS : SO_EALREADY;
}

// ---- SO: sockets, of which there are none without a server ----

int SOSocket(int family, int type, int) {
    if (!isOnline()) {
        return SO_ENETDOWN;
    }
    if (family != SO_PF_INET) {
        return SO_EAFNOSUPPORT;
    }
    if (type != SO_SOCK_STREAM && type != SO_SOCK_DGRAM) {
        return SO_EPROTONOSUPPORT;
    }
    return host::open(type == SO_SOCK_STREAM);
}

int SOSocket2(int family, int type, int protocol) { return SOSocket(family, type, protocol); }

int SOClose(int s) { return isOnline() ? host::close(s) : SO_EBADF; }
int SOShutdown(int s, int how) { return isOnline() ? host::shutdown(s, how) : SO_EBADF; }
int SOListen(int s, int backlog) { return isOnline() ? host::listen(s, backlog) : SO_EBADF; }

int SOAccept(int s, void* sockAddr) {
    if (!isOnline()) {
        return SO_EBADF;
    }
    host::Endpoint from;
    const int result = host::accept(s, from);
    if (result >= 0) {
        writeAddress(from, sockAddr);
    }
    return result;
}

int SOBind(int s, const void* sockAddr) {
    if (!isOnline()) {
        return SO_EBADF;
    }
    host::Endpoint address;
    return readAddress(sockAddr, address) ? host::bind(s, address) : SO_EINVAL;
}

int SOConnect(int s, const void* sockAddr) {
    if (!isOnline()) {
        return SO_EBADF;
    }
    host::Endpoint address;
    return readAddress(sockAddr, address) ? host::connect(s, address) : SO_EINVAL;
}

int SOGetSockName(int s, void* sockAddr) {
    if (!isOnline()) {
        return SO_EBADF;
    }
    host::Endpoint address;
    const int result = host::getLocalAddress(s, address);
    if (result >= 0) {
        writeAddress(address, sockAddr);
    }
    return result;
}

int SOGetPeerName(int s, void* sockAddr) {
    if (!isOnline()) {
        return SO_EBADF;
    }
    host::Endpoint address;
    const int result = host::getPeerAddress(s, address);
    if (result >= 0) {
        writeAddress(address, sockAddr);
    }
    return result;
}

int SORecvFrom(int s, void* buf, int len, int flags, void* sockFrom) {
    if (!isOnline()) {
        return SO_EBADF;
    }
    host::Endpoint from;
    const int result = host::receive(s, buf, len, (flags & FLAG_PEEK) != 0, (flags & FLAG_DONTWAIT) == 0, &from);
    if (result >= 0) {
        writeAddress(from, sockFrom);
    }
    return result;
}

int SORecv(int s, void* buf, int len, int flags) { return SORecvFrom(s, buf, len, flags, nullptr); }
int SORead(int s, void* buf, int len) { return SORecv(s, buf, len, 0); }

int SOSendTo(int s, const void* buf, int len, int flags, const void* sockTo) {
    if (!isOnline()) {
        return SO_EBADF;
    }
    host::Endpoint to;
    if (sockTo != nullptr && !readAddress(sockTo, to)) {
        return SO_EINVAL;
    }
    return host::send(s, buf, len, (flags & FLAG_DONTWAIT) == 0, sockTo != nullptr ? &to : nullptr);
}

int SOSend(int s, const void* buf, int len, int flags) { return SOSendTo(s, buf, len, flags, nullptr); }
int SOWrite(int s, const void* buf, int len) { return SOSend(s, buf, len, 0); }

int SOFcntl(int s, int cmd, ...) {
    if (!isOnline()) {
        return SO_EBADF;
    }
    if (cmd == SO_F_GETFL) {
        const int isNonBlocking = host::isNonBlocking(s);
        return isNonBlocking > 0 ? SO_O_NONBLOCK : isNonBlocking;
    }
    if (cmd != SO_F_SETFL) {
        return SO_EINVAL;
    }
    va_list list;
    va_start(list, cmd);
    const int value = va_arg(list, int);
    va_end(list);
    return host::setNonBlocking(s, (value & SO_O_NONBLOCK) != 0);
}

int SOSetSockOpt(int s, int level, int optname, const void* optval, int optlen) {
    if (!isOnline()) {
        return SO_EBADF;
    }
    if (level == SO_SOL_SOCKET && optname == SO_BROADCAST) {
        return SO_SUCCESS; // always possible
    }
    host::Option option;
    if (!getOption(level, optname, option)) {
        return SO_ENOPROTOOPT;
    }
    int value;
    if (optval == nullptr || optlen != static_cast<int>(sizeof(value))) {
        return SO_EINVAL;
    }
    memcpy(&value, optval, sizeof(value));
    return host::setOption(s, option, value);
}

int SOGetSockOpt(int s, int level, int optname, void* optval, int* optlen) {
    if (!isOnline()) {
        return SO_EBADF;
    }
    host::Option option;
    if (!getOption(level, optname, option)) {
        return SO_ENOPROTOOPT;
    }
    int value = 0;
    if (optval == nullptr || optlen == nullptr || *optlen < static_cast<int>(sizeof(value))) {
        return SO_EINVAL;
    }
    const int result = host::getOption(s, option, value);
    if (result >= 0) {
        memcpy(optval, &value, sizeof(value));
        *optlen = sizeof(value);
    }
    return result;
}

// The time is in ticks, or below 0 for ever.
int SOPoll(SOPollFD* fds, unsigned nfds, s64 timeout) {
    if (!isOnline()) {
        return SO_EBADF;
    }
    constexpr unsigned MAX_ENTRIES = 64;
    if ((fds == nullptr && nfds > 0) || nfds > MAX_ENTRIES) {
        return SO_EINVAL;
    }
    host::PollEntry entries[MAX_ENTRIES];
    for (unsigned i = 0; i < nfds; i++) {
        entries[i] = {fds[i].fd, fds[i].events, 0};
    }
    const int result = host::poll(entries, static_cast<int>(nfds), timeout < 0 ? -1 : OS_TICKS_TO_MSEC(timeout));
    for (unsigned i = 0; result >= 0 && i < nfds; i++) {
        fds[i].revents = entries[i].revents;
    }
    return result;
}

// ---- SO: addresses ----

// In the byte order of the network. 0: no address.
long SOGetHostID(void) { return isOnline() ? static_cast<long>(tns::bswap32(tns::wfc::getLocalIp())) : 0; }

// As on the console the result is only valid until the next call, but here each thread has its own.
SOHostEnt* SOGetHostByName(const char* name) {
    static thread_local struct {
        SOHostEnt host;
        char name[256];
        char* aliases[1];
        u8* list[MAX_ADDRESSES + 1];
        u32 addresses[MAX_ADDRESSES];
    } result;
    if (!isOnline() || name == nullptr) {
        return nullptr;
    }
    uint32_t ips[MAX_ADDRESSES];
    const int count = tns::wfc::resolve(name, ips, MAX_ADDRESSES);
    if (count <= 0) {
        return nullptr;
    }
    snprintf(result.name, sizeof(result.name), "%s", name);
    result.aliases[0] = nullptr;
    for (int i = 0; i < count; i++) {
        result.addresses[i] = tns::bswap32(ips[i]);
        result.list[i] = reinterpret_cast<u8*>(&result.addresses[i]);
    }
    result.list[count] = nullptr;
    result.host.name = result.name;
    result.host.aliases = result.aliases;
    result.host.addrType = SO_PF_INET;
    result.host.length = sizeof(u32);
    result.host.addrList = result.list;
    return &result.host;
}

SOHostEnt* SOGetHostByAddr(const void*, int, int) { return nullptr; }

// Without names of services, which the game never asks for
int SOGetAddrInfo(const char* nodeName, const char* servName, const SOAddrInfo* hints, SOAddrInfo** res) {
    if (res == nullptr) {
        return isOnline() ? SO_EINVAL : SO_ENETDOWN;
    }
    *res = nullptr;
    if (!isOnline()) {
        return SO_ENETDOWN;
    }
    if (nodeName == nullptr || servName != nullptr) {
        return SO_EINVAL;
    }
    if (hints != nullptr && hints->family == SO_PF_INET6) {
        return SO_EPROTONOSUPPORT;
    }
    uint32_t ips[MAX_ADDRESSES];
    const int count = tns::wfc::resolve(nodeName, ips, MAX_ADDRESSES);
    if (count <= 0) {
        return SO_ENOENT;
    }
    AddrInfoBlock* const block = static_cast<AddrInfoBlock*>(calloc(1, sizeof(AddrInfoBlock)));
    if (block == nullptr) {
        return SO_ENOMEM;
    }
    for (int i = 0; i < count; i++) {
        block->addresses[i] = makeAddress({ips[i], 0});
        SOAddrInfo& info = block->info[i];
        info.family = SO_PF_INET;
        info.sockType = hints != nullptr ? hints->sockType : 0;
        info.protocol = hints != nullptr ? hints->protocol : 0;
        info.addrLen = sizeof(SOSockAddrIn);
        info.addr = &block->addresses[i];
        info.next = i + 1 < count ? &block->info[i + 1] : nullptr;
    }
    *res = block->info;
    return SO_SUCCESS;
}

void SOFreeAddrInfo(SOAddrInfo* head) { free(head); }

// GameSpy uses the number of addresses even after an error, so the value has to be 0.
int SOGetInterfaceOpt(IPInterface*, int level, int optname, void* optval, int* optlen) {
    const int space = optval != nullptr && optlen != nullptr ? *optlen : 0;
    if (space > 0) {
        memset(optval, 0, static_cast<size_t>(space));
    }
    if (!isOnline()) {
        return SO_ENETDOWN;
    }
    if (space <= 0 || level != SO_SOL_CONFIG) {
        return SO_EINVAL;
    }

    u8 mac[6];
    int number = 0;
    IPAddrEntry entry;
    const void* value = &number;
    int size = sizeof(number);
    switch (optname) {
    case SO_CONFIG_ERROR:
        break;
    case SO_CONFIG_LINK_STATE:
    case SO_CONFIG_IP_ADDR_NUMBER:
        number = 1;
        break;
    case SO_CONFIG_MAC_ADDRESS:
        tnsWfcGetMacAddress(mac);
        value = mac;
        size = sizeof(mac);
        break;
    case SO_CONFIG_IP_ADDR_TABLE: {
        // Without the mask of the network, which only searches for other consoles there would need
        const u32 address = tns::bswap32(tns::wfc::getLocalIp());
        memcpy(entry.addr, &address, sizeof(address));
        memset(entry.netMask, 0xFF, sizeof(entry.netMask));
        memset(entry.bcastAddr, 0xFF, sizeof(entry.bcastAddr));
        value = &entry;
        size = sizeof(entry);
        break;
    }
    default:
        return SO_ENOPROTOOPT;
    }
    if (space < size) {
        return SO_EINVAL;
    }
    memcpy(optval, value, static_cast<size_t>(size));
    *optlen = size;
    return SO_SUCCESS;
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

// As on the console the text is only valid until the next call, but here each thread has its own.
char* SOInetNtoA(SOInAddr in) {
    static thread_local char text[16];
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

// ---- SSL: without certificates, see tnsWfcGetUrl ----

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
