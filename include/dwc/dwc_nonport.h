// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
// What the DWC library needs from the console.
#ifndef DWC_NONPORT_H
#define DWC_NONPORT_H

#include <types.h>

#include <revolution/os/OSHardware.h>
#include <revolution/os/OSTime.h>

#ifdef __cplusplus
extern "C" {
#endif

// Copies a buffer; faster than memcpy when both addresses are aligned alike.
void DWCi_Np_CPUCopyFast(void* dst, const void* src, u32 size);


// Friend code of the console, 0 if it cannot be read.
u64 DWCi_Np_GetConsoleId(void);

// Name of the console and of the game.
const char* DWCi_Np_GetConsoleName(void);
const char* DWCi_Np_GetAppGameName(void);

// The time base runs at a quarter of the bus clock, which the OS globals hold.
#define DWC_BUS_CLOCK OS_BUS_CLOCK_SPEED
#define DWCi_Np_TicksToMilliSeconds(ticks) ((ticks) / (DWC_BUS_CLOCK / 4 / 1000))
#define DWCi_Np_MilliSecondsToTicks(msec) ((u64)(msec) * (DWC_BUS_CLOCK / 4 / 1000))


static inline s64 DWCi_Np_GetTick(void) {
    return OSGetTime();
}

// Conversion between the byte order of the host and little endian. The console is big-endian, all other hosts are
// little-endian. The checksum of the user data and the check value of a friend key also depend on it.
#ifdef __MWERKS__
static inline u16 DWCi_HtoLEs(u16 data) {
    return (data >> 8) | (data << 8);
}

static inline u32 DWCi_HtoLEl(u32 data) {
    u32 tmp = ((data >> 8) & 0x00FF00FF) | ((data << 8) & 0xFF00FF00);
    return (tmp >> 16) | (tmp << 16);
}
#else
static inline u16 DWCi_HtoLEs(u16 data) {
    return data;
}

static inline u32 DWCi_HtoLEl(u32 data) {
    return data;
}
#endif

static inline u16 DWCi_LEtoHs(u16 data) {
    return DWCi_HtoLEs(data);
}

static inline u32 DWCi_LEtoHl(u32 data) {
    return DWCi_HtoLEl(data);
}

static inline void DWCi_Np_ToLE(const void* srcp, void* dstp, u32 size) {
    u32 i;

    for (i = 0; i < size / 4; i++) {
        ((u32*)dstp)[i] = DWCi_HtoLEl(((const u32*)srcp)[i]);
    }
}

#ifdef __cplusplus
}
#endif

#endif
