// See udp_socket.hpp.

#include "udp_socket.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <system_error>
#include <thread>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace tns {
namespace net {
namespace {

#ifdef _WIN32
// Winsock counts its users, so every one that needs it has one of these.
class Winsock {
public:
    Winsock() {
        WSADATA data;
        mStarted = WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }
    ~Winsock() {
        if (mStarted) {
            WSACleanup();
        }
    }
    Winsock(const Winsock&) = delete;
    Winsock& operator=(const Winsock&) = delete;
    bool isStarted() const { return mStarted; }

private:
    bool mStarted = false;
};

// mstcpip.h, which some SDKs of MinGW lack
constexpr DWORD UDP_CONNRESET = _WSAIOW(IOC_VENDOR, 12);

int getLastError() { return WSAGetLastError(); }
#else
int getLastError() { return errno; }
#endif

sockaddr_in toNative(const Address& address) {
    sockaddr_in native;
    std::memset(&native, 0, sizeof(native));
    native.sin_family = AF_INET;
    native.sin_addr.s_addr = htonl(address.ip);
    native.sin_port = htons(address.port);
    return native;
}

uint32_t resolve(const std::string& name) {
    addrinfo hints;
    std::memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo* found = nullptr;
    if (getaddrinfo(name.c_str(), nullptr, &hints, &found) != 0) {
        return 0;
    }
    uint32_t ip = 0;
    for (const addrinfo* it = found; it != nullptr && ip == 0; it = it->ai_next) {
        if (it->ai_family == AF_INET && it->ai_addrlen >= sizeof(sockaddr_in)) {
            sockaddr_in native;
            std::memcpy(&native, it->ai_addr, sizeof(native));
            ip = ntohl(native.sin_addr.s_addr);
        }
    }
    freeaddrinfo(found);
    return ip;
}

} // namespace

std::string toString(const Address& address) {
    char text[32];
    std::snprintf(text, sizeof(text), "%u.%u.%u.%u:%u", address.ip >> 24, address.ip >> 16 & 0xFF,
                  address.ip >> 8 & 0xFF, address.ip & 0xFF, static_cast<unsigned>(address.port));
    return text;
}

bool parseIp(const std::string& text, uint32_t& ip) {
    uint32_t result = 0;
    size_t pos = 0;
    for (int i = 0; i < 4; i++) {
        if (i > 0 && (pos >= text.size() || text[pos++] != '.')) {
            return false;
        }
        uint32_t value = 0;
        const size_t start = pos;
        for (; pos < text.size() && pos - start < 3 && text[pos] >= '0' && text[pos] <= '9'; pos++) {
            value = value * 10 + static_cast<uint32_t>(text[pos] - '0');
        }
        if (pos == start || value > 0xFF) {
            return false;
        }
        result = result << 8 | value;
    }
    if (pos != text.size()) {
        return false;
    }
    ip = result;
    return true;
}

std::vector<uint32_t> getBroadcastIps() {
    std::vector<uint32_t> ips;
    const auto add = [&](uint32_t ip) {
        if (std::find(ips.begin(), ips.end(), ip) == ips.end()) {
            ips.push_back(ip);
        }
    };
    // This one alone only goes to one of the networks if there are several.
#ifdef _WIN32
    const Winsock winsock;
    if (!winsock.isStarted()) {
        return ips;
    }
    const SOCKET socket = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socket != INVALID_SOCKET) {
        INTERFACE_INFO interfaces[32];
        DWORD size = 0;
        if (WSAIoctl(socket, SIO_GET_INTERFACE_LIST, nullptr, 0, interfaces, sizeof(interfaces), &size, nullptr,
                     nullptr) == 0) {
            for (size_t i = 0; i < size / sizeof(interfaces[0]); i++) {
                const INTERFACE_INFO& it = interfaces[i];
                if ((it.iiFlags & IFF_UP) != 0 && (it.iiFlags & IFF_LOOPBACK) == 0 &&
                    it.iiAddress.Address.sa_family == AF_INET) {
                    const uint32_t mask = ntohl(it.iiNetmask.AddressIn.sin_addr.s_addr);
                    // Networks between two computers have none
                    if (mask != 0 && mask != 0xFFFFFFFF) {
                        add(ntohl(it.iiAddress.AddressIn.sin_addr.s_addr) | ~mask);
                    }
                }
            }
        }
        closesocket(socket);
    }
#else
    ifaddrs* interfaces = nullptr;
    if (getifaddrs(&interfaces) == 0) {
        for (const ifaddrs* it = interfaces; it != nullptr; it = it->ifa_next) {
            // Not from the netmask: on macOS and the BSDs it may be shorter than a sockaddr_in
            if ((it->ifa_flags & IFF_UP) != 0 && (it->ifa_flags & IFF_LOOPBACK) == 0 &&
                (it->ifa_flags & IFF_BROADCAST) != 0 && (it->ifa_flags & IFF_POINTOPOINT) == 0 &&
                it->ifa_broadaddr != nullptr && it->ifa_broadaddr->sa_family == AF_INET) {
                sockaddr_in broadcast;
                std::memcpy(&broadcast, it->ifa_broadaddr, sizeof(broadcast));
                const uint32_t ip = ntohl(broadcast.sin_addr.s_addr);
                if (ip != 0) {
                    add(ip);
                }
            }
        }
        freeifaddrs(interfaces);
    }
#endif
    add(0xFFFFFFFF);
    return ips;
}

