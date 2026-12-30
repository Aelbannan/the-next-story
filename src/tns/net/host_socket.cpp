// See host_socket.hpp.

#include "host_socket.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <climits>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace tns {
namespace net {
namespace host_socket {
namespace {

constexpr size_t MAX_SOCKETS = 64;
constexpr int SLICE = 50;               // milliseconds, how long a blocking call does not look for a close()
constexpr int CONNECT_TIMEOUT = 20000;  // milliseconds

#ifdef _WIN32
using Native = SOCKET;
constexpr Native NO_SOCKET = INVALID_SOCKET;
using PollFd = WSAPOLLFD;
using Length = int;
// mstcpip.h, which some SDKs of MinGW lack
constexpr DWORD UDP_CONNRESET = _WSAIOW(IOC_VENDOR, 12);

int getLastError() { return WSAGetLastError(); }
void closeNative(Native socket) { closesocket(socket); }
int pollNative(PollFd* entries, size_t count, int milliseconds) {
    return WSAPoll(entries, static_cast<ULONG>(count), milliseconds);
}

int toError(int code) {
    switch (code) {
    case WSAEWOULDBLOCK: return error::AGAIN;
    case WSAEINPROGRESS: return error::INPROGRESS;
    case WSAEALREADY: return error::ALREADY;
    case WSAEISCONN: return error::ISCONN;
    case WSAENOTCONN:
    case WSAESHUTDOWN: return error::NOTCONN;
    case WSAECONNREFUSED: return error::CONNREFUSED;
    case WSAECONNRESET: return error::CONNRESET;
    case WSAECONNABORTED: return error::CONNABORTED;
    case WSAETIMEDOUT: return error::TIMEDOUT;
    case WSAEHOSTUNREACH: return error::HOSTUNREACH;
    case WSAENETUNREACH: return error::NETUNREACH;
    case WSAENETDOWN:
    case WSANOTINITIALISED: return error::NETDOWN;
    case WSAEADDRINUSE: return error::ADDRINUSE;
    case WSAEADDRNOTAVAIL: return error::ADDRNOTAVAIL;
    case WSAEACCES: return error::ACCES;
    case WSAEINVAL: return error::INVAL;
    case WSAEMSGSIZE: return error::MSGSIZE;
    case WSAENOBUFS: return error::NOBUFS;
    case WSAEMFILE: return error::MFILE;
    case WSAENOTSOCK: return error::BADF;
    case WSAEDESTADDRREQ: return error::DESTADDRREQ;
    case WSAEOPNOTSUPP: return error::OPNOTSUPP;
    case WSAENOPROTOOPT: return error::NOPROTOOPT;
    default: return error::IO;
    }
}
#else
using Native = int;
constexpr Native NO_SOCKET = -1;
using PollFd = pollfd;
using Length = size_t;

int getLastError() { return errno; }
void closeNative(Native socket) { ::close(socket); }
int pollNative(PollFd* entries, size_t count, int milliseconds) {
    const int result = ::poll(entries, static_cast<nfds_t>(count), milliseconds);
    return result < 0 && errno == EINTR ? 0 : result;
}

int toError(int code) {
    if (code == EAGAIN || code == EWOULDBLOCK) { // often the same number
        return error::AGAIN;
    }
    switch (code) {
    case EINPROGRESS: return error::INPROGRESS;
    case EALREADY: return error::ALREADY;
    case EISCONN: return error::ISCONN;
    case ENOTCONN: return error::NOTCONN;
    case ECONNREFUSED: return error::CONNREFUSED;
    case ECONNRESET: return error::CONNRESET;
    case ECONNABORTED: return error::CONNABORTED;
    case ETIMEDOUT: return error::TIMEDOUT;
    case EHOSTUNREACH: return error::HOSTUNREACH;
    case ENETUNREACH: return error::NETUNREACH;
    case ENETDOWN: return error::NETDOWN;
    case EADDRINUSE: return error::ADDRINUSE;
    case EADDRNOTAVAIL: return error::ADDRNOTAVAIL;
    case EACCES:
    case EPERM: return error::ACCES;
    case EINVAL: return error::INVAL;
    case EMSGSIZE: return error::MSGSIZE;
    case ENOBUFS:
    case ENOMEM: return error::NOBUFS;
    case EMFILE:
    case ENFILE: return error::MFILE;
    case EBADF:
    case ENOTSOCK: return error::BADF;
    case EDESTADDRREQ: return error::DESTADDRREQ;
    case EPIPE: return error::PIPE;
    case EOPNOTSUPP: return error::OPNOTSUPP;
    case ENOPROTOOPT: return error::NOPROTOOPT;
    case EINTR: return error::AGAIN;
    default: return error::IO;
    }
}
#endif

// No signal when the other side is gone
#ifdef MSG_NOSIGNAL
constexpr int SEND_FLAGS = MSG_NOSIGNAL;
#else
constexpr int SEND_FLAGS = 0;
#endif

// From a start() on. Whoever still is in a call keeps Winsock until its end, also after stop().
struct Library {
    bool isLoaded = true;
#ifdef _WIN32
    Library() {
        WSADATA data;
        isLoaded = WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }
    ~Library() {
        if (isLoaded) {
            WSACleanup(); // Windows counts the calls
        }
    }
#else
    Library() = default;
#endif
    Library(const Library&) = delete;
    Library& operator=(const Library&) = delete;
};
using LibraryPtr = std::shared_ptr<Library>;

struct Socket {
    const LibraryPtr library; // first, as it has to be there until the socket is closed
    Native native = NO_SOCKET;
    bool isStream = false;
    std::atomic<bool> isNonBlocking{false}; // for the game; the socket of the system always is
    std::atomic<bool> isBound{false};       // has a local port
    std::atomic<bool> isConnecting{false};
    std::atomic<int> connectError{0};       // why the connection was not made. The system tells it only once.
    std::atomic<bool> isEnded{false}; // closed, or shut down for both directions: nothing waits any longer

