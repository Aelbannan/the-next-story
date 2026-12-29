// Headless WPAD / KPAD / PAD / SI: one idle Classic Controller on channel 0.

// First: the SDK headers would include it inside extern "C"
#include <types.h>

#include <revolution/KPAD.h>
#include <revolution/PAD.h>
#include <revolution/SI.h>
#include <revolution/WPAD.h>

#include <atomic>
#include <cstring>

namespace {

struct Channel {
    std::atomic<bool> connected{false};
    // The connect callbacks still have to be told about `connected`
    std::atomic<bool> notifyPending{false};
    std::atomic<u32> dataFormat{WPAD_FMT_CORE_BTN};
    std::atomic<bool> speakerEnabled{false};
    std::atomic<bool> dpdEnabled{false};
    std::atomic<bool> aimingMode{true};
    std::atomic<WPADConnectCallback> wpadConnectCallback{nullptr};
    std::atomic<KPADConnectCallback> kpadConnectCallback{nullptr};
    std::atomic<WPADExtensionCallback> extensionCallback{nullptr};
    std::atomic<WPADSamplingCallback> samplingCallback{nullptr};
};

std::atomic<bool> s_initialized{false};
Channel s_channels[WPAD_MAX_CONTROLLERS];

std::atomic<bool> s_motorEnabled{true};
std::atomic<u8> s_speakerVolume{89}; // default of the Wii
std::atomic<bool> s_usedByKpad{false};
std::atomic<WPADSyncDeviceCallback> s_syncCallback{nullptr};
std::atomic<WPADClearDeviceCallback> s_clearCallback{nullptr};
std::atomic<BOOL> s_recalibrationDisabled{FALSE};

// A controller of the Wii connects some time after the start. The constructor of
// atn::WiiPad relies on that: it reads once while its connect callback still
// ignores all calls, so the controller must not be there before the second read.
constexpr s32 kReadsUntilConnected = 2;
std::atomic<s32> s_readsLeft{kReadsUntilConnected};

// KPADReadEx results without a name in KPAD.h
constexpr s32 kReadNoData = -1;
constexpr s32 kReadNoController = -2;
constexpr s32 kReadNotInitialized = -5;

// SITransfer status without a name in SIBios.h
constexpr u32 kSiNoResponse = 1 << 3;

Channel* getChannel(s32 chan) {
    return chan >= 0 && chan < WPAD_MAX_CONTROLLERS ? &s_channels[chan] : nullptr;
}

s32 getError(s32 chan) {
    const Channel* c = getChannel(chan);
    return c != nullptr && c->connected ? WPAD_ERR_OK : WPAD_ERR_NO_CONTROLLER;
}

// As __wpadFmt2Size of the SDK
size_t getStatusSize(u32 format) {
    switch (format) {
    case WPAD_FMT_FS_BTN:
    case WPAD_FMT_FS_BTN_ACC:
    case WPAD_FMT_FS_BTN_ACC_DPD:
    case WPAD_FMT_20:
        return sizeof(WPADFSStatus);
    case WPAD_FMT_CLASSIC_BTN:
    case WPAD_FMT_CLASSIC_BTN_ACC:
    case WPAD_FMT_CLASSIC_BTN_ACC_DPD:
    case WPAD_FMT_GUITAR:
    case WPAD_FMT_DRUM:
    case WPAD_FMT_TAIKO:
    case WPAD_FMT_TURNTABLE:
        return sizeof(WPADCLStatus);
    case WPAD_FMT_BTN_ACC_DPD_EXTENDED:
        return sizeof(WPADStatusEx);
    case WPAD_FMT_TRAIN:
        return sizeof(WPADTRStatus);
    case WPAD_FMT_BALANCE_CHECKER:
        return sizeof(WPADBLStatus);
    case WPAD_FMT_VSM:
        return sizeof(WPADVSStatus);
    case WPAD_FMT_MOTION_PLUS:
        return sizeof(WPADMPStatus);
    case WPAD_FMT_BULK:
        return sizeof(WPADBKStatus);
    default:
        return sizeof(WPADStatus);
    }
}

s32 finishCommand(s32 chan, WPADCallback callback) {
    const s32 error = getError(chan);
    if (callback != nullptr) {
        callback(chan, error);
    }
    return error;
}

// Connects the controller when it is time, and makes the calls that are due
void updateConnection(s32 chan, Channel& c) {
    if (chan == WPAD_CHAN0 && s_readsLeft > 0 && --s_readsLeft == 0) {
        c.connected = true;
        c.notifyPending = true;
    }
    if (c.notifyPending.exchange(false)) {
        if (WPADConnectCallback callback = c.wpadConnectCallback) {
            callback(chan, getError(chan));
        }
        if (KPADConnectCallback callback = c.kpadConnectCallback) {
            callback(chan, getError(chan));
        }
    }
}

} // namespace

