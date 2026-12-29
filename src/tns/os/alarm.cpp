// Alarms (OSAlarm.h). One thread stands in for the decrementer interrupt: it
// sleeps until the first alarm is due and calls the handler with interrupts
// disabled. After OSCancelAlarm returns, the handler is not running anymore.
//
// As on the console, a handler must not wait (OSSleepThread, a mutex that
// another thread holds, ...): no other alarm goes off until it returns.
//
// Windows wakes threads every 15.6 ms unless the process asks for more
// (timeBeginPeriod, which SDL calls). Shorter periods skip alarms until then.

#include "os_internal.hpp"

#include <cstdlib>

using tns::os::InterruptLock;

namespace {

// Protected by the interrupt lock
OSAlarmQueue sQueue; // sorted by the time the alarms are due
bool sThreadStarted;
bool sStopped;

tns::os::Condition& queueChanged() {
    static tns::os::Immortal<tns::os::Condition> cond;
    return cond.get();
}

// OSCreateAlarm does not clear the links, so they do not tell.
bool isQueued(const OSAlarm* alarm) {
    for (const OSAlarm* it = sQueue.head; it != nullptr; it = it->next) {
        if (it == alarm) {
            return true;
        }
    }
    return false;
}

void removeAlarm(OSAlarm* alarm) {
    (alarm->prev != nullptr ? alarm->prev->next : sQueue.head) = alarm->next;
    (alarm->next != nullptr ? alarm->next->prev : sQueue.tail) = alarm->prev;
    alarm->prev = nullptr;
    alarm->next = nullptr;
}

void insertAlarm(OSAlarm* alarm) {
    OSAlarm* next = sQueue.head;
    while (next != nullptr && next->end <= alarm->end) {
        next = next->next;
    }
    OSAlarm* prev = next != nullptr ? next->prev : sQueue.tail;

    alarm->prev = prev;
    alarm->next = next;
    (prev != nullptr ? prev->next : sQueue.head) = alarm;
    (next != nullptr ? next->prev : sQueue.tail) = alarm;
}

// The first time of a periodic alarm that is after now. An alarm that is due
// right now must not get the same time again: it would go off twice.
s64 nextPeriod(const OSAlarm* alarm, s64 now) {
    if (alarm->start > now) {
        return alarm->start;
    }
    return alarm->start +
           ((now - alarm->start) / alarm->period + 1) * alarm->period;
}

void alarmMain(void*) {
    static OSContext context;

    OSDisableInterrupts();
    while (!sStopped) {
        OSAlarm* alarm = sQueue.head;
        if (alarm == nullptr) {
            queueChanged().wait();
            continue;
        }

        const s64 now = OSGetTime();
        if (alarm->end > now) {
            queueChanged().waitTicks(alarm->end - now);
            continue;
        }

        OSAlarmHandler handler = alarm->handler;
        removeAlarm(alarm);
        if (alarm->period > 0) {
            alarm->end = nextPeriod(alarm, now);
            insertAlarm(alarm);
        } else {
            alarm->handler = nullptr;
        }

        // The handler may cancel, set or free the alarm
        if (handler != nullptr) {
            handler(alarm, &context);
        }

        // Let other threads in between two alarms
        OSEnableInterrupts();
        OSDisableInterrupts();
    }
    OSEnableInterrupts();
}

// The handlers must not run while the game's objects are being destroyed.
void stopAlarms() {
    InterruptLock lock;
    sStopped = true;
    queueChanged().notifyAll();
}

void startAlarm(OSAlarm* alarm, OSAlarmHandler handler) {
    alarm->handler = handler;
    insertAlarm(alarm);

    if (!sThreadStarted) {
        sThreadStarted = true;
        std::atexit(stopAlarms);
        tns::os::startNativeThread(alarmMain, nullptr);
    }
    queueChanged().notifyAll();
}

} // namespace

extern "C" {

void OSCreateAlarm(OSAlarm* alarm) {
    alarm->handler = nullptr;
    alarm->tag = 0;
}

void OSSetAlarm(OSAlarm* alarm, s64 tick, OSAlarmHandler handler) {
    InterruptLock lock;
    OSCancelAlarm(alarm);

    alarm->period = 0;
    alarm->end = OSGetTime() + tick;
    startAlarm(alarm, handler);
}

// tick is the time of the first alarm, not a delay.
void OSSetPeriodicAlarm(OSAlarm* alarm, s64 tick, s64 period,
                        OSAlarmHandler handler) {
    InterruptLock lock;
    OSCancelAlarm(alarm);

    alarm->period = period;
    alarm->start = tick;
    alarm->end = period > 0 ? nextPeriod(alarm, OSGetTime()) : tick;
    startAlarm(alarm, handler);
}

void OSCancelAlarm(OSAlarm* alarm) {
    InterruptLock lock;
    if (isQueued(alarm)) {
        removeAlarm(alarm);
    }
    alarm->handler = nullptr;
}

void OSSetAlarmTag(OSAlarm* alarm, u32 tag) { alarm->tag = tag; }

void OSSetAlarmUserData(OSAlarm* alarm, void* userData) {
    alarm->userData = userData;
}

void* OSGetAlarmUserData(const OSAlarm* alarm) { return alarm->userData; }

} // extern "C"
