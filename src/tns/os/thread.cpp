// Threads (OSThread.h) on native threads.
//
// The fields of OSThread and OSThreadQueue are used as on the console and the
// interrupt lock protects them. What differs from the console:
//
// - Threads run at the same time. A priority only orders the threads that wait
//   in a queue; it does not keep other threads from running.
// - A thread that another thread suspends or cancels stops the next time it
//   takes or releases the interrupt lock, which nearly every OS call does. Code
//   that never calls the OS is not stopped.
// - A thread that ends in the middle of its function (OSExitThread,
//   OSCancelThread) throws ThreadExit up to runThread, so that the native thread
//   ends too. The destructors on its stack run, which they do not on the console.
//   Only then does the thread count as ended: until runThread calls finishThread,
//   it keeps its OSThread and its mutexes, and its destructors can use the OS.
//   The build must let functions with C linkage throw (/EHs without /EHc).
//   Threads that OSCreateThread did not make have no runThread to go back to and
//   are parked for good.
// - OSCancelThread returns once the other thread has ended, because the caller
//   may then free what that thread uses (gsiCancelResolvingHostname does). It
//   therefore waits for as long as the thread stays away from the OS.

#include "os_internal.hpp"

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <new>
#include <thread>

#if defined(_WIN32)
#include <process.h>
#else
#include <pthread.h>
#endif

using tns::os::InterruptLock;
using tns::os::NO_SAFEPOINT;

namespace {

// The value that a thread gives to OSJoinThread. It has 32 bits, like OSThread::val.
constexpr u32 CANCELLED_VALUE = 0xFFFFFFFF;

struct ThreadExit {
    u32 val;
};

// Protected by the interrupt lock.
struct NativeThread {
    OSThread* thread = nullptr; // not valid anymore once finished is set
    OSThreadFunc func = nullptr; // NULL if OSCreateThread did not make the thread
    void* arg = nullptr;
    tns::os::Condition wake;
    u32 id = 0; // see tagThread
    bool started = false;
    bool cancelled = false; // has to end, or is ending
    bool finished = false;  // has ended

    // Counts the list, the native thread and those that wait for its end.
    int references = 0;
    NativeThread* next = nullptr;
    bool listed = false;

