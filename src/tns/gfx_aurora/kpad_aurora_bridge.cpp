// The KPAD and WPAD functions that Aurora lacks or that have another KPADStatus
// there, on top of its KPADInit, KPADRead and WPAD functions. Those that need no
// controller are in src/tns/input_common; the rest comes from Aurora.

// First: the SDK headers would include it inside extern "C"
#include <types.h>

#include <revolution/KPAD.h>
#include <revolution/WPAD.h>

#include "../input_common/input_script.hpp"
#include "../ui/tns_ui.hpp"
#include "aurora_host.hpp"

#include <atomic>
#include <cstring>

namespace host = tns::aurora_host;

namespace {

// KPADReadEx results without a name in KPAD.h
constexpr s32 kReadNoData = -1;
constexpr s32 kReadNoController = -2;

std::atomic<bool> s_aimingMode[WPAD_MAX_CONTROLLERS] = {{true}, {true}, {true}, {true}};

bool isChannel(s32 chan) {
    return chan >= 0 && chan < WPAD_MAX_CONTROLLERS;
}

s32 getError(s32 chan) {
    return host::isPadConnected(chan) ? WPAD_ERR_OK : WPAD_ERR_NO_CONTROLLER;
}

// The PC's controllers do not have what the command is for
s32 finishCommand(s32 chan, WPADCallback callback) {
    const s32 error = getError(chan);
    if (callback != nullptr) {
        callback(chan, error);
    }
    return error;
}

} // namespace

extern "C" {

// The buffer is for raw samples, which the game does not look at.
void KPADInitEx(KPADUnifiedWpadStatus*, u32) {
    host::initPads();
}

KPADConnectCallback KPADSetConnectCallback(s32 chan, KPADConnectCallback callback) {
    return WPADSetConnectCallback(chan, callback);
}

// Aiming mode only limits what the sensor bar camera reports.
void KPADEnableAimingMode(s32 chan) {
    if (isChannel(chan)) {
        s_aimingMode[chan] = true;
    }
}

u8 KPADIsEnableAimingMode(s32 chan) {
    return isChannel(chan) && s_aimingMode[chan];
}

// Without new samples the game keeps the last ones, as on the Wii.
s32 KPADRead(s32 chan, KPADStatus* samples, u32 count) {
    return KPADReadEx(chan, samples, count, nullptr);
}

s32 KPADReadEx(s32 chan, KPADStatus* samples, u32 count, KPADResult* result) {
    s32 read = 0;
    s32 error = WPAD_ERR_OK;

    if (!host::isPadConnected(chan)) {
        error = kReadNoController;
    } else {
        if (samples != nullptr && count > 0) {
            read = host::readPad(chan, samples, sizeof(*samples), static_cast<s32>(count));
            if (read > 0 && chan == WPAD_CHAN0 && !tns::ui::isOpen()) {
                tns::input_script::apply(samples[0]);
            }
        }
        if (read == 0) {
            error = kReadNoData;
        }
    }

    if (result != nullptr) {
        // The enum only names 0, so a cast could not represent the errors
        static_assert(sizeof(*result) == sizeof(error));
        std::memcpy(result, &error, sizeof(error));
    }
    return read;
}

s32 WPADGetInfo(s32 chan, WPADInfo* info) {
    const s32 error = getError(chan);
    if (info != nullptr && error == WPAD_ERR_OK) {
        std::memset(info, 0, sizeof(*info));
        info->dpd = WPADIsDpdEnabled(chan);
        info->speaker = WPADIsSpeakerEnabled(chan);
        info->attach = TRUE;
        info->battery = 4; // full
        info->led = static_cast<u8>(1 << chan);
    }
    return error;
}

s32 WPADControlLed(s32 chan, u8, WPADCallback callback) {
    return finishCommand(chan, callback);
}

s32 WPADControlBLC(s32 chan, u8, WPADCallback callback) {
    return finishCommand(chan, callback);
}

} // extern "C"
