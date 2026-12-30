#pragma once

// The sockets behind the functions SO* of the console (src/tns/sys/ipc_so.cpp), only for the modes `wfc` and `wiimmfi`.
// Addresses and ports are numbers of the host. Every result below 0 is an error SO_E* of the console.
//
// A blocking call waits in slices, so that shutdown(), close() and stop() from another thread always end it.
//
// Only needs the standard library: the headers of the system and those of the console do not go together.

#include <cstdint>

namespace tns {
namespace net {
namespace host_socket {

// The values of SO_E*, see libs/RVL_SDK/include/revolution/SO.h. ipc_so.cpp checks them.
namespace error {
constexpr int ACCES = -2;
constexpr int ADDRINUSE = -3;
constexpr int ADDRNOTAVAIL = -4;
constexpr int AGAIN = -6;
constexpr int ALREADY = -7;
constexpr int BADF = -8;
constexpr int CONNABORTED = -13;
constexpr int CONNREFUSED = -14;
constexpr int CONNRESET = -15;
constexpr int DESTADDRREQ = -17;
constexpr int HOSTUNREACH = -23;
constexpr int INPROGRESS = -26;
constexpr int INVAL = -28;
constexpr int IO = -29;
constexpr int ISCONN = -30;
constexpr int MFILE = -33;
constexpr int MSGSIZE = -35;
constexpr int NETDOWN = -38;
constexpr int NETUNREACH = -40;
constexpr int NOBUFS = -42;
constexpr int NOPROTOOPT = -51;
constexpr int NOTCONN = -56;
constexpr int OPNOTSUPP = -63;
constexpr int PIPE = -66;
constexpr int TIMEDOUT = -76;
} // namespace error

// Bits of poll(), the values of SO_POLL*
enum {
    POLL_READ = 0x01,
    POLL_WRITE = 0x08,
    POLL_ERROR = 0x20,
    POLL_HANGUP = 0x40,
    POLL_INVALID = 0x80,
};

enum class Option { ReuseAddress, SendBuffer, ReceiveBuffer, NoDelay, Error };

struct Endpoint {
    uint32_t ip = 0;
    uint16_t port = 0;
};

struct PollEntry {
    int fd;
    int events;
    int revents;
};

struct Counters {
    int open = 0; // sockets
    uint64_t sentPackets = 0;
    uint64_t receivedPackets = 0;
};

// Before start() and after stop() every function fails, and there are no sockets of the system. Both may be called at
// any time, also while other threads are in calls: those end soon, except resolve(), which only the system can end.
bool start();
void stop();
bool isStarted();
Counters getCounters();

int open(bool isStream);
int close(int fd);
int shutdown(int fd, int how); // 0: receiving, 1: sending, 2: both
int bind(int fd, const Endpoint& address);
int connect(int fd, const Endpoint& address);
int listen(int fd, int backlog);
int accept(int fd, Endpoint& from);
int getLocalAddress(int fd, Endpoint& address);
int getPeerAddress(int fd, Endpoint& address);
// `peek` leaves the data in the queue, `isWaiting` false never blocks.
int receive(int fd, void* buffer, int size, bool peek, bool isWaiting, Endpoint* from);
// `to` NULL: over the connection. A blocking stream sends all.
int send(int fd, const void* data, int size, bool isWaiting, const Endpoint* to);
int isNonBlocking(int fd); // 1, 0, or an error
int setNonBlocking(int fd, bool isNonBlocking);
int setOption(int fd, Option option, int value);
int getOption(int fd, Option option, int& value);
// Negative time: for ever. Returns how many entries have something.
int poll(PollEntry* entries, int count, int64_t milliseconds);

// Of this computer in the network that leads to the address. 0 if there is none.
uint32_t getLocalIp(uint32_t towards);
// Up to `max` IPv4 addresses of a name; waits for the answer. Returns how many.
int resolve(const char* name, uint32_t* ips, int max);

} // namespace host_socket
} // namespace net
} // namespace tns
