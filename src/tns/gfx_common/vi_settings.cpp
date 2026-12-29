// VI settings that do not depend on the graphics backend: a PC has no NTSC
// signal to filter, and dims its screen by itself.

// First: the SDK headers would include it inside extern "C"
#include <types.h>

#include <revolution/VI.h>

#include <atomic>

namespace {

std::atomic<BOOL> s_dimmingEnabled{TRUE};
std::atomic<s32> s_timeToDimming{VI_DM_DEFAULT};

} // namespace

extern "C" {

void VISetGamma(VIGamma) {}
void VISetTrapFilter(VIBool) {}

u32 VIGetTvFormat(void) {
    return VI_TVFORMAT_NTSC;
}

u32 VIGetDTVStatus(void) {
    return 1;
}

// Retraces left until the screen dims. The idle counter never runs here.
u32 VIGetDimmingCount(void) {
    switch (s_timeToDimming) {
    case VI_DM_10M:
        return 10 * 60 * 60;
    case VI_DM_15M:
        return 15 * 60 * 60;
    default:
        return 5 * 60 * 60;
    }
}

BOOL VIEnableDimming(BOOL enable) {
    return s_dimmingEnabled.exchange(enable);
}

s32 VISetTimeToDimming(s32 time) {
    return s_timeToDimming.exchange(time);
}

BOOL VIResetDimmingCount(void) {
    return TRUE;
}

} // extern "C"
