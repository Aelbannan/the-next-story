#include "atn/Pad.h"

#include "MemoryTag.h"
#include "atn/WiiPad.h"

namespace atn {

// Channels of the ports.
// 0x80732898, name descriptive: channel of WiiPad by Port
static const WiiPad::Channel sChannels[] = {
    WiiPad::CHANNEL_0,
    WiiPad::CHANNEL_1,
    WiiPad::CHANNEL_2,
    WiiPad::CHANNEL_3,
};

int Pad::sPlayerPort = Pad::PORT_0;

// Not in the game, which asks PORT_0 for everything that the player does.
static WiiPad::Channel GetChannel(Pad::Port port) {
    return sChannels[port == Pad::PORT_0 ? Pad::sPlayerPort : port];
}

// WiiPad numbers of the keys; nothing sets 24.
// 0x807328A8, name descriptive: key of WiiPad by Key
static const int sKeys[] = {
    WiiPad::KEY_UP,          WiiPad::KEY_DOWN,       WiiPad::KEY_LEFT,     WiiPad::KEY_RIGHT,  WiiPad::KEY_A,
    WiiPad::KEY_B,           WiiPad::KEY_FS_C,       WiiPad::KEY_PLUS,     WiiPad::KEY_MINUS,  WiiPad::KEY_FS_Z,
    WiiPad::KEY_CL_L,        WiiPad::KEY_CL_R,       WiiPad::KEY_ONE,      WiiPad::KEY_TWO,    WiiPad::KEY_PLUS,
    WiiPad::KEY_MINUS,       WiiPad::KEY_HOME,       WiiPad::KEY_HOME,     24,                 24,
    24,                      24,                     24,                   WiiPad::KEY_STICK_LEFT,
    WiiPad::KEY_STICK_RIGHT, WiiPad::KEY_STICK_DOWN, WiiPad::KEY_STICK_UP, 24,                 24,
    24,                      24,                     WiiPad::KEY_CL_ZL,    WiiPad::KEY_CL_ZR,  WiiPad::KEY_LEFT,
};

// WiiPad axes of the sticks: with the nunchuk, then with the classic controller.
static const int sNunchukSticks[] = {0, 1, 0, 1, 4, 5, 6, 7, 8, 9};  // 0x80732930, name descriptive
static const int sClassicSticks[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};  // 0x80732958, name descriptive

Pad* Pad::instance_;

void Pad::CreateInstance() {
    WiiPad::CreateInstance();
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) Pad;
    }
}

void Pad::Update() {
    WiiPad::instance_->Update();
}

int Pad::Press(Port port, Key key) const {
    return WiiPad::instance_->IsPress(GetChannel(port), sKeys[key]);
}

int Pad::Release(Port port, Key key) const {
    return WiiPad::instance_->IsRelease(GetChannel(port), sKeys[key]);
}

int Pad::Repeat(Port port, Key key) const {
    return WiiPad::instance_->Repeat(GetChannel(port), sKeys[key]);
}

int Pad::On(Port port, Key key) const {
    return WiiPad::instance_->On(GetChannel(port), sKeys[key]);
}

int Pad::Off(Port port, Key key) const {
    return !WiiPad::instance_->On(GetChannel(port), sKeys[key]);
}

float Pad::GetPressure(Port port, Key key) const {
    float value = 0.0f;
    value += WiiPad::instance_->GetPressure(GetChannel(port), sKeys[key]);
    return value;
}

float Pad::Analog(Port port, AnalogStick stick, int splitByZ) const {
    float value = 0.0f;
    switch (stick) {
        case ANALOG_STICK_LEFT_X:
        case ANALOG_STICK_LEFT_Y:
            if (IsClassicController(port) == 1) {
                value += WiiPad::instance_->Analog(GetChannel(port), sClassicSticks[stick]);
            } else if (!splitByZ || !WiiPad::instance_->On(GetChannel(port), WiiPad::KEY_FS_Z)) {
                value += WiiPad::instance_->Analog(GetChannel(port), sNunchukSticks[stick]);
            }
            break;
        case ANALOG_STICK_RIGHT_X:
        case ANALOG_STICK_RIGHT_Y:
            if (IsClassicController(port) == 1) {
                value += WiiPad::instance_->Analog(GetChannel(port), sClassicSticks[stick]);
            } else if (splitByZ && WiiPad::instance_->On(GetChannel(port), WiiPad::KEY_FS_Z)) {
                value += WiiPad::instance_->Analog(GetChannel(port), sNunchukSticks[stick]);
            }
            break;
        case ANALOG_STICK_ACC_X:
        case ANALOG_STICK_ACC_Y:
        case ANALOG_STICK_ACC_Z:
            value += WiiPad::instance_->Analog(GetChannel(port), sNunchukSticks[stick]);
            break;
        default:
            value += WiiPad::instance_->Analog(GetChannel(port), sNunchukSticks[stick]);
            break;
    }
    return value;
}

int Pad::IsAnalogMoved(Port port, AnalogStick stick, float limit) const {
    int result = 0;
    if (WiiPad::instance_->IsAnalogMoved(GetChannel(port), sNunchukSticks[stick], limit)) {
        result = 1;
    }
    return result;
}

unsigned int Pad::IsClassicController(Port port) const {
    return WiiPad::instance_->IsClassic(GetChannel(port));
}

int Pad::IsOldVersionClassicController(Port port) const {
    return WiiPad::instance_->IsOldVersionClassic(GetChannel(port));
}

int Pad::IsAnyKeyPressed(Port port, int includeHome) const {
    for (int key = 0; key < 23; key++) {
        if (!includeHome && (key == KEY_HOME || key == KEY_HOME_2)) {
            continue;
        }
        if (Press(port, (Key)key)) {
            return 1;
        }
    }
    if (WiiPad::instance_->IsPress(GetChannel(port), WiiPad::KEY_CL_ZL)) {
        return 1;
    }
    return WiiPad::instance_->IsPress(GetChannel(port), WiiPad::KEY_CL_ZR) != 0;
}

int Pad::IsAnyStickOn(Port port) const {
    for (int stick = 0; stick < 4; stick++) {
        float value = 0.0f;
        value += WiiPad::instance_->Analog(GetChannel(port), sNunchukSticks[stick]);
        // BUG: left and down give negative values, which are not noticed.
        if (value > 0.1f) {
            return 1;
        }
    }
    return 0;
}

int Pad::IsAnyStickMoved(Port port) const {
    for (int stick = 0; stick < 4; stick++) {
        if (WiiPad::instance_->IsAnalogMoved(GetChannel(port), sNunchukSticks[stick], 1.0f)) {
            return 1;
        }
    }
    return 0;
}

void Pad::SetAutoSleepTime(int minutes) {
    WiiPad::instance_->SetAutoSleepTime(minutes);
}

int Pad::GetBatteryLevel() const {
    return WiiPad::instance_->GetBatteryLevel();
}

}  // namespace atn