struct Resolver::Result {
    std::atomic<bool> done{false};
    std::atomic<uint32_t> ip{0};
};

void Resolver::start(const std::string& name) {
    mResult = std::make_shared<Result>();
    uint32_t ip;
    if (parseIp(name, ip)) {
        mResult->ip = ip;
        mResult->done = true;
        return;
    }
    const std::shared_ptr<Result> result = mResult;
    try {
        std::thread([result, name] {
#ifdef _WIN32
            const Winsock winsock;
#endif
            result->ip = resolve(name);
            result->done = true;
        }).detach();
    } catch (const std::system_error&) {
        result->done = true;
    }
}

bool Resolver::isDone() const { return mResult != nullptr && mResult->done; }

uint32_t Resolver::getIp() const { return isDone() ? mResult->ip.load() : 0; }

// mHandle only gets the socket once it is ready, so that nobody ever sees one that is closed again.
bool UdpSocket::open(uint16_t port) {
    close();
#ifdef _WIN32
    WSADATA data;
    mError = WSAStartup(MAKEWORD(2, 2), &data);
    if (mError != 0) {
        return false;
    }
    const SOCKET handle = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (handle == INVALID_SOCKET) {
        mError = getLastError();
        WSACleanup();
        return false;
    }
    u_long nonBlocking = 1;
    bool isReady = ioctlsocket(handle, FIONBIO, &nonBlocking) == 0;
    if (isReady) {
        // Or a packet to a closed port makes the next receive() fail
        BOOL reset = FALSE;
        DWORD size = 0;
        WSAIoctl(handle, UDP_CONNRESET, &reset, sizeof(reset), nullptr, 0, &size, nullptr, nullptr);
        // Another program could take the port over without this
        const BOOL exclusive = TRUE;
        setsockopt(handle, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&exclusive),
                   sizeof(exclusive));
    }
#else
    const int handle = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (handle < 0) {
        mError = getLastError();
        return false;
    }
    const int flags = fcntl(handle, F_GETFL, 0);
    bool isReady = flags >= 0 && fcntl(handle, F_SETFL, flags | O_NONBLOCK) == 0;
    if (isReady) {
        fcntl(handle, F_SETFD, FD_CLOEXEC);
    }
#endif
    if (isReady) { // else these would replace the error
        const int broadcast = 1;
        setsockopt(handle, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&broadcast), sizeof(broadcast));
        const int bufferSize = 256 * 1024;
        setsockopt(handle, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&bufferSize), sizeof(bufferSize));
        setsockopt(handle, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char*>(&bufferSize), sizeof(bufferSize));
    }

    sockaddr_in native = toNative({0, port});
    isReady = isReady && bind(handle, reinterpret_cast<const sockaddr*>(&native), sizeof(native)) == 0;
    socklen_t length = sizeof(native);
    isReady = isReady && getsockname(handle, reinterpret_cast<sockaddr*>(&native), &length) == 0;
    if (!isReady) {
        mError = getLastError();
#ifdef _WIN32
        closesocket(handle);
        WSACleanup();
#else
        ::close(handle);
#endif
        return false;
    }
    mHandle = static_cast<std::intptr_t>(handle);
    mPort = ntohs(native.sin_port);
    mError = 0;
    return true;
}

