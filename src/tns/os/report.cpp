// Messages and errors (OSError.h, OSContext.h, OSFatal.h).

#include "os_internal.hpp"

#include <cstdio>
#include <cstdlib>

extern "C" {

// Exceptions that the game wants for floating point. The PC does not raise any.
u32 __OSFpscrEnableBits = 0xF8;

// Kept, but no CPU exception of the host reaches these handlers.
OSErrorHandler __OSErrorTable[OS_ERR_MAX];

void OSVReport(const char* msg, va_list arg) {
    std::vfprintf(stdout, msg, arg);
    // What was printed last matters most when the process dies
    std::fflush(stdout);
}

void OSReport(const char* msg, ...) {
    va_list list;
    va_start(list, msg);
    OSVReport(msg, list);
    va_end(list);
}

void OSRegisterVersion(const char* ver) { OSReport("%s\n", ver); }

// Does not take the interrupt lock: another thread may hold it for good, and the
// message matters more than its place among the others.
void OSPanic(const char* file, int line, const char* msg, ...) {
    va_list list;
    va_start(list, msg);
    OSVReport(msg, list);
    va_end(list);
    OSReport(" in \"%s\" on line %d.\n", file, line);
    std::abort();
}

void OSFatal(GXColor, GXColor, const char* msg) {
    OSReport("%s\n", msg);
    std::abort();
}

OSErrorHandler OSSetErrorHandler(u16 error, OSErrorHandler handler) {
    if (error >= OS_ERR_MAX) {
        return nullptr;
    }

    tns::os::InterruptLock lock;
    OSErrorHandler old = __OSErrorTable[error];
    __OSErrorTable[error] = handler;
    return old;
}

void OSDumpContext(const OSContext* ctx) {
    OSReport("------------------------- Context %p -------------------------\n",
             static_cast<const void*>(ctx));
    if (ctx == nullptr) {
        return;
    }

    for (int i = 0; i < 16; i++) {
        OSReport("r%-2d  = 0x%08x (%14d)  r%-2d  = 0x%08x (%14d)\n", i,
                 ctx->gpr[i], static_cast<s32>(ctx->gpr[i]), i + 16,
                 ctx->gpr[i + 16], static_cast<s32>(ctx->gpr[i + 16]));
    }
    OSReport("LR   = 0x%08x                   CR   = 0x%08x\n", ctx->lr,
             ctx->cr);
    OSReport("SRR0 = 0x%08x                   SRR1 = 0x%08x\n", ctx->srr0,
             ctx->srr1);
}

} // extern "C"