extern "C" {

// ---------------------------------------------------------------------------
// WPAD: library
// ---------------------------------------------------------------------------

void WPADInit(void) {
    s_initialized = true;
}

void WPADShutdown(void) {}
void WPADRegisterAllocator(WPADAllocFunc, WPADFreeFunc) {}

u32 WPADGetWorkMemorySize(void) {
    return 0;
}

WPADLibStatus WPADGetStatus(void) {
    return s_initialized ? WPAD_LIB_STATUS_3 : WPAD_LIB_STATUS_0;
}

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

void WPADSetAutoSleepTime(u8) {}
void WPADResetAutoSleepTimeCount(s32) {}

u8 WPADGetSensorBarPosition(void) {
    return WPAD_SENSOR_BAR_BOTTOM;
}

BOOL WPADSetSensorBarPower(BOOL) {
    return TRUE;
}

u8 WPADGetDpdSensitivity(void) {
    return 3; // default of the Wii
}

// ---------------------------------------------------------------------------
// WPAD: controllers
// ---------------------------------------------------------------------------

s32 WPADProbe(s32 chan, u32* devType) {
    const s32 error = getError(chan);
    if (devType != nullptr) {
        *devType = error == WPAD_ERR_OK ? WPAD_DEV_CLASSIC : WPAD_DEV_NOT_FOUND;
    }
    return error;
}

void WPADDisconnect(s32 chan) {
    Channel* c = getChannel(chan);
    if (c != nullptr && c->connected.exchange(false)) {
        c->notifyPending = true;
    }
}

WPADConnectCallback WPADSetConnectCallback(s32 chan, WPADConnectCallback callback) {
    Channel* c = getChannel(chan);
    return c != nullptr ? c->wpadConnectCallback.exchange(callback) : nullptr;
}

WPADExtensionCallback WPADSetExtensionCallback(s32 chan, WPADExtensionCallback callback) {
    Channel* c = getChannel(chan);
    return c != nullptr ? c->extensionCallback.exchange(callback) : nullptr;
}

// No samples arrive by themselves, so this is never called
WPADSamplingCallback WPADSetSamplingCallback(s32 chan, WPADSamplingCallback callback) {
    Channel* c = getChannel(chan);
    return c != nullptr ? c->samplingCallback.exchange(callback) : nullptr;
}

void WPADSetAutoSamplingBuf(s32, void*, u32) {}

u32 WPADGetDataFormat(s32 chan) {
    const Channel* c = getChannel(chan);
    return c != nullptr ? c->dataFormat.load() : static_cast<u32>(WPAD_FMT_CORE_BTN);
}

s32 WPADSetDataFormat(s32 chan, u32 format) {
    const s32 error = getError(chan);
    if (error == WPAD_ERR_OK) {
        s_channels[chan].dataFormat = format;
    }
    return error;
}

s32 WPADGetInfo(s32 chan, WPADInfo* info) {
    const s32 error = getError(chan);
    if (info != nullptr && error == WPAD_ERR_OK) {
        std::memset(info, 0, sizeof(*info));
        info->dpd = s_channels[chan].dpdEnabled;
        info->speaker = s_channels[chan].speakerEnabled;
        info->attach = TRUE;
        info->battery = 4; // full
        info->led = static_cast<u8>(1 << chan);
    }
    return error;
}

s32 WPADGetInfoAsync(s32 chan, WPADInfo* info, WPADCallback callback) {
    const s32 error = WPADGetInfo(chan, info);
    if (callback != nullptr) {
        callback(chan, error);
    }
    return error;
}

// The buffer is as large as the data format of the channel says. Without a
// controller only the part that all formats share is written, as on the Wii.
void WPADRead(s32 chan, WPADStatus* status) {
    if (status == nullptr) {
        return;
    }

    const s32 error = getError(chan);
    const bool connected = error == WPAD_ERR_OK;
    std::memset(status, 0,
                connected ? getStatusSize(s_channels[chan].dataFormat) : sizeof(*status));
    status->dev = connected ? WPAD_DEV_CLASSIC : WPAD_DEV_NOT_FOUND;
    status->err = static_cast<s8>(error);
}

void WPADGetAddress(s32, BD_ADDR_PTR address) {
    std::memset(address, 0, sizeof(BD_ADDR));
}

void WPADGetAccGravityUnit(s32, u32, WPADAccGravityUnit* unit) {
    *unit = {100, 100, 100}; // about what a calibrated remote has
}

u8 WPADGetRadioSensitivity(s32 chan) {
    return getError(chan) == WPAD_ERR_OK ? 100 : 0;
}

void WPADRecalibrate(s32) {}

s32 WPADControlLed(s32 chan, u8, WPADCallback callback) {
    return finishCommand(chan, callback);
}

s32 WPADControlBLC(s32 chan, u8, WPADCallback callback) {
    return finishCommand(chan, callback);
}

// The data of a Mii on the remote. There is no memory to read it from.
s32 WPADReadFaceData(s32 chan, void*, u32, u32, WPADCallback callback) {
    if (callback != nullptr) {
        callback(chan, WPAD_ERR_NO_CONTROLLER);
    }
    return WPAD_ERR_NO_CONTROLLER;
}

void WPADControlMotor(s32, u32) {}

void WPADEnableMotor(BOOL enable) {
    s_motorEnabled = enable != FALSE;
}

BOOL WPADIsMotorEnabled(void) {
    return s_motorEnabled;
}

s32 WPADControlDpd(s32 chan, u32 command, WPADCallback callback) {
    if (getError(chan) == WPAD_ERR_OK) {
        s_channels[chan].dpdEnabled = command != WPAD_DPD_DISABLE;
    }
    return finishCommand(chan, callback);
}

BOOL WPADIsDpdEnabled(s32 chan) {
    const Channel* c = getChannel(chan);
    return c != nullptr && c->dpdEnabled;
}

s32 WPADControlSpeaker(s32 chan, u32 command, WPADCallback callback) {
    if (getError(chan) == WPAD_ERR_OK &&
        (command == WPAD_SPEAKER_ON || command == WPAD_SPEAKER_OFF)) {
        s_channels[chan].speakerEnabled = command == WPAD_SPEAKER_ON;
    }
    return finishCommand(chan, callback);
}

BOOL WPADIsSpeakerEnabled(s32 chan) {
    const Channel* c = getChannel(chan);
    return c != nullptr && c->speakerEnabled;
}

u8 WPADGetSpeakerVolume(void) {
    return s_speakerVolume;
}

void WPADSetSpeakerVolume(u8 volume) {
    s_speakerVolume = volume;
}

BOOL WPADCanSendStreamData(s32) {
    return FALSE;
}

s32 WPADSendStreamData(s32 chan, void*, u16) {
    return getError(chan);
}

// ---------------------------------------------------------------------------
// KPAD
// ---------------------------------------------------------------------------

void KPADInitEx(KPADUnifiedWpadStatus*, u32) {
    WPADInit();
}

void KPADInit(void) {
    KPADInitEx(nullptr, 0);
}

void KPADReset(void) {}

KPADConnectCallback KPADSetConnectCallback(s32 chan, KPADConnectCallback callback) {
    Channel* c = getChannel(chan);
    if (c == nullptr) {
        return nullptr;
    }

    // As on the Wii the call comes later, not from inside this function
    const KPADConnectCallback old = c->kpadConnectCallback.exchange(callback);
    if (callback != nullptr && c->connected) {
        c->notifyPending = true;
    }
    return old;
}

s32 KPADReadEx(s32 chan, KPADStatus* status, u32 count, KPADResult* result) {
    Channel* c = getChannel(chan);
    if (c != nullptr && s_initialized) {
        updateConnection(chan, *c);
    }

    s32 error = WPAD_ERR_OK;
    if (!s_initialized) {
        error = kReadNotInitialized;
    } else if (getError(chan) != WPAD_ERR_OK) {
        error = kReadNoController;
    } else if (status == nullptr || count == 0) {
        error = kReadNoData;
    } else {
        // All sticks centered, all buttons up
        std::memset(status, 0, sizeof(*status));
        status->dev_type = WPAD_DEV_CLASSIC;
        status->wpad_err = WPAD_ERR_OK;
        status->data_format = WPAD_FMT_CLASSIC_BTN_ACC_DPD;
    }

    if (result != nullptr) {
        // The enum only names 0, so a cast could not represent the errors
        static_assert(sizeof(*result) == sizeof(error));
        std::memcpy(result, &error, sizeof(error));
    }
    return error == WPAD_ERR_OK ? 1 : 0;
}

s32 KPADRead(s32 chan, KPADStatus* status, u32 count) {
    return KPADReadEx(chan, status, count, nullptr);
}

void KPADEnableDPD(s32 chan) {
    if (Channel* c = getChannel(chan)) {
        c->dpdEnabled = true;
    }
}

void KPADDisableDPD(s32 chan) {
    if (Channel* c = getChannel(chan)) {
        c->dpdEnabled = false;
    }
}

void KPADEnableAimingMode(s32 chan) {
    if (Channel* c = getChannel(chan)) {
        c->aimingMode = true;
    }
}

u8 KPADIsEnableAimingMode(s32 chan) {
    const Channel* c = getChannel(chan);
    return c != nullptr && c->aimingMode;
}

void KPADSetBtnRepeat(s32, f32, f32) {}
void KPADSetPosParam(s32, f32, f32) {}
void KPADSetHoriParam(s32, f32, f32) {}
void KPADSetDistParam(s32, f32, f32) {}
void KPADSetAccParam(s32, f32, f32) {}

f32 KPADGetSensorHeight(s32) {
    return 0.0f;
}

void KPADGetMplsZeroDriftMode(s32, KPADMplsZeroDriftMode* mode) {
    *mode = KPAD_MPLS_ZERO_DRIFT_STANDARD;
}

// ---------------------------------------------------------------------------
// PAD, SI: no GameCube controller
// ---------------------------------------------------------------------------

void PADControlMotor(s32, u32) {}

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
