// Variables that the console keeps at fixed addresses in low memory
// (OSHardware.h).
//
// Only those that the game reads are here.

#include <types.h>

#include <revolution/os/OSHardware.h>

extern "C" {

// The macros of OSTime.h divide by the clock speeds
u32 OS_BUS_CLOCK_SPEED = 243000000;
u32 OS_CPU_CLOCK_SPEED = 729000000;

// On the console these are the same memory. NWC24Config.c only flushes the
// cache of the second one.
u64 OS_NWC24_USER_ID = 0;
u8 OS_NWC24_USER_ID_BUFFER[32] = {};

} // extern "C"
