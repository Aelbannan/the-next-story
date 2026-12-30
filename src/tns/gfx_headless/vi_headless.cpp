// Headless VI: a virtual display that retraces as fast as the main loop asks.
//
// Only one thread makes retraces happen: the first to call VIInit, which runs
// the frame loop. Others wait for the retraces of that thread, or else they would
// run the display clock away from the game. The frame loop of this game does not
// call VIWaitForRetrace; GXCopyDisp of gx_headless.cpp does it.
//
// TNS_HEADLESS_MAX_FRAMES=N (N > 0) ends the process with exit code 0 once N
// retraces have happened, so that automated smoke tests terminate.

// First: the SDK headers would include it inside extern "C"
#include <types.h>

#include <revolution/OS.h>
#include <revolution/VI.h>

#include "../../../include/tns/frame_rate.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <new>
#include <thread>
#include <utility>

namespace {

class InterruptLock {
public:
    InterruptLock() : mEnabled(OSDisableInterrupts()) {}
    ~InterruptLock() { OSRestoreInterrupts(mEnabled); }
    InterruptLock(const InterruptLock&) = delete;
    InterruptLock& operator=(const InterruptLock&) = delete;

private:
    BOOL mEnabled;
};

// Sets a flag for as long as the scope runs, even if a callback throws
class ScopedFlag {
public:
    explicit ScopedFlag(bool& flag) : mFlag(flag) { mFlag = true; }
    ~ScopedFlag() { mFlag = false; }
    ScopedFlag(const ScopedFlag&) = delete;
    ScopedFlag& operator=(const ScopedFlag&) = delete;

private:
    bool& mFlag;
};

// Nothing raises a retrace interrupt here, but a loop may busy-wait on
// VIGetRetraceCount. After this many reads in a row without other VI activity,
// the reader is taken to be such a loop and a retrace happens. Counting reads
// keeps runs independent of the clock.
constexpr u32 kPollsPerRetrace = 1024;

// How long other threads wait for a retrace before they go on without one. On
// the Wii the display never stops, so they must not hang while the main thread
// is busy or waits for them to end.
constexpr std::chrono::milliseconds kMaxWait{17};

struct RetraceSignal {
    std::mutex mutex;
    std::condition_variable condition;
};

RetraceSignal& retraceSignal() {
    // Never destroyed: threads still wait on it while the process exits. Not on the
    // heap: the operator new of the game takes a mutex, and interrupts may be
    // disabled here.
    alignas(RetraceSignal) static unsigned char storage[sizeof(RetraceSignal)];
    static RetraceSignal* signal = new (storage) RetraceSignal;
    return *signal;
}

// Identifies a thread by the address of a thread-local
thread_local char t_threadTag;
std::atomic<const char*> s_displayThread{nullptr};

std::atomic<s32> s_retraceCount{0};
std::atomic<u32> s_polls{0};
std::atomic<VIRetraceCallback> s_preCallback{nullptr};
std::atomic<VIRetraceCallback> s_postCallback{nullptr};

// The frame buffer that VISetNextFrameBuffer chose, the one that VIFlush passed
// on for the next retrace, and the one on display
std::atomic<void*> s_nextFrameBuffer{nullptr};
std::atomic<void*> s_flushedFrameBuffer{nullptr};
std::atomic<void*> s_currentFrameBuffer{nullptr};
std::atomic_flag s_exiting = ATOMIC_FLAG_INIT;
thread_local bool t_inRetrace = false;

std::atomic<VIScanMode> s_scanMode{VI_SCANMODE_PROG};

// Whether the caller is the thread that makes retraces happen. The role goes to
// the first thread that asks.
bool isDisplayThread() {
    const char* expected = nullptr;
    return s_displayThread.compare_exchange_strong(expected, &t_threadTag) ||
           expected == &t_threadTag;
}

s32 frameLimit() {
    static const s32 limit = [] {
        const char* env = std::getenv("TNS_HEADLESS_MAX_FRAMES");
        const long value = env != nullptr ? std::strtol(env, nullptr, 10) : 0;
        return value > 0 && value <= INT32_MAX ? static_cast<s32>(value) : 0;
    }();
    return limit;
}

// Without static destructors, as other threads still use the objects.
[[noreturn]] void exitNow() {
    std::fflush(nullptr);
    std::_Exit(0);
}

void retrace() {
    s32 count;
    {
        // The callbacks run as interrupt handlers on the Wii
        InterruptLock interruptLock;

        s_polls = 0;
        {
            std::lock_guard lock(retraceSignal().mutex);
            count = ++s_retraceCount;
        }

        ScopedFlag inRetrace(t_inRetrace);
        if (VIRetraceCallback cb = s_preCallback) {
            cb(static_cast<u32>(count));
        }
        s_currentFrameBuffer = s_flushedFrameBuffer.load();
        if (VIRetraceCallback cb = s_postCallback) {
            cb(static_cast<u32>(count));
        }
    }
    retraceSignal().condition.notify_all();

    const s32 limit = frameLimit();
    if (limit > 0 && count >= limit && !s_exiting.test_and_set()) {
        std::printf("[tns] headless run finished: %d retraces\n", count);
        exitNow();
    }
}

void awaitRetrace() {
    const s32 start = s_retraceCount;
    {
        RetraceSignal& signal = retraceSignal();
        std::unique_lock lock(signal.mutex);
        signal.condition.wait_for(lock, kMaxWait, [&] { return s_retraceCount != start; });
    }
    // A thread that was suspended or cancelled meanwhile stops here
    OSRestoreInterrupts(OSDisableInterrupts());
}

bool s_drawsHalfway = false; // only for the display thread

} // namespace

