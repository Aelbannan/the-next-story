// NWC24 (WiiConnect24) and what DWC needs along with it to ask for the friend code of the
// console. A PC has no scheduler that downloads in the background and no such code: the
// scheduler only counts how often it was suspended, and a code is never made. DWC then goes on
// with the console ID 0.

// First, as the SDK headers include it (and with it C++ headers) inside extern "C".
#include <types.h>

#include <revolution/NWC24.h>
#include <revolution/VF/VFInternal.h>
#include <revolution/nwc24/NWC24Manage.h>

#include <atomic>

namespace {

std::atomic<s32> sSuspendCount{0};
std::atomic<bool> sIsBlocked{false}; // nothing may open the message library

} // namespace

extern "C" {

// Both return how often the scheduler is suspended now, or a negative error.
s32 NWC24SuspendScheduler(void) { return ++sSuspendCount; }

s32 NWC24ResumeScheduler(void) {
    s32 count = sSuspendCount;
    while (count > 0 && !sSuspendCount.compare_exchange_weak(count, count - 1)) {
    }
    return count > 0 ? count - 1 : 0;
}

NWC24Err NWC24iRequestGenerateUserId(u64*, u32*) { return NWC24_ERR_NOT_SUPPORTED; }

// The game never opens the message library.
BOOL NWC24IsMsgLibOpened(void) { return FALSE; }
BOOL NWC24IsMsgLibOpenedByTool(void) { return FALSE; }
BOOL NWC24IsMsgLibOpenBlocking(void) { return sIsBlocked ? TRUE : FALSE; }

NWC24Err NWC24BlockOpenMsgLib(BOOL block) {
    if (sIsBlocked.exchange(block != FALSE) != (block != FALSE)) {
        return NWC24_OK;
    }
    return block ? NWC24_ERR_BUSY : NWC24_ERR_LIB_NOT_OPENED;
}

// VF, the FAT file system in the NAND. DWC only starts it for NWC24.
void VFInitEx(void*, u32) {}
void VFFinalize(void) {}
BOOL VFIsAvailable(void) { return FALSE; }

} // extern "C"
