// Mutexes and conditions (OSMutex.h). They are recursive and know the thread that owns them.
// The owner does not inherit the priority of the threads that wait: priorities
// do not decide which native thread runs.

#include "os_internal.hpp"

using tns::os::InterruptLock;

namespace {

void acquire(OSMutex* mutex, OSThread* thread) {
    mutex->thread = thread;
    mutex->count = 1;

    OSMutexQueue& owned = thread->queueMutex;
    mutex->link.prev = owned.tail;
    mutex->link.next = nullptr;
    (owned.tail != nullptr ? owned.tail->link.next : owned.head) = mutex;
    owned.tail = mutex;
}

void release(OSMutex* mutex) {
    OSMutexQueue& owned = mutex->thread->queueMutex;
    (mutex->link.prev != nullptr ? mutex->link.prev->link.next : owned.head) = mutex->link.next;
    (mutex->link.next != nullptr ? mutex->link.next->link.prev : owned.tail) = mutex->link.prev;

    mutex->thread = nullptr;
    mutex->count = 0;
    OSWakeupThread(&mutex->queue);
}

} // namespace

extern "C" {

void OSInitMutex(OSMutex* mutex) {
    OSInitThreadQueue(&mutex->queue);
    mutex->thread = nullptr;
    mutex->count = 0;
}

BOOL OSTryLockMutex(OSMutex* mutex) {
    OSThread* thread = OSGetCurrentThread();
    InterruptLock lock;

    if (mutex->thread == nullptr) {
        acquire(mutex, thread);
        return TRUE;
    }
    if (mutex->thread == thread) {
        mutex->count++;
        return TRUE;
    }
    return FALSE;
}

// A cancelled thread ends in here, as it would on the console. It must therefore
// not be cancelled while it is in a destructor or an operator delete that locks a
// mutex, unless it is ending already.
void OSLockMutex(OSMutex* mutex) {
    OSThread* thread = OSGetCurrentThread();
    InterruptLock lock;

    while (!OSTryLockMutex(mutex)) {
        thread->mutex = mutex;
        OSSleepThread(&mutex->queue);
        thread->mutex = nullptr;
    }
}

// Destructors call this (nw4r::ut::detail::AutoLock), so a cancelled thread must
// not end in here: ThreadExit would leave the destructor and terminate.
void OSUnlockMutex(OSMutex* mutex) {
    OSThread* thread = OSGetCurrentThread();
    InterruptLock lock(tns::os::NO_SAFEPOINT);

    if (mutex->thread == thread && --mutex->count == 0) {
        release(mutex);
    }
}

void OSInitCond(OSCond* cond) { OSInitThreadQueue(&cond->queue); }

void OSSignalCond(OSCond* cond) { OSWakeupThread(&cond->queue); }

void __OSUnlockAllMutex(OSThread* thread) {
    InterruptLock lock;

    while (thread->queueMutex.head != nullptr) {
        release(thread->queueMutex.head);
    }
}

} // extern "C"
