// VI on an Aurora window: a virtual display that retraces 59.94 times a second.
//
// An Aurora frame is open whenever the game runs, because its graphics commands
// need one. Each retrace ends that frame, which shows the last GXCopyDisp in the
// window, handles the window's events, and opens the next one. Only the thread
// that called start() makes retraces happen, inside VI functions. The frame loop of
// this game calls none of those; GXCopyDisp of gx_aurora_bridge.cpp does it.
//
// TNS_AURORA_FRAMES=N (N > 0) ends the process with exit code 0 after N Aurora
// frames, so that automated smoke tests terminate.
//
// TNS_FAST_FORWARD=1 makes retraces happen without waiting for their time, for tests.
//
// With the setting frame_rate there are more pictures (tns/frame_rate.hpp). Sixty shows the additional one with the
// retrace that would repeat the last one. Those of Uncapped do not wait for a retrace, and are Aurora frames that
// nothing else counts.
//
// With TNS_HAS_TEST_RPC a client can also stop the game between two frames: see test_rpc.hpp. With 60 and uncapped
// that is only possible after a whole update.

// First: the SDK headers would include it inside extern "C"
#include <types.h>

#include <revolution/OS.h>
#include <revolution/VI.h>

#include "../../../include/tns/frame_rate.hpp"
#include "../ui/tns_ui.hpp"
#include "aurora_host.hpp"
#include "input_aurora.hpp"
#include "vi_aurora.hpp"

#ifdef TNS_HAS_TEST_RPC
#include "../test_rpc/game_commands.hpp"
#include "../test_rpc/test_rpc.hpp"
#endif

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <new>
#include <thread>

namespace host = tns::aurora_host;

