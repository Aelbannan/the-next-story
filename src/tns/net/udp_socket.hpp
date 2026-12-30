#pragma once

// UDP sockets of the system, over IPv4: Winsock 2 on Windows, BSD sockets elsewhere.

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace tns {
namespace net {

// Both in the byte order of the host.
struct Address {
    uint32_t ip = 0;
    uint16_t port = 0;

    bool isValid() const { return ip != 0 && port != 0; }
    bool operator==(const Address& other) const { return ip == other.ip && port == other.port; }
    bool operator!=(const Address& other) const { return !(*this == other); }
};

constexpr uint32_t LOOPBACK_IP = 0x7F000001;

std::string toString(const Address& address);

// "192.168.0.1". False for everything else, names too.
bool parseIp(const std::string& text, uint32_t& ip);

// Where to send what all computers of the local networks are to get. Empty without a network.
std::vector<uint32_t> getBroadcastIps();

// Finds the address of a name without blocking the caller. The thread behind it is on its own: the resolver of the
// system cannot be cancelled, and may take many seconds.
class Resolver {
public:
    void start(const std::string& name);
    bool isStarted() const { return mResult != nullptr; }
    bool isDone() const;
    uint32_t getIp() const; // 0 if there is none (yet)

private:
    struct Result;
    std::shared_ptr<Result> mResult;
};

class UdpSocket {
public:
    UdpSocket() = default;
    ~UdpSocket() { close(); }
    UdpSocket(const UdpSocket&) = delete;
    UdpSocket& operator=(const UdpSocket&) = delete;

    // Port 0: any free one. False if the port is in use, or if there is no network.
    bool open(uint16_t port);
    void close();
    bool isOpen() const { return mHandle != INVALID; }
    uint16_t getPort() const { return mPort; }
    // The error of the last open() that failed, as the system numbers them
    int getError() const { return mError; }

    // Never blocks. What does not fit into the buffer of the system is lost, as on the way.
    bool send(const Address& to, const void* data, size_t size);

    // The size of the next packet, 0 if there is none. One that is larger than the buffer is skipped.
    size_t receive(Address& from, void* buffer, size_t bufferSize);

    // Until one of them has a packet. Null and closed sockets do not count.
    static void wait(UdpSocket* const* sockets, size_t count, int milliseconds);

private:
    static constexpr std::intptr_t INVALID = -1;

    std::intptr_t mHandle = INVALID;
    uint16_t mPort = 0;
    int mError = 0;
};

} // namespace net
} // namespace tns
