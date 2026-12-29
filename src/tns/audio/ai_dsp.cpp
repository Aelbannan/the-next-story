// The parts of AI and DSP (AI.h, DSP.h) that the software AX has no use for: it
// drives itself (ax_driver.cpp) and needs no program on a DSP.

// First: the SDK headers would include it inside extern "C"
#include <types.h>

#include <revolution/AI.h>
#include <revolution/DSP.h>

#include "ax_internal.hpp"

#include "../os/os_internal.hpp"

#include <atomic>

using tns::os::InterruptLock;

namespace {

std::atomic<bool> sAiReady{false};
std::atomic<u32> sDspSampleRate{AI_DSP_32KHZ};
std::atomic<u32> sDmaLength{0};
std::atomic<bool> sDspReady{false};
const s16* sDmaBuffer; // protected by the interrupt lock

} // namespace

const s16* tns::audio::takeDmaBuffer(u32* length) {
    const s16* buffer = sDmaBuffer;
    *length = sDmaLength;
    sDmaBuffer = nullptr;
    return buffer;
}

extern "C" {

// ---------------------------------------------------------------------------
// AI. AIRegisterDMACallback is in ax_driver.cpp.
// ---------------------------------------------------------------------------

void AIInit(void*) { sAiReady = true; }
BOOL AICheckInit(void) { return sAiReady; }

void AIInitDMA(void* buffer, u32 length) {
    InterruptLock lock;
    sDmaBuffer = static_cast<const s16*>(buffer);
    sDmaLength = length;
}
void AIStartDMA(void) {}
void AIStopDMA(void) {}
u32 AIGetDMABytesLeft(void) { return 0; }
u32 AIGetDMALength(void) { return sDmaLength; }

// There is no buffer: the mix of AX goes straight to the device. THPSimple then has
// nothing but the sound of the movie in its own, which ax_driver.cpp adds to the mix.
u32 AIGetDMAStartAddr(void) { return 0; }

void AISetDSPSampleRate(u32 rate) { sDspSampleRate = rate; }
u32 AIGetDSPSampleRate(void) { return sDspSampleRate; }

// ---------------------------------------------------------------------------
// DSP: takes every mail and task, and never answers
// ---------------------------------------------------------------------------

void DSPInit(void) { sDspReady = true; }
BOOL DSPCheckInit(void) { return sDspReady; }

// Whether the DSP has yet to read the last mail
BOOL DSPCheckMailToDSP(void) { return FALSE; }
BOOL DSPCheckMailFromDSP(void) { return FALSE; }
DSPMail DSPReadMailFromDSP(void) { return nullptr; }
void DSPSendMailToDSP(DSPMail) {}
void DSPAssertInt(void) {}

DSPTask* DSPAddTask(DSPTask* task) {
    InterruptLock lock;
    task->state = DSP_TASK_STATE_0;
    task->flags = DSP_TASK_ACTIVE;
    return task;
}

DSPTask* DSPCancelTask(DSPTask* task) {
    InterruptLock lock;
    task->flags = task->flags | DSP_TASK_CANCELED;
    return task;
}

DSPTask* DSPAssertTask(DSPTask* task) { return task; }

} // extern "C"
