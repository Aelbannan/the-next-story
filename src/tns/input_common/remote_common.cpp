// WPAD, KPAD, PAD and SI functions that do not depend on the input backend: the
// parts of the Wii Remote and of the GameCube ports that a PC does not have.

// First: the SDK headers would include it inside extern "C"
#include <types.h>

#include <revolution/KPAD.h>
#include <revolution/PAD.h>
#include <revolution/SI.h>
#include <revolution/WPAD.h>

#include <atomic>
#include <cstring>

namespace {

std::atomic<bool> s_usedByKpad{false};
std::atomic<WPADSyncDeviceCallback> s_syncCallback{nullptr};
std::atomic<WPADClearDeviceCallback> s_clearCallback{nullptr};
std::atomic<BOOL> s_recalibrationDisabled{FALSE};

// SITransfer status without a name in SIBios.h
constexpr u32 kSiNoResponse = 1 << 3;

} // namespace

extern "C" {

void WPADShutdown(void) {}

// Nothing can be paired
BOOL WPADStartSimpleSync(void) {
    return FALSE;
}
BOOL WPADStartFastSimpleSync(void) {
    return FALSE;
}
BOOL WPADStopSimpleSync(void) {
    return FALSE;
}
BOOL WPADStartClearDevice(void) {
    return FALSE;
}

WPADSyncDeviceCallback WPADSetSimpleSyncCallback(WPADSyncDeviceCallback callback) {
    return s_syncCallback.exchange(callback);
}

WPADClearDeviceCallback WPADSetClearDeviceCallback(WPADClearDeviceCallback callback) {
    return s_clearCallback.exchange(callback);
}

BOOL WPADSaveConfig(WPADSaveCallback) {
    return FALSE;
}

BOOL WPADIsUsedCallbackByKPAD(void) {
    return s_usedByKpad;
}

void WPADSetCallbackByKPAD(BOOL used) {
    s_usedByKpad = used != FALSE;
}

void WPADResetAutoSleepTimeCount(s32) {}

BOOL WPADSetSensorBarPower(BOOL) {
    return TRUE;
}

void WPADGetAddress(s32, BD_ADDR_PTR address) {
    std::memset(address, 0, sizeof(BD_ADDR));
}

void WPADRecalibrate(s32) {}

// The data of a Mii on the remote. There is no memory to read it from.
s32 WPADReadFaceData(s32 chan, void*, u32, u32, WPADCallback callback) {
    if (callback != nullptr) {
        callback(chan, WPAD_ERR_NO_CONTROLLER);
    }
    return WPAD_ERR_NO_CONTROLLER;
}

f32 KPADGetSensorHeight(s32) {
    return 0.0f;
}

void KPADGetMplsZeroDriftMode(s32, KPADMplsZeroDriftMode* mode) {
    *mode = KPAD_MPLS_ZERO_DRIFT_STANDARD;
}

BOOL __PADDisableRecalibration(BOOL disable) {
    return s_recalibrationDisabled.exchange(disable != FALSE);
}

void SIInit(void) {}

u32 SISetXY(u32 lines, u32 times) {
    return lines << 16 | times << 8;
}

void SISetCommand(s32, u32) {}

u32 SIGetType(s32) {
    return kSiNoResponse;
}

// The transfer starts, but no device answers
BOOL SITransfer(s32 chan, void*, u32, void*, u32, SICallback callback, s64) {
    if (callback != nullptr) {
        callback(chan, kSiNoResponse);
    }
    return TRUE;
}

} // extern "C"
