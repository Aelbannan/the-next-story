#ifndef TNS_OS_INTERNAL_HPP
#define TNS_OS_INTERNAL_HPP

// Before the SDK, which includes it inside of extern "C"
#include <types.h>

#include <revolution/OS.h>

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <new>

namespace tns {
namespace os {

constexpr u32 BUS_CLOCK = 243000000;
constexpr u32 CPU_CLOCK = 729000000;
constexpr s64 TICKS_PER_SEC = BUS_CLOCK / 4;

// atn/MemoryManager.cpp replaces the global operators new and delete. Without a tag
// new is malloc, but delete has to look up whose block it gets. Nothing in this
// directory calls them: no containers, no std::thread, no
// std::condition_variable_any (it allocates its mutex). Use static memory, or
// std::malloc.

// A static object that is never destroyed: threads still use it while the
// process exits.
template <typename T>
class Immortal {
public:
    Immortal() : mObject(::new (static_cast<void*>(mMemory)) T) {}
    T& get() { return *mObject; }

    Immortal(const Immortal&) = delete;
    Immortal& operator=(const Immortal&) = delete;

private:
    alignas(T) unsigned char mMemory[sizeof(T)];
    T* mObject;
};

// The lock behind OSDisableInterrupts.
//
// A thread takes it once however deeply its calls nest, because the interrupt
// state is a flag and not a count. Waiting on a Condition therefore always
// releases it.
std::mutex& interruptMutex();

// A condition variable for the interrupt lock, which must be held. Waiting
// releases it meanwhile, even if the caller had disabled interrupts.
class Condition {
public:
    void wait() {
        std::unique_lock<std::mutex> lock(interruptMutex(), std::adopt_lock);
        mCond.wait(lock);
        lock.release();
    }

    template <typename Predicate>
    void wait(Predicate isDone) {
        while (!isDone()) {
            wait();
        }
    }

    // May return early. Waits for a minute at most, so that the conversion of the
    // ticks cannot overflow.
    void waitTicks(s64 ticks) {
        const s64 step = ticks < 60 * TICKS_PER_SEC ? ticks : 60 * TICKS_PER_SEC;
        const s64 nsec = step * 8000 / (TICKS_PER_SEC / 125000) + 1;
        std::unique_lock<std::mutex> lock(interruptMutex(), std::adopt_lock);
        mCond.wait_for(lock, std::chrono::nanoseconds(nsec));
        lock.release();
    }

    void notifyAll() { mCond.notify_all(); }

private:
    std::condition_variable mCond;
};

// Starts a detached native thread. Ends the process if the host has none left.
void startNativeThread(void (*entry)(void*), void* arg);

// Stops here while the current thread is suspended, and for good once it is
// cancelled. The interrupt lock must be held.
void threadSafepoint();

// OSDisableInterrupts, but the current thread neither stops nor ends in it.
BOOL disableInterruptsNoSafepoint();

struct NoSafepoint {};
constexpr NoSafepoint NO_SAFEPOINT{};

class InterruptLock {
public:
    InterruptLock() : mEnabled(OSDisableInterrupts()) {}
    explicit InterruptLock(NoSafepoint) : mEnabled(disableInterruptsNoSafepoint()) {}
    // Unlike OSRestoreInterrupts, this never disables them: a thread that is ending
    // has enabled them for its destructors (leaveThread).
    ~InterruptLock() {
        if (mEnabled) {
            OSEnableInterrupts();
        }
    }

    InterruptLock(const InterruptLock&) = delete;
    InterruptLock& operator=(const InterruptLock&) = delete;

private:
    BOOL mEnabled;
};

} // namespace os
} // namespace tns

#endif
