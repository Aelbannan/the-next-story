#pragma once
#ifndef ATN_PAD_H
#define ATN_PAD_H

namespace atn {

// Menu input of the four controllers, sizeof 1. The state itself is in atn::WiiPad.
// The type and method names are in LastWorld_tools.rso. The enumerators are not: they are named after the buttons
// of the SDK that the tables in Pad.cpp give them.
class Pad {
public:
    enum Port { PORT_0, PORT_1, PORT_2, PORT_3 };

    // Not in the game: the port that PORT_0 stands for. It is another one only while the second player of the co-op has
    // their turn (CoopPlayers).
    static int sPlayerPort;

    // On the classic controller the keys of the controller itself have other buttons: A and B the same, PLUS is x,
    // MINUS is y, ONE is minus, TWO is plus, C is L and Z is ZL.
    enum Key {
        KEY_UP = 0,  // the cross
        KEY_DOWN = 1,
        KEY_LEFT = 2,
        KEY_RIGHT = 3,
        KEY_A = 4,  // decide
        KEY_B = 5,  // cancel
        KEY_C = 6,
        KEY_PLUS = 7,
        KEY_MINUS = 8,
        KEY_Z = 9,
        KEY_CL_L = 10,  // only on the classic controller
        KEY_CL_R = 11,
        KEY_ONE = 12,  // the buttons 1 and 2
        KEY_TWO = 13,
        KEY_PLUS_2 = 14,  // the same buttons as KEY_PLUS, KEY_MINUS and KEY_HOME
        KEY_MINUS_2 = 15,
        KEY_HOME_2 = 16,
        KEY_HOME = 17,
        KEY_STICK_LEFT = 23,  // the left stick, or the one of the Nunchuk, moved far
        KEY_STICK_RIGHT = 24,
        KEY_STICK_DOWN = 25,
        KEY_STICK_UP = 26,
        KEY_CL_ZL = 31,  // only on the classic controller
        KEY_CL_ZR = 32,
        KEY_NONE = 33  // no key (0x80122C70); the table has the left button for it
    };

    // Names descriptive, see the tables in Pad.cpp. The stick of the Nunchuk is the left one, or both, see Analog.
    enum AnalogStick {
        ANALOG_STICK_LEFT_X,
        ANALOG_STICK_LEFT_Y,
        ANALOG_STICK_RIGHT_X,
        ANALOG_STICK_RIGHT_Y,
        ANALOG_STICK_ACC_X,  // acceleration of the controller
        ANALOG_STICK_ACC_Y,
        ANALOG_STICK_ACC_Z,
        ANALOG_STICK_NUNCHUK_ACC_X,  // acceleration of the Nunchuk
        ANALOG_STICK_NUNCHUK_ACC_Y,
        ANALOG_STICK_NUNCHUK_ACC_Z
    };

    static void CreateInstance();  // 0x800A5508, name descriptive: creates the instances of WiiPad and of this class
    void Update();              // 0x800A5554, name descriptive: once per frame, calls WiiPad::Update

    int Press(Port port, Key key) const;   // 0x800A555C, down since this frame
    int Release(Port port, Key key) const;  // 0x800A5584, name descriptive: up since this frame
    int Repeat(Port port, Key key) const;  // 0x800A55AC, down since this frame or repeating
    int On(Port port, Key key) const;      // 0x800A55D4, held
    int Off(Port port, Key key) const;  // 0x800A55FC, name descriptive, not held
    float GetPressure(Port port, Key key) const;  // 0x800A5648, name descriptive, how far the key is pressed
    // 0x800A56A8. splitByZ: the stick of the Nunchuk is the right stick, and not the left one, while Z is held; without
    // it the Nunchuk has no right stick.
    float Analog(Port port, AnalogStick stick, int splitByZ) const;
    // 0x800A5870, name descriptive: did the stick move by more than the limit since the last frame
    int IsAnalogMoved(Port port, AnalogStick stick, float limit) const;
    // 0x800A58D0, name descriptive: bit 0 of WiiPad +0x3C00;
    // the callers pick the classic controller buttons if it is set.
    unsigned int IsClassicController(Port port) const;
    int IsOldVersionClassicController(Port port) const;  // 0x800A58F8, name in LastWorld_tools.rso, likely this one

    int IsAnyKeyPressed(Port port, int includeHome) const;  // 0x800A5920, name descriptive: down since this frame
    int IsAnyStickOn(Port port) const;     // 0x800A59F0, name descriptive: is a stick held to the right or up
    int IsAnyStickMoved(Port port) const;     // 0x800A5AA4, name descriptive
    void SetAutoSleepTime(int minutes);       // 0x800A5B30, name descriptive: time until the controllers turn off
    // 0x800A5B38, name descriptive: level of the batteries, 0x8046ECDC tests it for 1 or less
    int GetBatteryLevel() const;

    static Pad* GetInstance() { return instance_; }  // 0x801156BC
    // A key of the first controller, 0 without a pad. Inlined, the names are descriptive.
    static int IsPress(Key key) { return instance_ != 0 ? instance_->Press(PORT_0, key) : 0; }
    static int IsRelease(Key key) { return instance_ != 0 ? instance_->Release(PORT_0, key) : 0; }
    static int IsRepeat(Key key) { return instance_ != 0 ? instance_->Repeat(PORT_0, key) : 0; }
    static int IsOn(Key key) { return instance_ != 0 ? instance_->On(PORT_0, key) : 0; }

    static Pad* instance_;  // 0x8087EF70
};

}  // namespace atn

#endif  // ATN_PAD_H
