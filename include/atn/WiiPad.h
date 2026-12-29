#pragma once
#ifndef ATN_WIIPAD_H
#define ATN_WIIPAD_H

#include <revolution/KPAD.h>

#include "atn/Vector2.h"

namespace atn {

// Controller state, sizeof 0x40F8. Only the names of the class and of the instance are known, the other names are
// descriptive.
class WiiPad {
public:
    enum Channel { CHANNEL_0, CHANNEL_1, CHANNEL_2, CHANNEL_3, CHANNEL_MAX };
    enum { SAMPLE_MAX = 16, KEY_MAX = 25, ANALOG_MAX = 11, PRESSURE_MAX = 20 };

    // Bits of the channels. The second is only cleared, never set.
    enum { FLAG_CLASSIC = 1 << 0, FLAG_OLD_VERSION_CLASSIC = 1 << 1 };

    // Numbers of the bits of mHold and the others. Those up to 15 are the ones of WPAD_BUTTON_ in the SDK. The update
    // adds the triggers of the classic controller and the sticks, so that they can be used like buttons.
    enum {
        KEY_LEFT = 0,  // on the classic controller this one to KEY_MINUS are the cross, X, plus, minus, B, A and Y
        KEY_RIGHT = 1,
        KEY_DOWN = 2,
        KEY_UP = 3,
        KEY_PLUS = 4,
        KEY_TWO = 8,
        KEY_ONE = 9,
        KEY_B = 10,
        KEY_A = 11,
        KEY_MINUS = 12,
        KEY_FS_Z = 13,
        KEY_FS_C = 14,
        KEY_HOME = 15,
        KEY_CL_L = 16,  // also sets KEY_FS_C
        KEY_CL_R = 17,
        KEY_CL_ZL = 18,
        KEY_CL_ZR = 19,
        KEY_STICK_LEFT = 20,  // the left stick or the one of the Nunchuk
        KEY_STICK_RIGHT = 21,
        KEY_STICK_DOWN = 22,
        KEY_STICK_UP = 23
    };

    int IsConnected(int channel) const { return mConnected[channel]; }  // inlined in 0x80363DBC, name descriptive
    // Both inlined in atn::Pad, names descriptive. The table of Pad has the channels as enumerators: with an int the
    // registers of Pad::IsClassicController and IsOldVersionClassicController differ.
    bool IsClassic(Channel channel) const { return (mFlags[channel] & FLAG_CLASSIC) == FLAG_CLASSIC; }
    // name descriptive
    bool IsOldVersionClassic(Channel channel) const {
        return (mFlags[channel] & FLAG_OLD_VERSION_CLASSIC) == FLAG_OLD_VERSION_CLASSIC;
    }
    static WiiPad* GetInstance() { return instance_; }
    static WiiPad* instance_;  // 0x8087F018

    static void CreateInstance();  // 0x800DDA70, name descriptive: creates the instance

    WiiPad();
    // 0x800DDD18, name descriptive: reads the controllers
    void Update();
    // 0x800DEB04, name descriptive: makes buttons of an axis
    void UpdateAxisKeys(int channel, int axis, int negativeKey, int positiveKey);
    int IsPress(Channel channel, int key) const;        // 0x800DEEDC, name descriptive: is it down since this frame
    int IsRelease(Channel channel, int key) const;      // 0x800DEF04, name descriptive: is it up since this frame
    int Repeat(Channel channel, int key) const;         // 0x800DEF2C, name descriptive: the first one, or repeating
    int On(Channel channel, int key) const;             // 0x800DEF54, name descriptive: is it down
    float GetPressure(Channel channel, int key) const;  // 0x800DEF7C, name descriptive: how far it is down, 0 to 1
    float Analog(Channel channel, int axis) const;  // 0x800DEF94, name descriptive
    // 0x800DEFAC, name descriptive: did the axis move by more than the limit
    int IsAnalogMoved(Channel channel, int axis, float limit) const;
    void SetPointerEnabled(int enable);     // 0x800DF0F0, name descriptive: turns the pointer on or off
    Vector2 GetPointer(int channel) const;  // 0x800DF154, name descriptive: position of the pointer
    // 0x800DF16C, name descriptive: sets the time until the controllers turn off
    void SetAutoSleepTime(int minutes);
    // 0x800DF1D0, name descriptive: charge of the battery of the first one, 0 to 4
    int GetBatteryLevel() const;

    KPADStatus mStatus[CHANNEL_MAX][SAMPLE_MAX];   // +0x0000: the first one is the newest
    unsigned int mFlags[CHANNEL_MAX];              // +0x3C00
    int mRepeatDelay;                              // +0x3C10
    int mRepeatInterval;                           // +0x3C14
    unsigned int mHold[CHANNEL_MAX];               // +0x3C18: buttons down, per controller
    unsigned int mTrigger[CHANNEL_MAX];            // +0x3C28: buttons down since this frame
    unsigned int mRelease[CHANNEL_MAX];            // +0x3C38: buttons up since this frame
    unsigned int mRepeat[CHANNEL_MAX];             // +0x3C48
    int mHoldTime[CHANNEL_MAX][KEY_MAX];           // +0x3C58: -1 if the button is up
    float mAnalog[CHANNEL_MAX][ANALOG_MAX];        // +0x3DE8: two sticks, then the acceleration of both parts
    float mPrevAnalog[CHANNEL_MAX][ANALOG_MAX];    // +0x3E98
    float mPressure[CHANNEL_MAX][PRESSURE_MAX];    // +0x3F48
    Vector2 mPointer[CHANNEL_MAX];                 // +0x4088
    int mPointerEnabled;                           // +0x40A8
    int mMotorTime[CHANNEL_MAX];                   // +0x40AC: frames until the motor stops; nothing sets it
    int mUnk40BC;                                  // +0x40BC, only set by the constructor
    int mConnected[CHANNEL_MAX];                   // +0x40C0
    int mChannelEnabled[CHANNEL_MAX];              // +0x40D0: a controller is disconnected if it is 0
    int mRequireFreestyle[CHANNEL_MAX];            // +0x40E0: without the Nunchuk only the home button counts
    int mAutoSleepTime;                            // +0x40F0: minutes

private:
    // Inlined in the constructor, the second one also in WiiPad::Update.
    void EnableAimingMode();
    void Read();
    void Press(int channel, int key) {
        unsigned int bit = 1 << key;
        if ((mHold[channel] & bit) != bit) {
            mTrigger[channel] |= bit;
            mRepeat[channel] |= bit;
            mHoldTime[channel][key] = 0;
        }
        if (mHoldTime[channel][key] > mRepeatDelay && mHoldTime[channel][key] % mRepeatInterval == 0) {
            mRepeat[channel] |= bit;
        }
        mHoldTime[channel][key]++;
        mHold[channel] |= bit;
    }
    void Release(int channel, int key) {
        unsigned int bit = 1 << key;
        if ((mHold[channel] & bit) == bit) {
            mRelease[channel] |= bit;
        }
        mHoldTime[channel][key] = -1;
        mHold[channel] &= ~bit;
    }
};

}  // namespace atn

#endif  // ATN_WIIPAD_H