    // Replaces an OSThread whose memory was reused while the thread still ran
    OSThread orphan;
};

// All threads that the OS knows. One that can be joined stays until then.
NativeThread* sThreads;

NativeThread* newNative(OSThread* thread) {
    void* memory = std::malloc(sizeof(NativeThread));
    if (memory == nullptr) {
        OSPanic(__FILE__, __LINE__, "no memory for a thread");
    }
    NativeThread* native = ::new (memory) NativeThread;
    native->thread = thread;
    return native;
}

void release(NativeThread* native) {
    if (--native->references == 0) {
        native->~NativeThread();
        std::free(native);
    }
}

void enlist(NativeThread* native) {
    native->next = sThreads;
    native->listed = true;
    native->references++;
    sThreads = native;
}

void unlist(NativeThread* native) {
    if (!native->listed) {
        return;
    }
    NativeThread** it = &sThreads;
    while (*it != native) {
        it = &(*it)->next;
    }
    *it = native->next;
    native->listed = false;
    release(native);
}

// Notified whenever a thread has ended or is cancelled.
tns::os::Condition& threadEnded() {
    static tns::os::Immortal<tns::os::Condition> cond;
    return cond.get();
}

thread_local NativeThread* tCurrent = nullptr;
thread_local bool tExiting = false;

std::atomic<s32> sSchedulerDisabled(0);

// A thread that is ending cannot be stopped again: an exception from one of the
// destructors that run now would terminate the process.
bool mustEnd(const NativeThread* native) { return native->cancelled && !tExiting; }

// GameSpy cancels its threads through a copy of their OSThread (gsiCancelThread
// takes it by value). A number in a register that nothing else uses tells which
// thread a copy is of.
constexpr u32 TAG_MAGIC = FOURCC('T', 'H', 'R', 'D');

void tagThread(NativeThread* native) {
    static u32 lastId = 0; // protected by the interrupt lock
    native->id = ++lastId;
    native->thread->context.gqr[0] = TAG_MAGIC;
    native->thread->context.gqr[1] = native->id;
}

NativeThread* findExact(const OSThread* thread) {
    NativeThread* it = sThreads;
    while (it != nullptr && it->thread != thread) {
        it = it->next;
    }
    return it;
}

// Also accepts a copy.
NativeThread* findNative(const OSThread* thread) {
    NativeThread* native = findExact(thread);
    if (native == nullptr && thread->context.gqr[0] == TAG_MAGIC) {
        native = sThreads;
        while (native != nullptr && native->id != thread->context.gqr[1]) {
            native = native->next;
        }
    }
    return native;
}

void initThread(OSThread* thread, s32 prio, u16 flags) {
    std::memset(thread, 0, sizeof(OSThread));
    thread->state = OS_THREAD_STATE_READY;
    thread->attr = flags;
    thread->priority = prio;
    thread->base = prio;
    thread->val = CANCELLED_VALUE;
}

// Gives an OSThread to a thread that OSCreateThread did not make: the main
// thread, or one of the host's.
NativeThread* adoptCurrentThread() {
    // Lives as long as the process, as other threads may keep the pointer.
    struct Adopted {
        OSThread thread;
        u32 stackEnd;
    };
    Adopted* adopted = static_cast<Adopted*>(std::malloc(sizeof(Adopted)));
    if (adopted == nullptr) {
        OSPanic(__FILE__, __LINE__, "no memory for a thread");
    }
    initThread(&adopted->thread, 16, OS_THREAD_DETACHED);
    adopted->stackEnd = OS_THREAD_STACK_MAGIC;
    adopted->thread.state = OS_THREAD_STATE_RUNNING;
    adopted->thread.stackBase = &adopted->stackEnd;
    adopted->thread.stackEnd = &adopted->stackEnd;

    NativeThread* native = newNative(&adopted->thread);
    native->started = true;

    InterruptLock lock(NO_SAFEPOINT);
    tagThread(native);
    enlist(native);
    tCurrent = native;
    return native;
}

NativeThread* currentNative() {
    return tCurrent != nullptr ? tCurrent : adoptCurrentThread();
}

void finishThread(NativeThread* native, u32 val);

// Ends the current thread. The interrupt lock is held.
[[noreturn]] void leaveThread(NativeThread* native, u32 val) {
    native->cancelled = true; // nobody else has to stop it
    if (native->func == nullptr) {
        finishThread(native, val);
        for (;;) {
            native->wake.wait();
        }
    }
    tExiting = true;
    // The destructors run with interrupts enabled
    OSEnableInterrupts();
    throw ThreadExit{val};
}

// Waits until the current thread may run. Does not return if it has to end.
void waitUntilRunnable(NativeThread* native) {
    native->wake.wait([native] {
        return mustEnd(native) ||
               (native->thread->state != OS_THREAD_STATE_SLEEPING &&
                (tExiting || native->thread->suspend <= 0));
    });
    if (mustEnd(native)) {
        leaveThread(native, CANCELLED_VALUE);
    }
    native->thread->state = OS_THREAD_STATE_RUNNING;
}

// Queues are sorted by priority, first come first served.
void enqueue(OSThreadQueue* queue, OSThread* thread) {
    OSThread* next = queue->head;
    while (next != nullptr && next->priority <= thread->priority) {
        next = next->link.next;
    }
    OSThread* prev = next != nullptr ? next->link.prev : queue->tail;

    thread->queue = queue;
    thread->link.prev = prev;
    thread->link.next = next;
    (prev != nullptr ? prev->link.next : queue->head) = thread;
    (next != nullptr ? next->link.prev : queue->tail) = thread;
}

void dequeue(OSThread* thread) {
    OSThreadQueue* queue = thread->queue;
    OSThread* prev = thread->link.prev;
    OSThread* next = thread->link.next;

    (prev != nullptr ? prev->link.next : queue->head) = next;
    (next != nullptr ? next->link.prev : queue->tail) = prev;
    thread->queue = nullptr;
    thread->link.prev = nullptr;
    thread->link.next = nullptr;
}

// Ends a thread for the game, after its last use of the OS. Whoever waits for it
// may reuse the OSThread as soon as the interrupt lock is released.
void finishThread(NativeThread* native, u32 val) {
    OSThread* thread = native->thread;
    const bool detached = (thread->attr & OS_THREAD_DETACHED) != 0;
    if (detached) {
        thread->state = OS_THREAD_STATE_EXITED;
    } else {
        thread->state = OS_THREAD_STATE_MORIBUND;
        thread->val = val;
    }
    thread->mutex = nullptr;

    __OSUnlockAllMutex(thread);
    OSWakeupThread(&thread->queueJoin);

    native->finished = true;
    threadEnded().notifyAll();
    if (detached) {
        unlist(native);
    }
}

// Asks a thread that was started to end.
void requestEnd(NativeThread* native) {
    native->cancelled = true;
    native->wake.notifyAll();
    threadEnded().notifyAll();
}

void threadMain(void* arg) {
    NativeThread* native = static_cast<NativeThread*>(arg);
    tCurrent = native;
    try {
        // Leaves if the thread was cancelled before it got here
        OSDisableInterrupts();
        native->thread->state = OS_THREAD_STATE_RUNNING;
        OSEnableInterrupts();

        void* val = native->func(native->arg);

        OSDisableInterrupts();
        finishThread(native, static_cast<u32>(reinterpret_cast<uintptr_t>(val)));
    } catch (const ThreadExit& exit) {
        // Everything on the stack is destroyed now
        OSDisableInterrupts();
        finishThread(native, exit.val);
    }
    tCurrent = nullptr;
    release(native);
    OSEnableInterrupts();
}

#if !defined(_WIN32)
struct NativeStart {
    void (*entry)(void*);
    void* arg;
};

extern "C" void* nativeEntry(void* arg) {
    const NativeStart start = *static_cast<NativeStart*>(arg);
    std::free(arg);
    start.entry(start.arg);
    return nullptr;
}
#endif

} // namespace