    explicit Socket(LibraryPtr library) : library(std::move(library)) {}

    // Whoever is still in a call keeps the number of the system from being used again.
    ~Socket() {
        if (native != NO_SOCKET) {
            closeNative(native);
        }
    }
};
using SocketPtr = std::shared_ptr<Socket>;

struct State {
    std::mutex mutex;
    LibraryPtr library; // null: not started
    SocketPtr sockets[MAX_SOCKETS];
    std::atomic<bool> isStarted{false};
    std::atomic<uint64_t> sent{0};
    std::atomic<uint64_t> received{0};
};

// Never destroyed: threads of the game may still run when the process ends
State& getState() {
    static State* const state = new State;
    return *state;
}

// Null if it is not started
LibraryPtr getLibrary() {
    State& state = getState();
    const std::lock_guard<std::mutex> lock(state.mutex);
    return state.library;
}

SocketPtr find(int fd) {
    State& state = getState();
    const std::lock_guard<std::mutex> lock(state.mutex);
    // The numbers begin at 1
    return fd >= 1 && static_cast<size_t>(fd) <= MAX_SOCKETS ? state.sockets[fd - 1] : nullptr;
}

int add(const SocketPtr& socket) {
    State& state = getState();
    const std::lock_guard<std::mutex> lock(state.mutex);
    if (state.library == nullptr || state.library != socket->library) { // stopped, and maybe started again
        return error::NETDOWN;
    }
    for (size_t i = 0; i < MAX_SOCKETS; i++) {
        if (state.sockets[i] == nullptr) {
            state.sockets[i] = socket;
            return static_cast<int>(i) + 1;
        }
    }
    return error::MFILE;
}

sockaddr_in toNative(const Endpoint& address) {
    sockaddr_in native;
    std::memset(&native, 0, sizeof(native));
    native.sin_family = AF_INET;
    native.sin_addr.s_addr = htonl(address.ip);
    native.sin_port = htons(address.port);
    return native;
}

Endpoint fromNative(const sockaddr_in& native) {
    Endpoint address;
    address.ip = ntohl(native.sin_addr.s_addr);
    address.port = ntohs(native.sin_port);
    return address;
}

int64_t getTime() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

bool prepare(Socket& socket) {
#ifdef _WIN32
    u_long nonBlocking = 1;
    if (ioctlsocket(socket.native, FIONBIO, &nonBlocking) != 0) {
        return false;
    }
    const BOOL exclusive = TRUE;
    setsockopt(socket.native, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&exclusive),
               sizeof(exclusive));
    if (!socket.isStream) {
        // Or a packet to a closed port makes the next receive() fail
        BOOL reset = FALSE;
        DWORD size = 0;
        WSAIoctl(socket.native, UDP_CONNRESET, &reset, sizeof(reset), nullptr, 0, &size, nullptr, nullptr);
    }
#else
    const int flags = fcntl(socket.native, F_GETFL, 0);
    if (flags < 0 || fcntl(socket.native, F_SETFL, flags | O_NONBLOCK) != 0) {
        return false;
    }
    fcntl(socket.native, F_SETFD, FD_CLOEXEC);
#ifdef SO_NOSIGPIPE
    const int noSignal = 1;
    setsockopt(socket.native, SOL_SOCKET, SO_NOSIGPIPE, &noSignal, sizeof(noSignal));
#endif
#endif
    if (!socket.isStream) {
        // The game looks for matches in the local network, too. The console needs no option for that.
        const int broadcast = 1;
        setsockopt(socket.native, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&broadcast),
                   sizeof(broadcast));
    }
    return true;
}

// On the console a socket for packets has a port as soon as it is used. GameSpy never calls bind() for port 0, but
// asks for the port, and waits for packets before it sends any.
int bindAnywhere(Socket& socket) {
    if (socket.isStream || socket.isBound) {
        return 0;
    }
    const sockaddr_in native = toNative({});
    if (::bind(socket.native, reinterpret_cast<const sockaddr*>(&native), sizeof(native)) != 0) {
        const int result = toError(getLastError());
        if (result != error::INVAL) { // another thread has just done it
            return result;
        }
    }
    socket.isBound = true;
    return 0;
}

// Waits a slice for one of the events. False if there is no use in going on.
bool waitSlice(const Socket& socket, short events, int milliseconds) {
    if (socket.isEnded || !getState().isStarted) {
        return false;
    }
    PollFd entry;
    std::memset(&entry, 0, sizeof(entry));
    entry.fd = socket.native;
    entry.events = events;
    pollNative(&entry, 1, std::min(milliseconds, SLICE));
    return !socket.isEnded;
}

int getPendingError(const Socket& socket) {
    int code = 0;
    socklen_t size = sizeof(code);
    if (getsockopt(socket.native, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&code), &size) != 0) {
        code = getLastError();
    }
    return code == 0 ? 0 : toError(code);
}

