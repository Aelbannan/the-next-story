// See reliable_channel.hpp. The numbers of the frames may start at 0 again: only differences count.

#include "reliable_channel.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace tns {
namespace net {
namespace {

constexpr int64_t FIRST_TIMEOUT = 200;
constexpr int64_t MIN_TIMEOUT = 40;
constexpr int64_t MAX_TIMEOUT = 1000;

} // namespace

bool ReliableChannel::queue(Frame frame) {
    if (mOutgoing.size() >= MAX_WAITING) {
        return false;
    }
    Sent sent;
    sent.frame = std::move(frame);
    sent.sequence = mNextSequence++;
    mOutgoing.push_back(std::move(sent));
    return true;
}

int64_t ReliableChannel::getTimeout(int tries) const {
    int64_t timeout = FIRST_TIMEOUT;
    if (mHasRoundTrip) {
        // The other side may take a moment to answer
        timeout = std::clamp(static_cast<int64_t>(mRoundTrip + 4.0 * mDeviation) + 10, MIN_TIMEOUT, MAX_TIMEOUT);
    }
    for (int i = 1; i < tries && timeout < MAX_TIMEOUT; i++) {
        timeout = timeout * 3 / 2;
    }
    return std::min(timeout, MAX_TIMEOUT);
}

std::vector<ReliableChannel::Outgoing> ReliableChannel::collect(int64_t now) {
    std::vector<Outgoing> result;
    const size_t count = std::min<size_t>(mOutgoing.size(), WINDOW);
    for (size_t i = 0; i < count; i++) {
        Sent& sent = mOutgoing[i];
        if (sent.hasArrived || (sent.tries > 0 && now - sent.time < getTimeout(sent.tries))) {
            continue;
        }
        sent.time = now;
        sent.tries++;
        result.push_back({sent.sequence, &sent.frame, sent.tries});
    }
    return result;
}

void ReliableChannel::handleAck(uint32_t ack, uint32_t ackBits, int64_t now) {
    if (mOutgoing.empty()) {
        return;
    }
    const uint32_t first = mOutgoing.front().sequence;
    const uint32_t arrived = ack - first; // how many of ours are done
    if (arrived > std::min<size_t>(mOutgoing.size(), WINDOW)) {
        return; // an old packet, or nonsense
    }
    const auto arrive = [&](Sent& sent) {
        // Only of those sent once it is clear which one the answer is for
        if (!sent.hasArrived && sent.tries == 1) {
            const double time = static_cast<double>(std::max<int64_t>(now - sent.time, 0));
            if (!mHasRoundTrip) {
                mHasRoundTrip = true;
                mRoundTrip = time;
                mDeviation = time / 2.0;
            } else {
                mDeviation = 0.75 * mDeviation + 0.25 * std::abs(mRoundTrip - time);
                mRoundTrip = 0.875 * mRoundTrip + 0.125 * time;
            }
        }
        sent.hasArrived = true;
    };
    for (uint32_t i = 0; i < arrived; i++) {
        if (mOutgoing[i].tries == 0) {
            return; // it was never sent
        }
    }
    for (uint32_t i = 0; i < 32; i++) {
        const size_t index = size_t{arrived} + 1 + i;
        if ((ackBits >> i & 1) != 0 && index < mOutgoing.size() && mOutgoing[index].tries > 0) {
            arrive(mOutgoing[index]);
        }
    }
    for (uint32_t i = 0; i < arrived; i++) {
        arrive(mOutgoing.front());
        mOutgoing.pop_front();
    }
}

ReliableChannel::Received ReliableChannel::receive(uint32_t sequence, Frame frame) {
    const uint32_t distance = sequence - mNextReceived;
    if (distance >= WINDOW) {
        return distance >= 0x80000000 ? Received::Again : Received::OutOfWindow;
    }
    if (!mEarly.emplace(sequence, std::move(frame)).second) {
        return Received::Again;
    }
    for (auto it = mEarly.find(mNextReceived); it != mEarly.end(); it = mEarly.find(mNextReceived)) {
        mReady.push_back(std::move(it->second));
        mEarly.erase(it);
        mNextReceived++;
    }
    return Received::New;
}

bool ReliableChannel::pop(Frame& frame) {
    if (mReady.empty()) {
        return false;
    }
    frame = std::move(mReady.front());
    mReady.pop_front();
    return true;
}

uint32_t ReliableChannel::getAckBits() const {
    uint32_t bits = 0;
    for (const auto& early : mEarly) {
        const uint32_t distance = early.first - mNextReceived;
        if (distance >= 1 && distance <= 32) {
            bits |= uint32_t{1} << (distance - 1);
        }
    }
    return bits;
}

} // namespace net
} // namespace tns
