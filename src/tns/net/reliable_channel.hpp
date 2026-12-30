#pragma once

// Makes a connection reliable: every frame arrives once and in its order. Only counts and keeps frames; who owns it
// sends and receives the packets. Times are in milliseconds from any start.

#include "protocol.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <vector>

namespace tns {
namespace net {

class ReliableChannel {
public:
    // Frames that may be on the way. The other side keeps as many that have arrived too early.
    static constexpr uint32_t WINDOW = 64;
    // More frames that wait mean that the other side does not take them any more.
    static constexpr size_t MAX_WAITING = 4096;

    enum class Received { New, Again, OutOfWindow };

    struct Outgoing {
        uint32_t sequence;
        const Frame* frame;
        int tries; // with this one
    };

    // --- Sending ---

    // False if too many wait already.
    bool queue(Frame frame);
    // The frames to send now: new ones, and those that were sent some time ago without an answer. Valid until the
    // next call of any other function.
    std::vector<Outgoing> collect(int64_t now);
    // What a packet of the other side says about our frames. Numbers that we never sent are ignored.
    void handleAck(uint32_t ack, uint32_t ackBits, int64_t now);
    size_t getWaiting() const { return mOutgoing.size(); }
    // Of the way there and back. 0 before the first answer.
    int getRoundTrip() const { return mHasRoundTrip ? static_cast<int>(mRoundTrip + 0.5) : 0; }

    // --- Receiving ---

    Received receive(uint32_t sequence, Frame frame);
    // The next frame in the order. False if it is missing.
    bool pop(Frame& frame);
    uint32_t getAck() const { return mNextReceived; }
    uint32_t getAckBits() const;

private:
    struct Sent {
        Frame frame;
        uint32_t sequence = 0;
        int64_t time = 0; // when it was sent last
        int tries = 0;
        bool hasArrived = false;
    };

    int64_t getTimeout(int tries) const;

    std::deque<Sent> mOutgoing; // the first one is the oldest without an answer
    uint32_t mNextSequence = 0;
    bool mHasRoundTrip = false;
    double mRoundTrip = 0.0;
    double mDeviation = 0.0;

    std::map<uint32_t, Frame> mEarly; // by their numbers
    std::deque<Frame> mReady;
    uint32_t mNextReceived = 0;
};

} // namespace net
} // namespace tns
