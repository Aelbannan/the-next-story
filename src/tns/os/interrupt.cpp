// Interrupts (OSInterrupt.h) as one lock for the whole process.

#include "os_internal.hpp"

namespace {

// Whether the current thread holds the lock.
thread_local bool tDisabled = false;

} // namespace

std::mutex& tns::os::interruptMutex() {
    static Immortal<std::mutex> mutex;
    return mutex.get();
}

BOOL tns::os::disableInterruptsNoSafepoint() {
    if (tDisabled) {
        return FALSE;
    }
    interruptMutex().lock();
    tDisabled = true;
    return TRUE;
}

extern "C" {

// These return whether interrupts were enabled before the call, like the SDK.

BOOL OSDisableInterrupts(void) {
    if (!tns::os::disableInterruptsNoSafepoint()) {
        return FALSE;
    }

    tns::os::threadSafepoint();
    return TRUE;
}

BOOL OSEnableInterrupts(void) {
    if (!tDisabled) {
        return TRUE;
    }

    tDisabled = false;
    tns::os::interruptMutex().unlock();
    return FALSE;
}

BOOL OSRestoreInterrupts(BOOL status) {
    return status ? OSEnableInterrupts() : OSDisableInterrupts();
}

} // extern "C"