// std::thread would use the operator new of the game.
void tns::os::startNativeThread(void (*entry)(void*), void* arg) {
#if defined(_WIN32)
    const bool started = _beginthread(entry, 0, arg) != static_cast<uintptr_t>(-1);
#else
    bool started = false;
    void* memory = std::malloc(sizeof(NativeStart));
    if (memory != nullptr) {
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
        // macOS gives threads only 512 KB. Windows gives them 1 MB.
        constexpr size_t MIN_STACK_SIZE = 1024 * 1024;
        size_t stackSize = 0;
        pthread_attr_getstacksize(&attr, &stackSize);
        if (stackSize < MIN_STACK_SIZE) {
            pthread_attr_setstacksize(&attr, MIN_STACK_SIZE);
        }

        pthread_t thread;
        started = pthread_create(&thread, &attr, nativeEntry,
                                 ::new (memory) NativeStart{entry, arg}) == 0;
        pthread_attr_destroy(&attr);
    }
#endif
    if (!started) {
        OSPanic(__FILE__, __LINE__, "cannot start a thread");
    }
}

void tns::os::threadSafepoint() {
    if (tExiting) {
        return;
    }
    NativeThread* native = tCurrent;
    if (native != nullptr && (native->cancelled || native->thread->suspend > 0)) {
        waitUntilRunnable(native);
    }
}

