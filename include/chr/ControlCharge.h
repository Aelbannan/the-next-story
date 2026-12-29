#pragma once
#ifndef CHR_CONTROL_CHARGE_H
#define CHR_CONTROL_CHARGE_H

#include "chr/ControlMoveCursor.h"

namespace db {
struct Skill;
}

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x8077F580.
class ControlCharge : public ControlMoveCursor {
public:
    ControlCharge(CharaTask* owner, int startsCharged, const atn::Vector3* position, int useKey0);  // 0x801A2CEC
    virtual int Execute();  // slot 1, 0x801A34D4
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801A3DFC

private:
    bool IsTacViewWind() const;  // inlined, the name is descriptive

    float mRadius;            // +0x28, mEffect.mRadius of the skill
    float mChargeFrame;       // +0x2C, time of the charge
    int mCharged;             // +0x30, set when the charge was long enough: the attack follows
    int mFullyCharged;        // +0x34, set when the effect of the full charge starts
    int mHasGoal;             // +0x38, mCursorPosition comes from the constructor argument position
    int mUseKey0;             // +0x3C, KEY_UP holds the charge
    const db::Skill* mSkill;  // +0x40, skill of the owner
};

// Base of the charge attack controls.
class ControlChargeAttackBase : public ControlBase {
public:
    ControlChargeAttackBase(CharaTask* owner, const atn::Vector3& position, float time, int adjustGoal);  // 0x801A4B00
    virtual atn::Vector3 GetDirection() const;  // slot 4, 0x801A4DB0
    virtual int IsHitFrame();  // slot 7, 0x801A4DDC
    virtual int IsAttackingFrame() const;  // slot 8, 0x801A4DC4
    virtual int VFunc15() { return IsHitFrame(); }  // slot 15, 0x801A766C
    virtual int VFunc16() { return 0x23; }  // slot 16, 0x801A7664
    virtual atn::Vector3 GetTargetPosition() const { return mGoalPosition; }  // slot 17, 0x801A7650
    virtual int IsHitDone() { return mHitDone; }  // slot 19, 0x801A7648

protected:
    // inlined, the name is descriptive
    void Hit(const db::Skill* skill, const atn::Vector3& position, const atn::Vector3& rotation);

    atn::Vector3 mGoalPosition;   // +0x08
    atn::Vector3 mStartPosition;  // +0x14
    float mTimer;                 // +0x20, time left
    float mTime;                  // +0x24, time at the start
    int mHitDone;                 // +0x28, set at the hit
};

// Vtable 0x8077F488, sizeof 0x2C.
class ControlChargeAttack : public ControlChargeAttackBase {
public:
    ControlChargeAttack(CharaTask* owner, const atn::Vector3& position, int adjustGoal);  // 0x801A59F4
    virtual int Execute();  // slot 1, 0x801A5BDC
};

// Vtable 0x8077F408, sizeof 0x30.
class ControlHighJumpAttack : public ControlChargeAttackBase {
public:
    ControlHighJumpAttack(CharaTask* owner, const atn::Vector3& position, int adjustGoal, float height);  // 0x801A5E90
    virtual int Execute();  // slot 1, 0x801A6364
    virtual void Cancel();  // slot 5, 0x801A6734

private:
    float mJumpHeight;  // +0x2C
};

// Vtable 0x8077F388, sizeof 0x30.
class ControlQuarkSeirenAttack : public ControlChargeAttackBase {
public:
    // 0x801A6750
    ControlQuarkSeirenAttack(CharaTask* owner, const atn::Vector3& position, int adjustGoal, float height);
    virtual int Execute();  // slot 1, 0x801A6CFC
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801A6F58
    virtual void Cancel();  // slot 5, 0x801A6F54

private:
    float mHeight;  // +0x2C, last constructor argument, only set by the constructor
};

// Vtable 0x8077F310.
class ControlZanTackle : public ControlBase {
public:
    explicit ControlZanTackle(CharaTask* owner);  // 0x801A72EC
    virtual int Execute();  // slot 1, 0x801A73A4
    virtual void Cancel();  // slot 5, 0x801A7644

private:
    int mHitId;    // +0x08
    float mOwnerTurnRate;  // +0x0C, mTurnRate of the owner, never read
};

// Moves the goal of an attack to a place that the owner can reach from the start (0x801A4E08).
void AdjustGoalPosition(CharaTask* owner, const atn::Vector3& start, atn::Vector3& goal);

}  // namespace chr

#endif  // CHR_CONTROL_CHARGE_H
