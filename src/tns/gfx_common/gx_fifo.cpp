// The FIFO of the CPU and a GPU without a picture; see gx_fifo.hpp.

#include "gx_fifo.hpp"

#include <revolution/OS.h>
#include <revolution/VI.h>

#include <cstdlib>
#include <cstring>
#include <utility>

using tns::gx::Command;

namespace {

// Load and store the private layout of an opaque GX object
template <typename T, typename Obj>
T load(const Obj* obj) {
    static_assert(sizeof(T) <= sizeof(Obj), "layout does not fit the public object");
    T data;
    std::memcpy(&data, obj, sizeof(T));
    return data;
}

template <typename T, typename Obj>
void store(Obj* obj, const T& data) {
    static_assert(sizeof(T) <= sizeof(Obj), "layout does not fit the public object");
    std::memcpy(obj, &data, sizeof(T));
}

// The callbacks run as interrupt handlers on the Wii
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

// --- FIFO and GPU ---

// What a command takes up in the FIFO, so that the write pointer tells pictures
// apart. The game takes it as a breakpoint. The memory itself is never written.
constexpr u32 kCommandSize = 32;

// Retraces until a GPU that is stopped at a breakpoint is taken to stay there.
// Two are enough for atn::GraphicsDevice, which can skip every other one.
constexpr int kMaxAwaitedRetraces = 8;

// Ring buffer of the commands that are written, but not yet executed. Without a
// constructor or destructor to run, as the game may draw before main and during
// exit.
class CommandQueue {
public:
    bool empty() const { return mSize == 0; }
    size_t size() const { return mSize; }

    void push(const Command& command) {
        if (mSize == mCapacity) {
            grow();
        }
        mData[(mHead + mSize) % mCapacity] = command;
        mSize++;
    }

    // The queue must not be empty
    Command pop() {
        const Command command = mData[mHead];
        mHead = (mHead + 1) % mCapacity;
        mSize--;
        return command;
    }

    void clear() {
        mHead = 0;
        mSize = 0;
    }

private:
    void grow() {
        const size_t capacity = mCapacity != 0 ? mCapacity * 2 : 64;
        Command* data = static_cast<Command*>(std::malloc(capacity * sizeof(Command)));
        if (data == nullptr) {
            std::abort();
        }
        for (size_t i = 0; i < mSize; i++) {
            data[i] = mData[(mHead + i) % mCapacity];
        }
        std::free(mData);
        mData = data;
        mCapacity = capacity;
        mHead = 0;
    }

    Command* mData = nullptr; // never freed: the game may still draw during exit
    size_t mCapacity = 0;
    size_t mHead = 0;
    size_t mSize = 0;
};

alignas(32) u8 s_dummyFifo[2 * kCommandSize];
GXFifoObj s_initFifo;

// Used by CPU and GPU
GXFifoObjImpl s_fifo = {s_dummyFifo,
                        s_dummyFifo + sizeof(s_dummyFifo) - 4,
                        sizeof(s_dummyFifo),
                        s_dummyFifo + sizeof(s_dummyFifo) - 4,
                        s_dummyFifo,
                        s_dummyFifo,
                        s_dummyFifo};
CommandQueue s_commands;
bool s_gpuRunning = false;
OSThread* s_gxThread = nullptr;

void* s_breakPt = nullptr;
bool s_breakPtHit = false;
GXBreakPtCallback s_breakPtCallback = nullptr;

u16 s_drawSyncToken = 0;
GXDrawSyncCallback s_drawSyncCallback = nullptr;
GXDrawDoneCallback s_drawDoneCallback = nullptr;

// Executes commands up to the breakpoint. The callbacks may move that, or write
// commands: the call that already runs goes on with those.
void runGpu() {
    InterruptLock lock;
    if (s_gpuRunning) {
        return;
    }

    ScopedFlag running(s_gpuRunning);
    while (true) {
        if (s_breakPt != nullptr && s_fifo.readPtr == s_breakPt) {
            if (s_breakPtHit) {
                break;
            }
            s_breakPtHit = true;
            if (s_breakPtCallback != nullptr) {
                s_breakPtCallback();
            }
            continue;
        }
        if (s_commands.empty()) {
            break;
        }

        const Command command = s_commands.pop();
        s_fifo.readPtr = command.end;
        if (command.kind == Command::DrawSync) {
            s_drawSyncToken = command.token;
            if (s_drawSyncCallback != nullptr) {
                s_drawSyncCallback(command.token);
            }
        } else if (command.kind == Command::DrawDone && s_drawDoneCallback != nullptr) {
            s_drawDoneCallback();
        }
    }
}

void setBreakPt(void* breakPt) {
    InterruptLock lock;
    s_breakPt = breakPt;
    s_breakPtHit = false;
    runGpu();
}

bool isGpuStopped() {
    InterruptLock lock;
    return !s_commands.empty();
}

} // namespace

void tns::gx::writeCommand(Command::Kind kind, u16 token) {
    InterruptLock lock;
    const size_t offset = static_cast<size_t>(s_fifo.writePtr - s_fifo.base) + kCommandSize;
    s_fifo.writePtr = offset + kCommandSize <= s_fifo.size ? s_fifo.base + offset : s_fifo.base;
    s_commands.push({kind, token, s_fifo.writePtr});
    runGpu();
}