// To call when the system has something to say about a socket that connects. False if the connection failed.
bool finishConnecting(Socket& socket, bool hasFailed) {
    int result = getPendingError(socket);
    if (result == 0 && hasFailed) {
        result = error::CONNREFUSED;
    }
    if (result != 0) {
        int none = 0; // another thread may have got the reason
        socket.connectError.compare_exchange_strong(none, result);
    }
    socket.isConnecting = false;
    return socket.connectError == 0;
}

} // namespace

bool start() {
    State& state = getState();
    const std::lock_guard<std::mutex> lock(state.mutex);
    if (state.isStarted) {
        return true;
    }
    LibraryPtr library = std::make_shared<Library>();
    if (!library->isLoaded) {
        return false;
    }
    state.library = std::move(library);
    state.sent = 0;
    state.received = 0;
    state.isStarted = true;
    return true;
}

void stop() {
    State& state = getState();
    LibraryPtr library; // goes last
    std::vector<SocketPtr> old;
    {
        const std::lock_guard<std::mutex> lock(state.mutex);
        if (!state.isStarted) {
            return;
        }
        state.isStarted = false;
        library = std::move(state.library);
        state.library = nullptr;
        for (SocketPtr& socket : state.sockets) {
            if (socket != nullptr) {
                socket->isEnded = true;
                old.push_back(std::move(socket));
                socket = nullptr;
            }
        }
    }
    // Calls that still run see isEnded after a slice. Then the ports are free for the next start().
    const int64_t end = getTime() + 1000;
    for (const SocketPtr& socket : old) {
        while (socket.use_count() > 1 && getTime() < end) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
}

bool isStarted() { return getState().isStarted; }

Counters getCounters() {
    State& state = getState();
    Counters counters;
    counters.sentPackets = state.sent;
    counters.receivedPackets = state.received;
    const std::lock_guard<std::mutex> lock(state.mutex);
    for (const SocketPtr& socket : state.sockets) {
        counters.open += socket != nullptr ? 1 : 0;
    }
    return counters;
}

int open(bool isStream) {
    LibraryPtr library = getLibrary();
    if (library == nullptr) {
        return error::NETDOWN;
    }
    const SocketPtr socket = std::make_shared<Socket>(std::move(library));
    socket->isStream = isStream;
    socket->native = ::socket(AF_INET, isStream ? SOCK_STREAM : SOCK_DGRAM, isStream ? IPPROTO_TCP : IPPROTO_UDP);
    if (socket->native == NO_SOCKET || !prepare(*socket)) {
        return toError(getLastError());
    }
    return add(socket);
}

int close(int fd) {
    State& state = getState();
    SocketPtr socket;
    {
        const std::lock_guard<std::mutex> lock(state.mutex);
        if (fd < 1 || static_cast<size_t>(fd) > MAX_SOCKETS || state.sockets[fd - 1] == nullptr) {
            return error::BADF;
        }
        socket = std::move(state.sockets[fd - 1]);
        state.sockets[fd - 1] = nullptr;
    }
    socket->isEnded = true;
    return 0;
}

int shutdown(int fd, int how) {
    const SocketPtr socket = find(fd);
    if (socket == nullptr) {
        return error::BADF;
    }
    if (how < 0 || how > 2) {
        return error::INVAL;
    }
    if (how == 2) {
        socket->isEnded = true;
    }
    // SD_RECEIVE, SD_SEND, SD_BOTH and SHUT_RD, SHUT_WR, SHUT_RDWR have the same values
    return ::shutdown(socket->native, how) == 0 ? 0 : toError(getLastError());
}

int bind(int fd, const Endpoint& address) {
    const SocketPtr socket = find(fd);
    if (socket == nullptr) {
        return error::BADF;
    }
    const sockaddr_in native = toNative(address);
    if (::bind(socket->native, reinterpret_cast<const sockaddr*>(&native), sizeof(native)) != 0) {
        return toError(getLastError());
    }
    socket->isBound = true;
    return 0;
}

int connect(int fd, const Endpoint& address) {
    const SocketPtr socket = find(fd);
    if (socket == nullptr) {
        return error::BADF;
    }
    // The caller may ask with a second call how the first one went
    const int failure = socket->connectError.exchange(0);
    if (failure != 0) {
        return failure;
    }
    const sockaddr_in native = toNative(address);
    if (::connect(socket->native, reinterpret_cast<const sockaddr*>(&native), sizeof(native)) == 0) {
        socket->isBound = true;
        socket->isConnecting = false;
        return 0;
    }
    int result = toError(getLastError());
    if (result != error::AGAIN && result != error::INPROGRESS) {
        // Winsock says EINVAL to the second call while the first still goes on
        return result == error::INVAL && socket->isConnecting ? error::ALREADY : result;
    }
    socket->isBound = true;
    socket->isConnecting = true;
    if (socket->isNonBlocking) {
        return error::INPROGRESS;
    }
    const int64_t end = getTime() + CONNECT_TIMEOUT;
    while (getTime() < end) {
        PollFd entry;
        std::memset(&entry, 0, sizeof(entry));
        entry.fd = socket->native;
        entry.events = POLLOUT;
        if (socket->isEnded || !isStarted()) {
            return error::CONNABORTED;
        }
        if (pollNative(&entry, 1, SLICE) != 0) {
            return finishConnecting(*socket, (entry.revents & POLLOUT) == 0) ? 0 : socket->connectError.exchange(0);
        }
    }
    return error::TIMEDOUT;
}

int listen(int fd, int backlog) {
    const SocketPtr socket = find(fd);
    if (socket == nullptr) {
        return error::BADF;
    }
    return ::listen(socket->native, std::clamp(backlog, 1, 16)) == 0 ? 0 : toError(getLastError());
}

int accept(int fd, Endpoint& from) {
    const SocketPtr socket = find(fd);
    if (socket == nullptr) {
        return error::BADF;
    }
    for (;;) {
        sockaddr_in native;
        std::memset(&native, 0, sizeof(native));
        socklen_t length = sizeof(native);
        const Native accepted = ::accept(socket->native, reinterpret_cast<sockaddr*>(&native), &length);
        if (accepted != NO_SOCKET) {
            const SocketPtr added = std::make_shared<Socket>(socket->library);
            added->native = accepted;
            added->isStream = true;
            added->isBound = true;
            if (!prepare(*added)) {
                return toError(getLastError());
            }
            from = fromNative(native);
            return add(added);
        }
        const int result = toError(getLastError());
        if (result != error::AGAIN || socket->isNonBlocking) {
            return result;
        }
        if (!waitSlice(*socket, POLLIN, SLICE)) {
            return error::CONNABORTED;
        }
    }
}

int getLocalAddress(int fd, Endpoint& address) {
    const SocketPtr socket = find(fd);
    if (socket == nullptr) {
        return error::BADF;
    }
    const int result = bindAnywhere(*socket);
    if (result != 0) {
        return result;
    }
    address = {};
    if (!socket->isBound) {
        return 0;
    }
    sockaddr_in native;
    std::memset(&native, 0, sizeof(native));
    socklen_t length = sizeof(native);
    if (getsockname(socket->native, reinterpret_cast<sockaddr*>(&native), &length) != 0) {
        return toError(getLastError());
    }
    address = fromNative(native);
    return 0;
}

int getPeerAddress(int fd, Endpoint& address) {
    const SocketPtr socket = find(fd);
    if (socket == nullptr) {
        return error::BADF;
    }
    sockaddr_in native;
    std::memset(&native, 0, sizeof(native));
    socklen_t length = sizeof(native);
    if (getpeername(socket->native, reinterpret_cast<sockaddr*>(&native), &length) != 0) {
        return toError(getLastError());
    }
    address = fromNative(native);
    return 0;
}

int receive(int fd, void* buffer, int size, bool peek, bool isWaiting, Endpoint* from) {
    const SocketPtr socket = find(fd);
    if (socket == nullptr) {
        return error::BADF;
    }
    if (size < 0 || (buffer == nullptr && size > 0)) {
        return error::INVAL;
    }
    const int bound = bindAnywhere(*socket);
    if (bound != 0) {
        return bound;
    }
    for (;;) {
        sockaddr_in native;
        std::memset(&native, 0, sizeof(native));
        socklen_t length = sizeof(native);
        const int flags = peek ? MSG_PEEK : 0;
        const auto received = recvfrom(socket->native, static_cast<char*>(buffer), static_cast<Length>(size), flags,
                                       reinterpret_cast<sockaddr*>(&native), &length);
        int result;
        if (received >= 0) {
            result = static_cast<int>(received);
        } else {
            const int code = getLastError();
#ifdef _WIN32
            // The console cuts a packet that is too large, as every other system does
            result = code == WSAEMSGSIZE && !socket->isStream ? size : toError(code);
#else
            result = toError(code);
#endif
        }
        if (result >= 0) {
            if (from != nullptr) {
                *from = fromNative(native);
            }
            if (!peek) {
                getState().received++;
            }
            return result;
        }
        if (result != error::AGAIN || !isWaiting || socket->isNonBlocking) {
            return result;
        }
        if (!waitSlice(*socket, POLLIN, SLICE)) {
            return error::NOTCONN;
        }
    }
}

int send(int fd, const void* data, int size, bool isWaiting, const Endpoint* to) {
    const SocketPtr socket = find(fd);
    if (socket == nullptr) {
        return error::BADF;
    }
    if (size < 0 || (data == nullptr && size > 0)) {
        return error::INVAL;
    }
    const char* next = static_cast<const char*>(data);
    int rest = size;
    for (;;) {
        sockaddr_in native;
        if (to != nullptr) {
            native = toNative(*to);
        }
        const auto sent = sendto(socket->native, next, static_cast<Length>(rest), SEND_FLAGS,
                                 to != nullptr ? reinterpret_cast<const sockaddr*>(&native) : nullptr,
                                 to != nullptr ? static_cast<socklen_t>(sizeof(native)) : 0);
        const bool canWait = isWaiting && !socket->isNonBlocking;
        if (sent >= 0) {
            getState().sent++;
            socket->isBound = true;
            if (sent == 0 && rest > 0 && socket->isStream) { // or this would go on for ever
                return rest < size ? size - rest : error::NOTCONN;
            }
            next += sent;
            rest -= static_cast<int>(sent);
            if (!socket->isStream || rest <= 0 || !canWait) {
                return size - rest;
            }
            continue;
        }
        const int result = toError(getLastError());
        if (result != error::AGAIN || !canWait) {
            return rest < size ? size - rest : result;
        }
        if (!waitSlice(*socket, POLLOUT, SLICE)) {
            return error::NOTCONN;
        }
    }
}

int isNonBlocking(int fd) {
    const SocketPtr socket = find(fd);
    if (socket == nullptr) {
        return error::BADF;
    }
    return socket->isNonBlocking ? 1 : 0;
}

int setNonBlocking(int fd, bool isNonBlocking) {
    const SocketPtr socket = find(fd);
    if (socket == nullptr) {
        return error::BADF;
    }
    socket->isNonBlocking = isNonBlocking;
    return 0;
}

int setOption(int fd, Option option, int value) {
    const SocketPtr socket = find(fd);
    if (socket == nullptr) {
        return error::BADF;
    }
    int level = SOL_SOCKET;
    int name = 0;
    switch (option) {
    case Option::ReuseAddress:
#ifdef _WIN32
        return 0; // there it would let another program take the port over, and a closed one is free at once
#else
        name = SO_REUSEADDR;
        break;
#endif
    case Option::SendBuffer: name = SO_SNDBUF; break;
    case Option::ReceiveBuffer: name = SO_RCVBUF; break;
    case Option::NoDelay:
        level = IPPROTO_TCP;
        name = TCP_NODELAY;
        break;
    case Option::Error: return error::NOPROTOOPT;
    }
    if (option == Option::SendBuffer || option == Option::ReceiveBuffer) {
        // The console knows no more than it can take. A system may make the buffer smaller than it was.
        int old = 0;
        if (getOption(fd, option, old) == 0 && old >= value) {
            return 0;
        }
    }
    return setsockopt(socket->native, level, name, reinterpret_cast<const char*>(&value), sizeof(value)) == 0
               ? 0
               : toError(getLastError());
}

int getOption(int fd, Option option, int& value) {
    const SocketPtr socket = find(fd);
    if (socket == nullptr) {
        return error::BADF;
    }
    if (option == Option::Error) {
        const int failure = socket->connectError;
        value = failure != 0 ? failure : getPendingError(*socket);
        return 0;
    }
    const int level = option == Option::NoDelay ? static_cast<int>(IPPROTO_TCP) : SOL_SOCKET;
    const int name = option == Option::ReuseAddress ? SO_REUSEADDR
                     : option == Option::SendBuffer ? SO_SNDBUF
                     : option == Option::ReceiveBuffer ? SO_RCVBUF
                                                       : TCP_NODELAY;
    socklen_t size = sizeof(value);
    value = 0;
    return getsockopt(socket->native, level, name, reinterpret_cast<char*>(&value), &size) == 0
               ? 0
               : toError(getLastError());
}

int poll(PollEntry* entries, int count, int64_t milliseconds) {
    const LibraryPtr library = getLibrary();
    if (library == nullptr) {
        return error::NETDOWN;
    }
    if (count < 0 || static_cast<size_t>(count) > MAX_SOCKETS || (count > 0 && entries == nullptr)) {
        return error::INVAL;
    }
    const int64_t end = milliseconds < 0 ? INT64_MAX : getTime() + std::min<int64_t>(milliseconds, INT_MAX);
    for (;;) {
        PollFd polled[MAX_SOCKETS];
        SocketPtr sockets[MAX_SOCKETS];
        int places[MAX_SOCKETS];
        size_t used = 0;
        int found = 0;
        for (int i = 0; i < count; i++) {
            entries[i].revents = 0;
            const SocketPtr socket = find(entries[i].fd);
            if (socket == nullptr || bindAnywhere(*socket) != 0) {
                entries[i].revents = POLL_INVALID;
                found++;
                continue;
            }
            std::memset(&polled[used], 0, sizeof(polled[used]));
            polled[used].fd = socket->native;
            polled[used].events = static_cast<short>(((entries[i].events & POLL_READ) != 0 ? POLLIN : 0) |
                                                     ((entries[i].events & POLL_WRITE) != 0 ? POLLOUT : 0));
            places[used] = i;
            sockets[used++] = socket;
        }
        const int64_t left = std::max<int64_t>(end - getTime(), 0);
        const int slice = found > 0 ? 0 : static_cast<int>(std::min<int64_t>(left, SLICE));
        if (used > 0) {
            if (pollNative(polled, used, slice) < 0) {
                return toError(getLastError());
            }
        } else if (slice > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(slice));
        }
        for (size_t i = 0; i < used; i++) {
            const int wanted = entries[places[i]].events;
            const int got = polled[i].revents;
            int revents = 0;
            revents |= (got & POLLIN) != 0 ? wanted & POLL_READ : 0;
            revents |= (got & POLLOUT) != 0 ? wanted & POLL_WRITE : 0;
            revents |= (got & POLLERR) != 0 ? POLL_ERROR : 0;
            revents |= (got & POLLHUP) != 0 ? POLL_HANGUP : 0;
            revents |= (got & POLLNVAL) != 0 ? POLL_INVALID : 0;
            // For some systems a connection that failed can be written to, and then the game takes it as made. It stays
            // an error, as asking the system for the reason also makes it forget it.
            if (sockets[i]->isConnecting && got != 0) {
                finishConnecting(*sockets[i], (got & (POLLERR | POLLHUP | POLLNVAL)) != 0);
            }
            if (sockets[i]->connectError != 0) {
                revents = (revents & ~(POLL_WRITE | POLL_READ)) | POLL_ERROR;
            }
            entries[places[i]].revents = revents;
            found += revents != 0 ? 1 : 0;
        }
        if (found > 0 || left == 0) {
            return found;
        }
        if (getLibrary() != library) {
            return error::NETDOWN;
        }
    }
}