extern "C" {

void OSInitThreadQueue(OSThreadQueue* queue) {
    queue->head = nullptr;
    queue->tail = nullptr;
}

OSThread* OSGetCurrentThread(void) { return currentNative()->thread; }

BOOL OSIsThreadTerminated(OSThread* thread) {
    InterruptLock lock;
    return thread->state == OS_THREAD_STATE_EXITED ||
           thread->state == OS_THREAD_STATE_MORIBUND;
}

BOOL OSIsThreadSuspended(OSThread* thread) {
    InterruptLock lock;
    return thread->suspend > 0;
}

// Only counts: a native thread cannot keep the others from running.
s32 OSDisableScheduler(void) { return sSchedulerDisabled.fetch_add(1); }
s32 OSEnableScheduler(void) { return sSchedulerDisabled.fetch_sub(1); }

void OSYieldThread(void) {
    // Taking the lock is a point where the thread can be suspended
    { InterruptLock lock; }
    std::this_thread::yield();
}

// Other threads run meanwhile, even if the caller disabled interrupts. Ends early
// if the thread is cancelled.
void OSSleepTicks(s64 ticks) {
    NativeThread* native = currentNative();
    InterruptLock lock;
    tns::os::threadSafepoint();

    const s64 start = OSGetTime();
    for (s64 passed = 0; passed < ticks && !mustEnd(native);
         passed = OSGetTime() - start) {
        native->wake.waitTicks(ticks - passed);
    }
    tns::os::threadSafepoint();
}

BOOL OSCreateThread(OSThread* thread, OSThreadFunc func, void* funcArg,
                    void* stackBegin, u32 stackSize, s32 prio, u16 flags) {
    if (prio < OS_PRIORITY_MIN || prio > OS_PRIORITY_MAX) {
        return FALSE;
    }

    NativeThread* native = newNative(thread);
    native->func = func;
    native->arg = funcArg;

    InterruptLock lock(NO_SAFEPOINT);

    // The memory may still belong to another thread. It is not initialized
    // otherwise, so findNative must not look at it.
    if (NativeThread* old = findExact(thread)) {
        if (old->started && !old->finished) {
            // What it had in the OSThread is lost
            initThread(&old->orphan, OS_PRIORITY_MAX, OS_THREAD_DETACHED);
            old->thread = &old->orphan;
            requestEnd(old);
        } else {
            unlist(old);
        }
    }

    initThread(thread, prio, flags & OS_THREAD_DETACHED);
    thread->suspend = 1;

    // The native thread has a stack of its own. The game only looks at the
    // magic number at the end of this one.
    thread->stackBase = static_cast<u32*>(stackBegin);
    thread->stackEnd =
        reinterpret_cast<u32*>(static_cast<u8*>(stackBegin) - stackSize);
    *thread->stackEnd = OS_THREAD_STACK_MAGIC;

    tagThread(native);
    enlist(native);
    return TRUE;
}

void OSExitThread(OSThread* val) {
    NativeThread* native = currentNative();
    tns::os::disableInterruptsNoSafepoint();
    leaveThread(native, static_cast<u32>(reinterpret_cast<uintptr_t>(val)));
}

void OSCancelThread(OSThread* copyOrThread) {
    NativeThread* self = currentNative();
    InterruptLock lock;

    // One that is not known anymore has ended
    NativeThread* native = findNative(copyOrThread);
    if (native == nullptr || native->finished) {
        return;
    }

    if (native == self) {
        if (!tExiting) {
            leaveThread(self, CANCELLED_VALUE);
        }
        return;
    }

    if (!native->started) {
        finishThread(native, CANCELLED_VALUE);
        return;
    }

    // It may have been cancelled already, and be waiting for a mutex in one of the
    // destructors. That wait must go on.
    if (!native->cancelled) {
        OSThread* thread = native->thread;
        if (thread->state == OS_THREAD_STATE_SLEEPING) {
            dequeue(thread);
            thread->state = OS_THREAD_STATE_READY;
        }
        requestEnd(native);
    }

    native->references++;
    threadEnded().wait([native, self] { return native->finished || mustEnd(self); });
    release(native);
    // Two threads may cancel each other
    tns::os::threadSafepoint();
}

void OSDetachThread(OSThread* thread) {
    InterruptLock lock;

    thread->attr |= OS_THREAD_DETACHED;
    if (thread->state == OS_THREAD_STATE_MORIBUND) {
        // It has ended already, and nobody is going to join it
        thread->state = OS_THREAD_STATE_EXITED;
        if (NativeThread* native = findExact(thread)) {
            unlist(native);
        }
    }
    OSWakeupThread(&thread->queueJoin);
}

// val points to 32 bits, as in the SDK (OSThread.c), although its header only says
// void*. Writing a pointer there would overwrite what is behind them.
BOOL OSJoinThread(OSThread* thread, void* val) {
    InterruptLock lock;

    if (!(thread->attr & OS_THREAD_DETACHED) &&
        thread->state != OS_THREAD_STATE_MORIBUND &&
        thread->state != OS_THREAD_STATE_EXITED &&
        thread->queueJoin.head == nullptr) {
        OSSleepThread(&thread->queueJoin);
    }

    if (thread->state != OS_THREAD_STATE_MORIBUND) {
        return FALSE;
    }

    if (val != nullptr) {
        std::memcpy(val, &thread->val, sizeof(thread->val));
    }
    if (NativeThread* native = findExact(thread)) {
        unlist(native);
    }
    thread->state = OS_THREAD_STATE_EXITED;
    return TRUE;
}

s32 OSResumeThread(OSThread* thread) {
    InterruptLock lock;

    const s32 suspend = thread->suspend;
    if (suspend <= 0) {
        thread->suspend = 0;
        return suspend;
    }

    if (--thread->suspend == 0) {
        // One that was cancelled before it started never does
        NativeThread* native = findExact(thread);
        if (native != nullptr && !native->finished) {
            if (native->started) {
                native->wake.notifyAll();
            } else {
                native->started = true;
                native->references++;
                tns::os::startNativeThread(threadMain, native);
            }
        }
    }
    return suspend;
}

s32 OSSuspendThread(OSThread* thread) {
    InterruptLock lock;

    const s32 suspend = thread->suspend++;

    // Another thread stops by itself, at its next safepoint
    if (tCurrent != nullptr && tCurrent->thread == thread) {
        tns::os::threadSafepoint();
    }
    return suspend;
}

void OSSleepThread(OSThreadQueue* queue) {
    NativeThread* native = currentNative();
    InterruptLock lock;

    native->thread->state = OS_THREAD_STATE_SLEEPING;
    enqueue(queue, native->thread);
    waitUntilRunnable(native);
}

void OSWakeupThread(OSThreadQueue* queue) {
    InterruptLock lock;

    while (OSThread* thread = queue->head) {
        dequeue(thread);
        thread->state = OS_THREAD_STATE_READY;
        if (NativeThread* native = findExact(thread)) {
            native->wake.notifyAll();
        }
    }
}

BOOL OSSetThreadPriority(OSThread* thread, s32 prio) {
    if (prio < OS_PRIORITY_MIN || prio > OS_PRIORITY_MAX) {
        return FALSE;
    }

    InterruptLock lock;
    thread->base = prio;
    thread->priority = prio;

    if (thread->state == OS_THREAD_STATE_SLEEPING) {
        OSThreadQueue* queue = thread->queue;
        dequeue(thread);
        enqueue(queue, thread);
    }
    return TRUE;
}

s32 OSGetThreadPriority(OSThread* thread) { return thread->base; }

} // extern "C"