namespace {

using Clock = std::chrono::steady_clock;

constexpr std::chrono::nanoseconds kRetracePeriod{tns::RETRACE_PERIOD_NS};

// After this many VIGetRetraceCount calls in a row the caller is taken to wait
// for a retrace in a loop, and sleeps until then.
constexpr u32 kPollsBeforeSleep = 64;

// How long other threads wait for a retrace before they go on without one. They
// must not hang while the display thread is busy or waits for them to end.
constexpr std::chrono::milliseconds kMaxWait{17};

struct RetraceSignal {
    std::mutex mutex;
    std::condition_variable condition;
};

RetraceSignal& retraceSignal() {
    // Never destroyed: threads still wait on it while the process exits
    alignas(RetraceSignal) static unsigned char storage[sizeof(RetraceSignal)];
    static RetraceSignal* signal = ::new (static_cast<void*>(storage)) RetraceSignal;
    return *signal;
}

std::atomic<std::thread::id> s_displayThread{};
std::atomic<s32> s_retraceCount{0};
std::atomic<VIRetraceCallback> s_preCallback{nullptr};
std::atomic<VIRetraceCallback> s_postCallback{nullptr};
std::atomic<VIScanMode> s_scanMode{VI_SCANMODE_PROG};

// The frame buffer that VISetNextFrameBuffer chose, the one that VIFlush passed
// on for the next retrace, and the one on display. Aurora has only one, which the
// last GXCopyDisp went to: these are just what the game reads back.
std::atomic<void*> s_nextFrameBuffer{nullptr};
std::atomic<void*> s_flushedFrameBuffer{nullptr};
std::atomic<void*> s_currentFrameBuffer{nullptr};

// Only for the display thread
Clock::time_point s_nextRetrace;
bool s_inRetrace = false;
u32 s_polls = 0;
u32 s_frames = 0;
u32 s_displayCopies = 0;

bool isDisplayThread() {
    return s_displayThread.load() == std::this_thread::get_id();
}

u32 frameLimit() {
    static const u32 limit = [] {
        const char* env = std::getenv("TNS_AURORA_FRAMES");
        const long value = env != nullptr ? std::strtol(env, nullptr, 10) : 0;
        return value > 0 && value <= INT32_MAX ? static_cast<u32>(value) : 0;
    }();
    return limit;
}

bool isFastForward() {
    static const bool enabled = [] {
        const char* env = std::getenv("TNS_FAST_FORWARD");
        return env != nullptr && env[0] == '1';
    }();
    return enabled;
}

[[noreturn]] void quit(const char* reason) {
    std::printf("[tns] %s: %u Aurora frames, %u display copies, %d retraces\n", reason, s_frames,
                s_displayCopies, s_retraceCount.load());
    host::shutdownAndExit(0);
}

// RenderManager::Render() is in the middle of an update that it draws more than once, and has pointers to what is
// drawn. Then only the display goes on. Input, events of the window, settings, the test RPC and the end of the game
// wait for the retrace of the update itself, when nothing is being drawn.
bool s_isShowingBetween = false;
bool isDrawing() { return s_isShowingBetween || tns::frame_rate::isBetween(); }

void openFrame() {
    const bool drawing = isDrawing();
    if (!drawing) {
        tns::input_aurora::update();
        host::setVsyncAllowed(!isFastForward());
    }
    for (;;) {
        if (!drawing && !host::pollEvents()) {
            quit("window closed");
        }
        if (host::beginFrame()) {
            return;
        }
        // Only the window's events can end this. If it is closed, there will be no more frame to wait for.
        if (drawing && !host::pumpEvents()) {
            quit("window closed");
        }
        // Nothing to draw to for now. The game stands still meanwhile.
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

void closeFrame() {
    host::endFrame();
}

void retrace() {
    s_polls = 0;
    s_inRetrace = true;

    closeFrame();
    s_frames++;
    host::noteRetrace();
    if (!isDrawing()) {
        if (frameLimit() != 0 && s_frames >= frameLimit()) {
            quit("TNS_AURORA_FRAMES reached");
        }
#ifdef TNS_HAS_TEST_RPC
        if (!tns::test_rpc::onFrame(s_frames, s_displayCopies)) {
            tns::test_rpc::shutdown();
            quit("ended by the test RPC client or the window");
        }
#endif
    }
    openFrame();

    // Missed retraces are dropped, not made up for
    s_nextRetrace += kRetracePeriod;
    const Clock::time_point now = Clock::now();
    // A fast game must not get ahead of the clock either
    if (s_nextRetrace < now || isFastForward()) {
        s_nextRetrace = now + kRetracePeriod;
    }

    // The callbacks run as interrupt handlers on the Wii
    const BOOL enabled = OSDisableInterrupts();
    s32 count;
    {
        std::lock_guard<std::mutex> lock(retraceSignal().mutex);
        count = ++s_retraceCount;
    }
    if (VIRetraceCallback callback = s_preCallback) {
        callback(static_cast<u32>(count));
    }
    s_currentFrameBuffer = s_flushedFrameBuffer.load();
    if (VIRetraceCallback callback = s_postCallback) {
        callback(static_cast<u32>(count));
    }
    OSRestoreInterrupts(enabled);

    retraceSignal().condition.notify_all();
    s_inRetrace = false;
}

void waitAndRetrace() {
    if (!isFastForward()) {
        std::this_thread::sleep_until(s_nextRetrace);
    }
    retrace();
}

void awaitRetrace() {
    const s32 start = s_retraceCount;
    {
        RetraceSignal& signal = retraceSignal();
        std::unique_lock<std::mutex> lock(signal.mutex);
        signal.condition.wait_for(lock, kMaxWait, [&] { return s_retraceCount != start; });
    }
    // A thread that was suspended or cancelled meanwhile stops here
    OSRestoreInterrupts(OSDisableInterrupts());
}

// --- The additional pictures of the setting frame_rate ---

enum class Pictures { One, Halfway, Many };
Pictures s_pictures = Pictures::One; // of the update that is being drawn
tns::frame_rate::PicturePace s_pace;
tns::frame_rate::PicturePlan s_plan;

double getSeconds(Clock::time_point time) {
    return std::chrono::duration<double>(time.time_since_epoch()).count();
}

// The game shows its pictures with even retraces.
bool isOddRetraceNext() { return (s_retraceCount & 1) == 0; }

} // namespace

bool tns::frame_rate::beginUpdate() {
    const config::FrameRate wanted = config::getFrameRate();
    s_pictures = Pictures::One;
    if (wanted == config::FrameRate::Vanilla) {
        s_pace.reset();
        return false;
    }
    const Clock::time_point now = Clock::now();
    if (!isFastForward() && !s_pace.update(getSeconds(now))) {
        return false;
    }
    if (wanted == config::FrameRate::Sixty || isFastForward()) {
        s_pictures = Pictures::Halfway;
    } else {
        s_pictures = Pictures::Many;
        s_plan.begin(getSeconds(isOddRetraceNext() ? s_nextRetrace + kRetracePeriod : s_nextRetrace));
    }
    return true;
}

bool tns::frame_rate::nextPicture(float& rate) {
    switch (s_pictures) {
    case Pictures::One:
        break;
    case Pictures::Halfway:
        s_pictures = Pictures::One;
        // If the update began late, the retrace it is for would be the one of the update itself
        rate = 0.5f;
        return isOddRetraceNext();
    case Pictures::Many:
        return s_plan.next(getSeconds(Clock::now()), rate);
    }
    return false;
}

void tns::frame_rate::showPicture(void* frameBuffer) {
    host::copyDisplay(frameBuffer, true);
    tns::vi_aurora::noteDisplayCopy();
    s_isShowingBetween = true;
    if (s_pictures != Pictures::Many) {
        VIWaitForRetrace();
        s_isShowingBetween = false;
        return;
    }
    // The retrace between the two of the game goes along with the first picture after it
    if (isOddRetraceNext() && Clock::now() >= s_nextRetrace) {
        retrace();
    } else {
        s_inRetrace = true;
        closeFrame();
        openFrame();
        s_inRetrace = false;
    }
    s_isShowingBetween = false;
    s_plan.finish(getSeconds(Clock::now()));
}

void tns::vi_aurora::start() {
    s_displayThread = std::this_thread::get_id();
    s_nextRetrace = Clock::now() + kRetracePeriod;
#ifdef TNS_HAS_TEST_RPC
    tns::test_rpc::connectGame();
#endif
    openFrame();
}

void tns::vi_aurora::stop() {
    closeFrame();
    s_frames++;
}

void tns::vi_aurora::noteDisplayCopy() {
    s_displayCopies++;
    tns::ui::noteGameFrame();
}

extern "C" {

void VIInit(void) {}

VIRetraceCallback VISetPreRetraceCallback(VIRetraceCallback callback) {
    return s_preCallback.exchange(callback);
}

VIRetraceCallback VISetPostRetraceCallback(VIRetraceCallback callback) {
    return s_postCallback.exchange(callback);
}

void VIWaitForRetrace(void) {
    if (!isDisplayThread()) {
        awaitRetrace();
    } else if (!s_inRetrace) {
        waitAndRetrace();
    }
}

s32 VIGetRetraceCount(void) {
    if (isDisplayThread() && !s_inRetrace) {
        if (Clock::now() >= s_nextRetrace) {
            retrace();
        } else if (++s_polls >= kPollsBeforeSleep) {
            waitAndRetrace();
        }
    }
    return s_retraceCount;
}

void VIConfigure(const GXRenderModeObj* rmo) {
    s_scanMode = static_cast<VIScanMode>(VI_TVMODE_SCANMODE(rmo->viTVmode));
    host::configureVideo(rmo);
}

void VIConfigurePan(u16, u16, u16, u16) {}

// The retrace callbacks of the game call this too
void VIFlush(void) {
    s_flushedFrameBuffer = s_nextFrameBuffer.load();
}

void VISetNextFrameBuffer(void* frameBuffer) {
    s_nextFrameBuffer = frameBuffer;
}

void* VIGetCurrentFrameBuffer(void) {
    return s_currentFrameBuffer;
}

// Not implemented: the window keeps its last picture.
void VISetBlack(BOOL) {}

u32 VIGetCurrentLine(void) {
    return 0;
}

// Progressive until VIConfigure selects something else, to match the DTV status
VIScanMode VIGetScanMode(void) {
    return s_scanMode;
}

} // extern "C"