uint32_t getLocalIp(uint32_t towards) {
    const LibraryPtr library = getLibrary();
    if (library == nullptr || towards == 0) {
        return 0;
    }
    // Sends nothing: it only makes the system choose the way
    const Native socket = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socket == NO_SOCKET) {
        return 0;
    }
    uint32_t ip = 0;
    sockaddr_in native = toNative({towards, 80});
    socklen_t length = sizeof(native);
    if (::connect(socket, reinterpret_cast<const sockaddr*>(&native), sizeof(native)) == 0 &&
        getsockname(socket, reinterpret_cast<sockaddr*>(&native), &length) == 0) {
        ip = ntohl(native.sin_addr.s_addr);
    }
    closeNative(socket);
    return ip;
}

int resolve(const char* name, uint32_t* ips, int max) {
    const LibraryPtr library = getLibrary();
    if (library == nullptr || name == nullptr || name[0] == '\0') {
        return 0;
    }
    addrinfo hints;
    std::memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* found = nullptr;
    if (getaddrinfo(name, nullptr, &hints, &found) != 0) {
        return 0;
    }
    int count = 0;
    for (const addrinfo* it = found; it != nullptr && count < max; it = it->ai_next) {
        if (it->ai_family == AF_INET && it->ai_addrlen >= sizeof(sockaddr_in)) {
            sockaddr_in native;
            std::memcpy(&native, it->ai_addr, sizeof(native));
            const uint32_t ip = ntohl(native.sin_addr.s_addr);
            if (ip != 0 && std::find(ips, ips + count, ip) == ips + count) {
                ips[count++] = ip;
            }
        }
    }
    freeaddrinfo(found);
    return count;
}

} // namespace host_socket
} // namespace net
} // namespace tns
