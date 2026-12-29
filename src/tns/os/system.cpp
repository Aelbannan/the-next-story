// The console itself: its start and identity (OS.h), its buttons (OSStateTM.h),
// how the program ends (OSReset.h) and OSCrc.h.

#include "os_internal.hpp"

#include <cstdio>
#include <cstdlib>

namespace {

OSStateCallback sPowerCallback;
OSStateCallback sResetCallback;

OSStateCallback exchange(OSStateCallback& slot, OSStateCallback callback) {
    tns::os::InterruptLock lock;
    OSStateCallback old = slot;
    slot = callback;
    return old;
}

// Ends the process without destroying static objects: other threads of the
// game are still running and use them.
[[noreturn]] void endProcess(const char* reason) {
    OSReport("[OS] %s\n", reason);
    std::fflush(nullptr);
    std::_Exit(EXIT_SUCCESS);
}

} // namespace

extern "C" {

// The arenas and the clock set themselves up when they are first used. What is
// left is to make the thread that starts the game the main thread of the OS.
void OSInit(void) { OSGetCurrentThread(); }

// The first four characters of the ID on the disc, SLSEXJ. DWC sends them to its
// servers and takes the region from the last one.
const char* OSGetAppGamename(void) { return "SLSE"; }

u8 OSGetAppType(void) { return OS_APP_TYPE_DVD; }

u32 OSGetConsoleType(void) { return OS_CONSOLE_RVL_PP_2_2; }

// The PC has neither button, so nothing calls these yet.
OSStateCallback OSSetPowerCallback(OSStateCallback callback) {
    return exchange(sPowerCallback, callback);
}

OSStateCallback OSSetResetCallback(OSStateCallback callback) {
    return exchange(sResetCallback, callback);
}

void OSShutdownSystem(void) { endProcess("shutdown"); }

void OSReturnToMenu(void) { endProcess("return to menu"); }

void OSReturnToDataManager(void) { endProcess("return to data manager"); }

// The game's data cannot be put back to its initial state in the same process,
// so for now a restart only ends it.
void OSRestart(u32) { endProcess("restart"); }

// Every process is a cold start.
u32 OSGetResetCode(void) { return 0; }

// CRC-16/ARC, four bits at a time
u16 OSCalcCRC16(const u8* array, s32 length) {
    static const u16 table[16] = {
        0x0000, 0xCC01, 0xD801, 0x1400, 0xF001, 0x3C00, 0x2800, 0xE401,
        0xA001, 0x6C00, 0x7800, 0xB401, 0x5000, 0x9C01, 0x8801, 0x4400};

    u32 crc = 0;
    for (s32 i = 0; i < length; i++) {
        crc = (crc >> 4) ^ table[(crc ^ array[i]) & 0xF];
        crc = (crc >> 4) ^ table[(crc ^ (array[i] >> 4)) & 0xF];
    }
    return static_cast<u16>(crc);
}

} // extern "C"
