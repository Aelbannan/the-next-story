#pragma once

// The times of pictures and sound in a recording. Both follow the same clock of the computer. Only
// arithmetic, for recorder.cpp and the unit test.

#include "../../../include/tns/retrace.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace tns {
namespace recording {

// Places pictures on the retraces of the game, 59.94 a second. The game finishes them a little earlier
// or later each time, which would make the video stutter.
class VideoTimeline {
public:
    // `elapsed` in nanoseconds since the start. Nothing if the picture is one too many.
    std::optional<int64_t> place(int64_t elapsed) {
        const double now = static_cast<double>(elapsed) / kPeriod;
        int64_t slot = std::llround(now);
        if (mLast >= 0) {
            // Counts on from the last one as long as that fits, so that times between two slots do not
            // fall to one side by turns
            const int64_t next = mLast + std::max<int64_t>(1, std::llround(now - mLastNow));
            if (std::abs(now - static_cast<double>(next)) <= 0.75) {
                slot = next;
            }
            if (slot <= mLast) {
                return std::nullopt;
            }
        }
        mLast = std::max<int64_t>(slot, 0);
        mLastNow = now;
        return std::llround(static_cast<double>(mLast) * kPeriod);
    }

private:
    static constexpr double kPeriod = RETRACE_PERIOD;

    int64_t mLast = -1;
    double mLastNow = 0.0;
};

// Keeps the sound with the pictures. The clock of a sound device runs a little faster or slower than the
// computer's, which would add up over an hour, and a device can stop for a while.
class AudioTimeline {
public:
    explicit AudioTimeline(int rate) : mRate(rate) {}

    struct Step {
        int silence = 0;    // sample frames to put before these
        bool skip = false;  // leaves these out
        double speed = 1.0; // to play them with, too close to 1 to be heard
    };

    // For the next `frames`, which belong at `elapsed` nanoseconds since the start.
    Step place(int64_t elapsed, int frames) {
        Step step;
        const double late = static_cast<double>(elapsed) / 1e9 - mTime;
        if (late < -kMaxError) {
            step.skip = true;
            return step;
        }
        if (late > kMaxError || !mStarted) {
            step.silence = static_cast<int>(std::max(0.0, late) * mRate);
            mTime += static_cast<double>(step.silence) / mRate;
            mSmoothLate = 0.0;
            mStarted = true;
        } else {
            mSmoothLate += (late - mSmoothLate) * 0.01;
        }
        step.speed = 1.0 - std::clamp(mSmoothLate * 0.05, -kMaxStretch, kMaxStretch);
        mTime += frames / (mRate * step.speed);
        return step;
    }

private:
    static constexpr double kMaxError = 0.06; // in seconds. Below it, mixing in bursts can be the reason
    static constexpr double kMaxStretch = 0.002;

    int mRate;
    bool mStarted = false;
    double mTime = 0.0; // where the sound so far ends
    double mSmoothLate = 0.0;
};

} // namespace recording
} // namespace tns
