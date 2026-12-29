#pragma once
#ifndef CHR_CONTROL_DAMAGE_H
#define CHR_CONTROL_DAMAGE_H

#include "chr/ControlBase.h"
#include "chr/DoubleFunction.h"

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x80780080.
class ControlDamage : public ControlBase {
public:
    ControlDamage(CharaTask* owner, const atn::Vector3& direction, int motionNo);  // 0x801AC434
    virtual int Execute();  // slot 1, 0x801ACA74

private:
    atn::Vector3 mRotation;  // +0x08
    float mTimer;            // +0x14
};

// Vtable 0x80780008.
class ControlGuard : public ControlBase {
public:
    ControlGuard(CharaTask* owner, const atn::Vector3& direction, CharaTask* attacker, float speed);  // 0x801ACB38
    virtual int Execute();  // slot 1, 0x801ACE88

private:
    atn::Vector3 mRotation;  // +0x08
    CharaTask* mAttacker;    // +0x14, only set by the constructor
    float mTimer;            // +0x18
};

// Vtable 0x8077FF90.
class ControlAvoid : public ControlBase {
public:
    ControlAvoid(CharaTask* owner, const atn::Vector3& direction);  // 0x801ACF4C
    virtual int Execute();  // slot 1, 0x801AD2B4

private:
    atn::Vector3 mRotation;  // +0x08
};

// Vtable 0x8077FF18. sizeof 0x40 (operator new in ControlCdnStone::GetNextFunc).
class ControlKnockdown : public ControlBase {
public:
    // Values of mStep. Names descriptive.
    enum { STEP_THROWN = 0, STEP_HIT_WALL = 1, STEP_FALLING = 2, STEP_LANDED = 3 };
    ControlKnockdown(CharaTask* owner, const atn::Vector3& direction, int motionNo, int hitGimmick);  // 0x801AD34C
    virtual int Execute();  // slot 1, 0x801ADC14
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801AE4E8
    virtual void Cancel();  // slot 5, 0x801AE6D4
    
    int IsEnd() const;  // 0x801AE41C, not virtual, called by CharaTask::IsControlEnd
    // inlined at 0x80353908
    void SetNextFunction(const boost::function<void()>& function) { mNextFunction = function; }

private:
    atn::Vector3 mRotation;                 // +0x08
    int mStepFrame;                         // +0x14, frames in this step
    int mStep;                              // +0x18, STEP_
    float mPushEndFrame;                    // +0x1C, the owner's mPushVelocity is cleared after this motion frame
    int mHitGimmick;                        // +0x20, triggers the gimmick that is hit
    boost::function<void()> mNextFunction;  // +0x24, what the owner does next if set
    int mCheckWall;                         // +0x38, looks for a wall behind the owner
    int mCheckWater;                        // +0x3C, the effect on landing in water is still to come
};

// Vtable 0x8077FEA0.
class ControlGetUp : public ControlBase {
public:
    ControlGetUp(CharaTask* owner);  // 0x801AE77C
    virtual int Execute();  // slot 1, 0x801AE8C8
};

// Vtable 0x8077FE28.
class ControlRevival : public ControlBase {
public:
    ControlRevival(CharaTask* owner, int time);  // 0x801AE978
    virtual int Execute();  // slot 1, 0x801AE9A4
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801AEA04
    virtual void Cancel();   // slot 5, 0x801AEF40
    virtual void UpdateMotionCallback();  // slot 14, 0x801AEF54

private:
    int mTimer;  // +0x08
};

// Vtable 0x8077FDB0.
class ControlRevivalSkelton : public ControlBase {
public:
    ControlRevivalSkelton(CharaTask* owner, int time);  // 0x801AEF7C
    virtual int Execute();  // slot 1, 0x801AF020
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801AF084
    virtual void Cancel();  // slot 5, 0x801AF250

private:
    int mTime;   // +0x08, only set by the constructor
};

// Vtable 0x8077FD38.
class ControlFallDead : public ControlBase {
public:
    // Values of mStep. Names descriptive.
    enum { STEP_START = 0, STEP_FALLING = 1, STEP_END = 2 };
    ControlFallDead(CharaTask* owner, const atn::Vector3& newRotation);  // 0x801AF264
    virtual int Execute();  // slot 1, 0x801AF484
    
    int IsEnd() const;  // 0x801AF81C, not virtual, called by CharaTask::IsControlEnd

private:
    int mStep;                   // +0x08, STEP_
    int mTimer;                  // +0x0C, starts at 45
    atn::Vector3 mDirection;     // +0x10
    atn::Vector3 mPrevColliEnd;  // +0x1C, end of the owner's capsule at the last update
};

// Vtable 0x8077FCC0.
class ControlGuarded : public ControlBase {
public:
    ControlGuarded(CharaTask* owner, int noPush);  // 0x801AF888
    virtual int Execute();  // slot 1, 0x801AF97C

private:
    int mNoPush;  // +0x08
};

// Vtable 0x8077FC48.
class ControlDamageLastOne : public ControlBase {
public:
    ControlDamageLastOne(CharaTask* owner, const atn::Vector3& direction, int type);  // 0x801AFAC0
    virtual int Execute();  // slot 1, 0x801AFF1C
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801B0300
    
    int IsEnd() const;  // 0x801B0260, not virtual, called by CharaTask::IsControlEnd

private:
    atn::Vector3 mPushVelocity;  // +0x08, only set if the type is 11: moves the owner from motion frame 30 to 54
    atn::Vector3 mRotation;      // +0x14
    int mKind;                   // +0x20, type, 9 to 12
};

}  // namespace chr

#endif  // CHR_CONTROL_DAMAGE_H
