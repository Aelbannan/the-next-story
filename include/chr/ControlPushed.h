#pragma once
#ifndef CHR_CONTROL_PUSHED_H
#define CHR_CONTROL_PUSHED_H

#include "chr/ControlBase.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x80781E60.
class ControlPushedDown : public ControlBase {
public:
    // Values of mStep. Names descriptive.
    enum { STEP_FALLS = 0, STEP_TURNS = 1, STEP_ANGRY = 2, STEP_GOES_BACK = 3 };
    // 0x801C48B4
    ControlPushedDown(CharaTask* owner, const atn::Vector3& direction, int endFallEarly, int heavy, int playVoice);
    virtual int Execute();  // slot 1, 0x801C4F54
    int CanPushAgain() const;  // 0x801C59D4: is it late in its motion, with heavy 0


private:
    atn::Vector3 mRotation;       // +0x08, rotation of the owner
    atn::Vector3 mStartPosition;  // +0x14, position at the start, the owner walks back to it
    atn::Vector3 mStartRotation;  // +0x20, rotation at the start
    int mReturnToStart;           // +0x2C, constructor argument heavy: goes back to the start in the end
    int mEndFallEarly;            // +0x30, constructor argument endFallEarly: the fall ends after 30 frames
    int mPlayVoice;               // +0x34, constructor argument playVoice: says something
    int mStep;                    // +0x38, STEP_
};

// Vtable 0x80781DE8.
class ControlOttotto : public ControlBase {
public:
    ControlOttotto(CharaTask* owner, const atn::Vector3& direction, int time, int motionNo);  // 0x801C5A04
    virtual int Execute();  // slot 1, 0x801C5C50

private:
    atn::Vector3 mDirection;  // +0x08
    int mTimer;               // +0x14, frames left
};

// Vtable 0x80781D70. Steps out of the way of another character and back.
class ControlPushedAvoid : public ControlBase {
public:
    // Values of mStep. Names descriptive.
    enum { STEP_STEPS_ASIDE = 0, STEP_WAITS = 1, STEP_GOES_BACK = 2 };
    ControlPushedAvoid(CharaTask* owner, const atn::Vector3& direction, CharaTask* chara);  // 0x801C61EC
    virtual int Execute();  // slot 1, 0x801C6464
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801C6CDC
    virtual void Cancel();  // slot 5, 0x801C6CC8

private:
    atn::Vector3 mDirection;      // +0x08
    atn::Vector3 mStartPosition;  // +0x14, position at the start
    atn::Vector3 mStartRotation;  // +0x20, rotation at the start, never read
    int mStep;                    // +0x2C, STEP_
    float mTime;                  // +0x30
    CharaTask* mPassingChara;     // +0x34, the character that comes past
    int mWasFollowing;            // +0x38, was the owner following somebody (mCtrlModeSub 0x68)
};

}  // namespace chr

#endif  // CHR_CONTROL_PUSHED_H