void tns::gx::awaitGpu() {
    for (int i = 0; i < kMaxAwaitedRetraces && isGpuStopped(); i++) {
        VIWaitForRetrace();
    }
}

void tns::gx::abortCommands() {
    InterruptLock lock;
    s_commands.clear();
    s_fifo.readPtr = s_fifo.writePtr;
    s_breakPt = nullptr;
    s_breakPtHit = false;
}

GXFifoObj* tns::gx::initFifo(void* base, u32 size) {
    s_gxThread = OSGetCurrentThread();
    GXInitFifoBase(&s_initFifo, base, size);
    GXSetCPUFifo(&s_initFifo);
    return &s_initFifo;
}

extern "C" {

// ---------------------------------------------------------------------------
// FIFO
// ---------------------------------------------------------------------------

void GXInitFifoBase(GXFifoObj* fifo, void* base, u32 size) {
    if (base == nullptr || size < sizeof(s_dummyFifo)) {
        base = s_dummyFifo;
        size = sizeof(s_dummyFifo);
    }

    GXFifoObjImpl impl = {};
    impl.base = static_cast<u8*>(base);
    impl.end = impl.base + size - 4;
    impl.size = size;
    impl.hiWatermark = impl.end;
    impl.loWatermark = impl.base;
    impl.readPtr = impl.base;
    impl.writePtr = impl.base;
    store(fifo, impl);
}

// The FIFO never fills up
void GXInitFifoLimits(GXFifoObj*, u32, u32) {}

void GXSetCPUFifo(const GXFifoObj* fifo) {
    if (fifo != nullptr) {
        InterruptLock lock;
        s_commands.clear();
        s_fifo = load<GXFifoObjImpl>(fifo);
    }
}

// Always the FIFO of the CPU
void GXSetGPFifo(const GXFifoObj*) {}

GXBool GXGetCPUFifo(GXFifoObj* fifo) {
    InterruptLock lock;
    GXFifoObjImpl impl = s_fifo;
    impl.count = static_cast<u32>(s_commands.size()) * kCommandSize;
    impl.bind_cpu = GX_TRUE;
    impl.bind_gp = GX_TRUE;
    store(fifo, impl);
    return GX_TRUE;
}

GXBool GXGetGPFifo(GXFifoObj* fifo) {
    return GXGetCPUFifo(fifo);
}

void GXSaveCPUFifo(GXFifoObj* fifo) {
    GXGetCPUFifo(fifo);
}

void GXGetFifoPtrs(const GXFifoObj* fifo, void** readPtr, void** writePtr) {
    const GXFifoObjImpl impl = load<GXFifoObjImpl>(fifo);
    *readPtr = impl.readPtr;
    *writePtr = impl.writePtr;
}

u32 GXGetFifoCount(GXFifoObj* fifo) {
    return load<GXFifoObjImpl>(fifo).count;
}

u8 GXGetFifoWrap(GXFifoObj* fifo) {
    return load<GXFifoObjImpl>(fifo).wrap;
}

void GXGetFifoStatus(GXFifoObj* fifo, GXBool* overhi, GXBool* underlow, u32* count,
                     GXBool* cpuWrite, GXBool* gpRead, GXBool* wrap) {
    const GXFifoObjImpl impl = load<GXFifoObjImpl>(fifo);
    *overhi = GX_FALSE;
    *underlow = GX_TRUE;
    *count = impl.count;
    *cpuWrite = impl.bind_cpu;
    *gpRead = impl.bind_gp;
    *wrap = impl.wrap;
}

void GXGetGPStatus(GXBool* overhi, GXBool* underlow, GXBool* readIdle, GXBool* cmdIdle,
                   GXBool* breakPt) {
    InterruptLock lock;
    *overhi = GX_FALSE;
    *underlow = GX_TRUE;
    *readIdle = GX_TRUE;
    *cmdIdle = GX_TRUE;
    *breakPt = s_breakPtHit;
}

OSThread* GXGetCurrentGXThread(void) {
    return s_gxThread;
}

u32 GXResetOverflowCount(void) {
    return 0;
}

GXBreakPtCallback GXSetBreakPtCallback(GXBreakPtCallback callback) {
    InterruptLock lock;
    return std::exchange(s_breakPtCallback, callback);
}

// Calls the callback before it returns if the GPU is already there
void GXEnableBreakPt(void* breakPt) {
    setBreakPt(breakPt);
}

void GXDisableBreakPt(void) {
    setBreakPt(nullptr);
}

// ---------------------------------------------------------------------------
// Synchronization
// ---------------------------------------------------------------------------

GXDrawDoneCallback GXSetDrawDoneCallback(GXDrawDoneCallback callback) {
    InterruptLock lock;
    return std::exchange(s_drawDoneCallback, callback);
}

void GXSetDrawSync(u16 token) {
    writeCommand(Command::DrawSync, token);
}

u16 GXReadDrawSync(void) {
    InterruptLock lock;
    return s_drawSyncToken;
}

GXDrawSyncCallback GXSetDrawSyncCallback(GXDrawSyncCallback callback) {
    InterruptLock lock;
    return std::exchange(s_drawSyncCallback, callback);
}

} // extern "C"
