// Drives the mixer (AX.h, AI.h).
//
// One thread stands in for the audio interface of the console, which asks for
// a frame every 3 ms. With a device it keeps a few frames queued there, so the
// device sets the pace. Without one it follows the clock, and the game runs the
// same but silent.
//
// TNS_AUDIO_NULL=1 never opens a device.
// TNS_AUDIO_LOG=1 prints once a second how many voices play and how loud the
// mix is, to check the sound of an unattended run.
//
// THPSimple hooks the DMA callback and gives the audio interface buffers of its
// own (AIInitDMA), with the sound of the movie. They are added to the mix.

#include "ax_internal.hpp"

#include "audio_output.hpp"

#include "../os/os_internal.hpp"

#include <revolution/AI.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

using tns::os::InterruptLock;

namespace {

using Clock = std::chrono::steady_clock;

constexpr auto FRAME_TIME = std::chrono::milliseconds(3);

// What the device has to bridge while the game holds the interrupt lock: 48 ms
constexpr int QUEUE_FRAMES = AX_SAMPLES_PER_FRAME * 16;

// A device that takes nothing for this long is gone or paused. The game waits
// for its sounds, so it must go on without the device.
constexpr auto STALL_TIME = std::chrono::milliseconds(250);

bool sInitialized; // protected by the interrupt lock
AIDMACallback sDmaCallback;

// Counts AXInit and shutdown, so that a thread notices that it is not wanted
// anymore. Nobody has to wait for it, which the interrupt lock would not allow.
std::atomic<u32> sGeneration;

std::atomic<tns::audio::OutputTap> sOutputTap{nullptr};

bool isEnabled(const char* variable) {
    const char* value = std::getenv(variable);
    return value != nullptr && *value != '\0' && std::strcmp(value, "0") != 0;
}

// Only for the audio thread
class LevelLog {
public:
    LevelLog() : mEnabled(isEnabled("TNS_AUDIO_LOG")) {}

    void add(const s16* samples, int runningVoices) {
        if (!mEnabled) {
            return;
        }
        for (int i = 0; i < AX_SAMPLES_PER_FRAME * tns::audio::OUTPUT_CHANNELS; i++) {
            const int sample = samples[i];
            mSquares += static_cast<f64>(sample) * sample;
            mPeak = std::max(mPeak, std::abs(sample));
        }
        mMaxVoices = std::max(mMaxVoices, runningVoices);
        if (++mFrames % FRAMES_PER_LINE != 0) {
            return;
        }
        constexpr int COUNT =
            FRAMES_PER_LINE * AX_SAMPLES_PER_FRAME * tns::audio::OUTPUT_CHANNELS;
        std::printf("[audio] frame %u: %d voices, rms %.1f, peak %d\n", mFrames,
                    mMaxVoices, std::sqrt(mSquares / COUNT), mPeak);
        std::fflush(stdout);
        mSquares = 0.0;
        mPeak = 0;
        mMaxVoices = 0;
    }

private:
    static constexpr u32 FRAMES_PER_LINE = 1000 / 3;