// There is no time here, so both settings add one picture to an update.
bool tns::frame_rate::beginUpdate() {
    s_drawsHalfway = config::getFrameRate() != config::FrameRate::Vanilla;
    return s_drawsHalfway;
}

bool tns::frame_rate::nextPicture(float& rate) {
    rate = 0.5f;
    return std::exchange(s_drawsHalfway, false) && (s_retraceCount & 1) == 0;
}

void tns::frame_rate::showPicture(void*) { VIWaitForRetrace(); }

extern "C" {

void VIInit(void) {
    isDisplayThread();
}

VIRetraceCallback VISetPreRetraceCallback(VIRetraceCallback callback) {
    return s_preCallback.exchange(callback);
}

VIRetraceCallback VISetPostRetraceCallback(VIRetraceCallback callback) {
    return s_postCallback.exchange(callback);
}

void VIWaitForRetrace(void) {
    if (!isDisplayThread()) {
        awaitRetrace();
        return;
    }

    // The Wii sleeps here, which lets other threads run
    std::this_thread::yield();
    retrace();
}

s32 VIGetRetraceCount(void) {
    if (!t_inRetrace && isDisplayThread() && ++s_polls >= kPollsPerRetrace) {
        std::this_thread::yield();
        retrace();
    }
    return s_retraceCount;
}

void VIConfigure(const GXRenderModeObj* rmo) {
    s_scanMode = static_cast<VIScanMode>(VI_TVMODE_SCANMODE(rmo->viTVmode));
}

void VIConfigurePan(u16, u16, u16, u16) {}

void VIFlush(void) {
    s_polls = 0;
    s_flushedFrameBuffer = s_nextFrameBuffer.load();
}

void VISetNextFrameBuffer(void* frameBuffer) {
    s_nextFrameBuffer = frameBuffer;
}

void* VIGetCurrentFrameBuffer(void) {
    return s_currentFrameBuffer;
}

void VISetBlack(BOOL) {}

u32 VIGetCurrentLine(void) {
    return 0;
}

// Progressive until VIConfigure selects something else, to match the DTV status
VIScanMode VIGetScanMode(void) {
    return s_scanMode;
}

} // extern "C"