void UdpSocket::close() {
    if (mHandle == INVALID) {
        return;
    }
#ifdef _WIN32
    closesocket(static_cast<SOCKET>(mHandle));
    WSACleanup();
#else
    ::close(static_cast<int>(mHandle));
#endif
    mHandle = INVALID;
    mPort = 0;
}

bool UdpSocket::send(const Address& to, const void* data, size_t size) {
    if (mHandle == INVALID || !to.isValid()) {
        return false;
    }
    const sockaddr_in native = toNative(to);
#ifdef _WIN32
    const int sent = sendto(static_cast<SOCKET>(mHandle), static_cast<const char*>(data), static_cast<int>(size), 0,
                            reinterpret_cast<const sockaddr*>(&native), sizeof(native));
#else
    const ssize_t sent = sendto(static_cast<int>(mHandle), data, size, 0, reinterpret_cast<const sockaddr*>(&native),
                                sizeof(native));
#endif
    return sent >= 0 && static_cast<size_t>(sent) == size;
}

size_t UdpSocket::receive(Address& from, void* buffer, size_t bufferSize) {
    // Not for ever: errors of earlier packets come first
    for (int tries = 0; mHandle != INVALID && tries < 64; tries++) {
        sockaddr_in native;
        std::memset(&native, 0, sizeof(native));
        socklen_t length = sizeof(native);
#ifdef _WIN32
        const int size = recvfrom(static_cast<SOCKET>(mHandle), static_cast<char*>(buffer),
                                  static_cast<int>(bufferSize), 0, reinterpret_cast<sockaddr*>(&native), &length);
        if (size < 0) {
            if (getLastError() == WSAEWOULDBLOCK) {
                return 0;
            }
            continue; // also WSAEMSGSIZE, for a packet that is too large
        }
#else
        iovec vector = {buffer, bufferSize};
        msghdr message;
        std::memset(&message, 0, sizeof(message));
        message.msg_name = &native;
        message.msg_namelen = length;
        message.msg_iov = &vector;
        message.msg_iovlen = 1;
        const ssize_t size = recvmsg(static_cast<int>(mHandle), &message, 0);
        if (size < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                return 0;
            }
            continue;
        }
        if ((message.msg_flags & MSG_TRUNC) != 0) {
            continue;
        }
        length = message.msg_namelen;
#endif
        if (size == 0 || length < static_cast<socklen_t>(sizeof(native)) || native.sin_family != AF_INET) {
            continue;
        }
        from.ip = ntohl(native.sin_addr.s_addr);
        from.port = ntohs(native.sin_port);
        return static_cast<size_t>(size);
    }
    return 0;
}

void UdpSocket::wait(UdpSocket* const* sockets, size_t count, int milliseconds) {
    constexpr size_t MAX_SOCKETS = 4;
#ifdef _WIN32
    WSAPOLLFD polled[MAX_SOCKETS];
#else
    pollfd polled[MAX_SOCKETS];
#endif
    size_t used = 0;
    for (size_t i = 0; i < count && used < MAX_SOCKETS; i++) {
        if (sockets[i] != nullptr && sockets[i]->isOpen()) {
            std::memset(&polled[used], 0, sizeof(polled[used]));
#ifdef _WIN32
            polled[used].fd = static_cast<SOCKET>(sockets[i]->mHandle);
#else
            polled[used].fd = static_cast<int>(sockets[i]->mHandle);
#endif
            polled[used].events = POLLIN;
            used++;
        }
    }
    int result = -1;
    if (used > 0) {
#ifdef _WIN32
        result = WSAPoll(polled, static_cast<ULONG>(used), milliseconds);
#else
        result = poll(polled, static_cast<nfds_t>(used), milliseconds);
#endif
    }
    bool isBroken = result < 0;
    for (size_t i = 0; i < used && result > 0; i++) {
        isBroken = isBroken || (polled[i].revents & (POLLERR | POLLHUP | POLLNVAL)) != 0;
    }
    if (isBroken) {
        // Not to run in a circle without a rest
        std::this_thread::sleep_for(std::chrono::milliseconds(std::min(milliseconds, 5)));
    }
}

} // namespace net
} // namespace tns
