// Variables that the console keeps at fixed addresses in low memory
// (OSHardware.h).
//
// Only those that the game reads are here. This file does not include the SDK:
// its header defines the variables itself unless it declares them `extern`.

#include <types.h>

extern "C" {

extern u32 OS_BUS_CLOCK_SPEED;
extern u32 OS_CPU_CLOCK_SPEED;
extern u32 __OSBusClock;
extern u64 OS_NWC24_USER_ID;
extern u8 OS_NWC24_USER_ID_BUFFER[32];

// The macros of OSTime.h divide by the clock speeds
u32 OS_BUS_CLOCK_SPEED = 243000000;
u32 OS_CPU_CLOCK_SPEED = 729000000;

// The bus clock under the name that GameSpy has for it (rvl/os/osThread.h)
u32 __OSBusClock = 243000000;

// On the console these are the same memory. NWC24Config.c only flushes the
// cache of the second one.
u64 OS_NWC24_USER_ID = 0;
u8 OS_NWC24_USER_ID_BUFFER[32] = {};

} // extern "C"