    const bool mEnabled;
    u32 mFrames = 0;
    f64 mSquares = 0.0;
    int mPeak = 0;
    int mMaxVoices = 0;
};

s16 addClamped(int a, int b) {
    return static_cast<s16>(std::clamp(a + b, -32768, 32767));
}

// Adds the buffer that the DMA callback has set, if any. The audio interface
// plays the right channel first.
void mixDmaBuffer(s16* samples) {
    u32 length;
    const s16* dma = tns::audio::takeDmaBuffer(&length);
    if (dma == nullptr) {
        return;
    }
    const u32 frames =
        std::min<u32>(length / (2 * sizeof(s16)), AX_SAMPLES_PER_FRAME);
    for (u32 i = 0; i < frames; i++) {
        samples[i * 2] = addClamped(samples[i * 2], dma[i * 2 + 1]);
        samples[i * 2 + 1] = addClamped(samples[i * 2 + 1], dma[i * 2]);
    }
}

// False if the thread has to end.
bool renderNext(u32 generation, s16* samples, int* runningVoices) {
    InterruptLock lock;
    if (generation != sGeneration) {
        return false;
    }
    *runningVoices = tns::audio::renderFrame(samples);
    if (sDmaCallback != nullptr) {
        sDmaCallback();
        mixDmaBuffer(samples);
    }
    return true;
}

// `queued` is what the device had before these samples, or -1 without one. The queue fills up in bursts, but what comes
// early is not heard earlier.
void tapOutput(const s16* samples, int queued) {
    if (const tns::audio::OutputTap tap = sOutputTap.load(std::memory_order_acquire)) {
        const int early = queued >= 0 && queued < QUEUE_FRAMES ? QUEUE_FRAMES - queued : 0;
        tap(samples, AX_SAMPLES_PER_FRAME, AX_SAMPLE_RATE, -1000000000LL * early / AX_SAMPLE_RATE);
    }
}

void audioMain(void* arg) {
    using namespace tns::audio;

    const u32 generation = static_cast<u32>(reinterpret_cast<uintptr_t>(arg));
    LevelLog log;
    int voices = 0;

    s16 samples[AX_SAMPLES_PER_FRAME * OUTPUT_CHANNELS];
    Clock::time_point next = Clock::now();
    Clock::time_point lastPush = next;

    while (generation == sGeneration) {
        const Clock::time_point now = Clock::now();
        const int queued = queuedOutputFrames();

        if (queued >= 0 && queued < QUEUE_FRAMES) {
            if (!renderNext(generation, samples, &voices)) {
                break;
            }
            pushOutput(samples, AX_SAMPLES_PER_FRAME);
            tapOutput(samples, queued);
            log.add(samples, voices);
            lastPush = now;
            next = now + FRAME_TIME;
        } else if (queued >= 0 && now - lastPush < STALL_TIME) {
            next = now + FRAME_TIME;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        } else if (now < next) {
            std::this_thread::sleep_until(next);
        } else {
            if (!renderNext(generation, samples, &voices)) {
                break;
            }
            tapOutput(samples, -1);
            log.add(samples, voices);
            // Catches up on short delays, but not after a long stop
            next = now - next > STALL_TIME ? now + FRAME_TIME
                                           : next + FRAME_TIME;
        }
    }
}

// The first owner of the DMA callback. Others that hook it call the previous
// one, as nw4r does without a check, so there has to be one.
void ignoreDma() {}

} // namespace

namespace tns {
namespace audio {

void setOutputTap(OutputTap tap) { sOutputTap.store(tap, std::memory_order_release); }

void shutdown() {
    {
        InterruptLock lock;
        sGeneration++;
        sInitialized = false;
    }
    closeOutput();
}

} // namespace audio
} // namespace tns

extern "C" {

void AXInit(void) {
    u32 generation;
    {
        InterruptLock lock;
        if (sInitialized) {
            return;
        }
        sInitialized = true;
        tns::audio::resetVoices();
        tns::audio::resetMixer();
        sDmaCallback = ignoreDma;
        generation = ++sGeneration;
    }

    static const bool registered = std::atexit(tns::audio::shutdown) == 0;
    (void)registered;

    if (!isEnabled("TNS_AUDIO_NULL")) {
        tns::audio::openOutput(AX_SAMPLE_RATE);
    }
    tns::os::startNativeThread(
        audioMain, reinterpret_cast<void*>(static_cast<uintptr_t>(generation)));
}

void AXInitEx(u32) {
    AXInit();
}

BOOL AXIsInit(void) {
    InterruptLock lock;
    return sInitialized;
}

// Has no effect on the hardware of the host
void AXSetCompressor(BOOL) {}

AIDMACallback AIRegisterDMACallback(AIDMACallback callback) {
    InterruptLock lock;
    const AIDMACallback old = sDmaCallback;
    sDmaCallback = callback;
    return old;
}

} // extern "C"
