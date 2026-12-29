#pragma once
#ifndef CHR_CONTROL_STICK_BY_QUARK_H
#define CHR_CONTROL_STICK_BY_QUARK_H

#include "chr/ControlBase.h"
#include "chr/DoubleFunction.h"
#include "atn/SoundHandle.h"

class Bullet;
class Em302Kraken;
class EnemyQuarkStand;

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x8077ED08.
class ControlStickByQuark : public ControlBase {
public:
    ControlStickByQuark(CharaTask* owner, EnemyQuarkStand* quark);  // 0x80192908
    virtual int Execute();  // slot 1, 0x80192948
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x80193074
    virtual void Cancel();  // slot 5, 0x8019355C
    void StartStrike();  // 0x80192FB4, called by EnemyQuarkStand at 0x8034B8CC


private:
    EnemyQuarkStand* mQuark;  // +0x08, who holds the owner
    bool mEscaped;            // +0x0C, the owner got free
    bool mStruck;             // +0x0D, the hit has started
    bool mThrownOff;          // +0x0E, the owner is thrown off
    int mRestSwingCount;      // +0x10, swings of the lever left until the owner gets free
};

// Vtable 0x8077EC90.
class ControlThrust : public ControlBase {
public:
    ControlThrust(CharaTask* owner, CharaTask* target, atn::Vector3 offset, int canRepeat);  // 0x8019356C
    virtual int Execute();  // slot 1, 0x801937CC

private:
    bool CanRepeat() const;                                                  // inlined in Execute, name descriptive
    void Hit(const atn::Vector3& position, const atn::Vector3& rotation);  // inlined in Execute, name descriptive

    atn::Vector3 mApproachMove;  // +0x08, movement per frame of the approach
    float mApproachTurn;         // +0x14, turn per frame of the approach
    CharaTask* mTarget;          // +0x18
    int mRepeatable;             // +0x1C, can the thrust be repeated
    int mRepeatCount;            // +0x20, how often it was repeated
    int mRewinding;              // +0x24, the motion runs backwards for another thrust
};

// Vtable 0x8077EC18.
class ControlThrustForCrab : public ControlBase {
public:
    ControlThrustForCrab(CharaTask* owner, CharaTask* target);  // 0x80193EF8
    virtual int Execute();  // slot 1, 0x80194334

private:
    void Hit(const atn::Vector3& position, const atn::Vector3& rotation);  // inlined in Execute, name descriptive

    atn::Vector3 mApproachMove;  // +0x08, movement per frame to the target
    atn::Vector3 mReturnMove;    // +0x14, movement per frame back
    int mUnk20;                  // +0x20, (size from CharaTask::StartThrustForCrab), never used
};

// Vtable 0x8077EBA0.
class ControlThrustForKraken : public ControlBase {
public:
    ControlThrustForKraken(CharaTask* owner, Em302Kraken* target, const atn::Vector3 position);  // 0x80194550
    virtual int Execute();  // slot 1, 0x80194790
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x80194D5C

private:
    void Hit(const atn::Vector3& position, const atn::Vector3& rotation);  // inlined in Execute, name descriptive

    atn::Vector3 mStartPosition;   // +0x08, start of the thrust
    atn::Vector3 mTargetPosition;  // +0x14
    atn::Vector3 mEndPosition;     // +0x20, position after the thrust
    atn::Vector3 mStartDirection;  // +0x2C, direction at the start of the approach
    atn::Vector3 mEndDirection;    // +0x38, direction at its end
};

// Vtable 0x8077EB28.
class ControlThrustForQuarkStand : public ControlBase {
public:
    ControlThrustForQuarkStand(CharaTask* owner, CharaTask* target, int kind);  // 0x80194E2C
    virtual int Execute();  // slot 1, 0x801953B8
    virtual void Cancel();  // slot 5, 0x801957D4
    virtual int IsHitDone() { return mHitDone; }  // slot 19, 0x801A0420

private:
    void Hit(const db::Skill* skill, const atn::Vector3& position,
             const atn::Vector3& rotation);  // inlined in Execute, name descriptive

    CharaTask* mTarget;           // +0x08, only set by the constructor
    int mKind;                    // +0x0C, 2 selects the slow motion variant
    atn::Vector3 mGoalPosition;   // +0x10, position at the end of the approach
    atn::Vector3 mStartPosition;  // +0x1C, position at its start
    int mHitDone;                 // +0x28, set when the hit is done
    atn::Vector3 mMoveDirection;  // +0x2C, direction of the movement after the hit
};

// Vtable 0x8077EAB0.
class ControlThrustForGhoul : public ControlBase {
public:
    // Moves the owner against a node of the target; the name of the node is not used.
    ControlThrustForGhoul(CharaTask* owner, CharaTask* target, const char* node);  // 0x801957F0
    virtual int Execute();  // slot 1, 0x80195AD0
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x801963F4
    virtual void Cancel();   // slot 5, 0x8019640C
    virtual void UpdateMotionCallback();  // slot 14, 0x80196408
    virtual int IsHitDone() { return mHitDone; }  // slot 19, 0x801A0418

private:
    CharaTask* mTarget;           // +0x08
    int mUnk0C;                   // +0x0C, never used
    atn::Vector3 mPosition;       // +0x10
    atn::Vector3 mGoalPosition;   // +0x1C, goal of the movement
    atn::Vector3 mStartPosition;  // +0x28, start of the movement
    float mTimer;                 // +0x34
    bool mHitDone;                // +0x38, set when the hit is done
    bool mReturnStarted;          // +0x39, set when the way back is known
};

// Vtable 0x8077EA38.
class ControlThrustForCocoon : public ControlBase {
public:
    ControlThrustForCocoon(CharaTask* owner, CharaTask* target, int skillId);  // 0x80196428
    virtual int Execute();  // slot 1, 0x80196548

private:
    void Hit(const atn::Vector3& position, const atn::Vector3& rotation);  // inlined in Execute, name descriptive

    atn::Vector3 mGoalPosition;   // +0x08, position at the end of the approach
    atn::Vector3 mStartPosition;  // +0x14, position at its start
    float mGoalAngle;             // +0x20, direction to turn to
    CharaTask* mTarget;           // +0x24, the control ends early when this one is dead
    int mSkillId;                 // +0x28, skill id of the hit
    bool mHitDone;                // +0x2C, set when the hit is done
};

// Vtable 0x8077E9C0.
class ControlAbsorbed : public ControlBase {
public:
    ControlAbsorbed(CharaTask* owner);  // 0x80196974
    virtual int Execute();  // slot 1, 0x80196A18
};

// Vtable 0x8077E948.
class ControlStickSword : public ControlBase {
public:
    virtual int Execute();  // slot 1, 0x80196A20

private:
    CharaTask* mTarget;  // +0x08
};

// Vtable 0x8077E8D0.
class ControlStickSwordSp : public ControlBase {
public:
    virtual int Execute();  // slot 1, 0x80196A98

    int IsEnd() const;  // 0x80196C68, not virtual, called by CharaTask::IsControlEnd

private:
    int mUnk08[3];    // +0x08, never used
    Bullet* mBullet;  // +0x14, ends with the motion
    int mStep;        // +0x18, state
};

// Vtable 0x8077E858.
class ControlMatHoldGuard : public ControlBase {
public:
    virtual int Execute();  // slot 1, 0x80196CD4
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801971B8
    virtual void Cancel();  // slot 5, 0x80197518

private:
    atn::Matrix3x4* mHoldMatrix;  // +0x08, node that holds the owner
    int mRestPressCount;          // +0x0C, button presses left until the owner gets free
};

// Vtable 0x8077E7E0.
class ControlMatHoldPre : public ControlBase {
public:
    ControlMatHoldPre(CharaTask* owner, CharaTask* holder);  // 0x80197528
    virtual int Execute();  // slot 1, 0x801975F4

private:
    CharaTask* mHolder;  // +0x08, who holds the owner
};

// Vtable 0x8077E768.
class ControlMatHold : public ControlBase {
public:
    ControlMatHold(CharaTask* owner, atn::Matrix3x4* node);  // 0x801978C0
    virtual int Execute();  // slot 1, 0x80197994
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x80197A68
    virtual void Cancel();  // slot 5, 0x80197DC8

private:
    atn::Matrix3x4* mAttachMatrix;  // +0x08, node that holds the owner
    int mRestPressCount;            // +0x0C, button presses left until the owner gets free
};

// Vtable 0x8077E6F0.
class ControlMatHoldRelease : public ControlBase {
public:
    ControlMatHoldRelease(CharaTask* owner);  // 0x801980B4
    virtual int Execute();  // slot 1, 0x80198400
};

// Vtable 0x8077E678.
class ControlMatHoldDamage : public ControlBase {
public:
    ControlMatHoldDamage(CharaTask* owner);  // 0x80198528
    virtual int Execute();  // slot 1, 0x80198874
};

// Vtable 0x8077E600.
class ControlThrown : public ControlBase {
public:
    // Values of mStep. Names descriptive.
    enum { STEP_WITH_CANNONBALL = 0, STEP_THROWN = 1, STEP_RECOVERS = 2, STEP_FALLS = 3 };
    ControlThrown(CharaTask* owner, const atn::Vector3& target, int time);  // 0x80198C08
    virtual int Execute();  // slot 1, 0x8019905C
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x80199334

private:
    atn::Vector3 mTargetPosition;  // +0x08
    atn::Vector3 mVelocity;        // +0x14
    int mTimer;                    // +0x20
    int mStep;                     // +0x24, state
    int mRestSwingCount;           // +0x28, swings of the lever left until the owner recovers
    int mRecover;                  // +0x2C, the owner recovers
};

// Vtable 0x8077E588.
class ControlThrownAway : public ControlBase {
public:
    ControlThrownAway(CharaTask* owner, atn::Matrix3x4* matrix, int time);  // 0x80199348
    virtual ~ControlThrownAway();  // slot 0, 0x801993EC
    virtual int Execute();  // slot 1, 0x80199450
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x80199760

private:
    atn::Matrix3x4* mAttachMatrix;  // +0x08, stored in the owner while thrown
    int mTimer;                     // +0x0C
};

// Vtable 0x8077E510.
class ControlThrownAvoid : public ControlBase {
public:
    ControlThrownAvoid(CharaTask* owner, atn::Matrix3x4* node, const atn::Vector3& velocity);  // 0x80199788
    virtual int Execute();  // slot 1, 0x80199AFC
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x8019A0C4
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x8019A020

private:
    atn::Matrix3x4* mAttachMatrix;  // +0x08, node that holds the owner
    atn::Vector3 mVelocity;         // +0x0C
};

// Vtable 0x8077E498.
class ControlCaughtSkelton : public ControlBase {
public:
    ControlCaughtSkelton(CharaTask* owner, CharaTask* holder);  // 0x8019A3F4
    virtual int Execute();  // slot 1, 0x8019A524

private:
    CharaTask* mHolder;                 // +0x08
    const atn::Matrix3x4* mHoldMatrix;  // +0x0C, node of mHolder that holds the owner
    int mUnk10[3];                      // +0x10, sizeof 0x1C (operator new before 0x80249720); never used
};

// Vtable 0x8077E420.
class ControlThrownSkelton : public ControlBase {
public:
    ControlThrownSkelton(CharaTask* owner, const atn::Vector3& target, const db::Skill* skill);  // 0x8019A580
    virtual int Execute();  // slot 1, 0x8019A8A8
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x8019AC60

private:
    const db::Skill* mSkill;       // +0x08
    atn::Vector3 mTargetPosition;  // +0x0C
    atn::Vector3 mDirection;       // +0x18; sizeof 0x24 (operator new before 0x80249AFC)
};

// Vtable 0x8077E3A8.
class ControlThrownBreakSkelton : public ControlBase {
public:
    ControlThrownBreakSkelton(CharaTask* owner);  // 0x8019AFE8
    virtual int Execute();  // slot 1, 0x8019B068
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x8019B0F0

private:
    int mUnk08[6];  // +0x08, sizeof 0x20 (operator new before 0x802491E0); never used
};

// Vtable 0x8077E330.
class ControlThreadCatch : public ControlBase {
public:
    ControlThreadCatch(CharaTask* owner, CharaTask* catcher, int playSound);  // 0x8019B29C
    virtual ~ControlThreadCatch();  // slot 0, 0x8019B630
    virtual int Execute();  // slot 1, 0x8019B6A8
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x8019BA1C
    virtual void Cancel();  // slot 5, 0x8019BA08

private:
    int mStep;                    // +0x08, state
    CharaTask* mCatcher;          // +0x0C, who has caught the owner, only set by the constructor
    atn::Vector3 mPushVelocity;   // +0x10, away from the catcher
    int mHoldStrength;            // +0x1C, how much is left until the owner gets free
    atn::SoundHandle mHoldSound;  // +0x20
    int mPlaySound;               // +0x24
};

// Vtable 0x8077E2B8.
class ControlThreadDead : public ControlBase {
public:
    ControlThreadDead(CharaTask* owner, CharaTask* enemy);  // 0x8019BD48
    virtual int Execute();  // slot 1, 0x8019BE14
    virtual void Cancel();  // slot 5, 0x8019BE88

private:
    CharaTask* mEnemy;  // +0x08, only set by the constructor
};

// Vtable 0x8077E240.
class ControlThreadRelease : public ControlBase {
public:
    ControlThreadRelease(CharaTask* owner);  // 0x8019BE9C
    virtual int Execute();  // slot 1, 0x8019BF8C

private:
    int mDead;  // +0x08, the owner is dead
};

// Vtable 0x8077E1C8.
class ControlBoundShade : public ControlBase {
public:
    ControlBoundShade(CharaTask* owner, int time, int skillId, int count);  // 0x8019BFF0
    virtual int Execute();  // slot 1, 0x8019C104
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x8019C234

private:
    int mStep;            // +0x08, state
    int mHoldTime;        // +0x0C, length in frames
    int mTime;            // +0x10, timer
    int mRestSwingCount;  // +0x14, swings of the lever left until the owner gets free
    int mSkillId;         // +0x18
};

// Vtable 0x8077E150.
class ControlThrownSimple : public ControlBase {
public:
    virtual int Execute();  // slot 1, 0x8019D98C
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x8019DA3C

private:
    atn::Vector3 mPosition;  // +0x08
    atn::Vector3 mVelocity;  // +0x14
    int mTimer;              // +0x20, counted down, never read
};

// Vtable 0x8077E0D8.
class ControlAbsorbedHP : public ControlBase {
public:
    ControlAbsorbedHP(CharaTask* owner, CharaTask* attacker, const db::Skill* skill);  // 0x8019DA50
    virtual int Execute();  // slot 1, 0x8019DBA4
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x8019DF0C

private:
    atn::Vector3 mGoalPosition;  // +0x08, position in front of the attacker
    int mRestSwingCount;         // +0x14, swings of the lever left until the owner gets free
    int mDamageTimer;            // +0x18, frames until the next damage
    CharaTask* mAttacker;        // +0x1C
    const db::Skill* mSkill;     // +0x20
};

// Vtable 0x8077E060.
class ControlAbsorbedHPReleased : public ControlBase {
public:
    ControlAbsorbedHPReleased(CharaTask* owner);  // inlined in ControlAbsorbedHP::GetNextFunc
    virtual int Execute();  // slot 1, 0x8019E4A4
};

// Vtable 0x8077DFE8.
class ControlCliffhangZanGurg : public ControlBase {
public:
    // Values of mStep. Names descriptive.
    enum { STEP_JUMPS = 0, STEP_CATCHES = 1, STEP_HOLDS = 2 };
    // 0x8019E4F4
    ControlCliffhangZanGurg(CharaTask* owner, const atn::Vector3 start, const atn::Vector3 end,
                            const atn::Vector3 endDirection);
    virtual int Execute();  // slot 1, 0x8019E670
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x8019EAF0
    virtual int GetHitIndex() { return mPressCount; }  // slot 10, 0x801A0410

private:
    int mStep;                     // +0x08, state
    int mPressCount;               // +0x0C, counts the button presses
    atn::Vector3 mStartPosition;   // +0x10
    atn::Vector3 mGoalPosition;    // +0x1C
    atn::Vector3 mStartDirection;  // +0x28, direction at the start
    atn::Vector3 mGoalDirection;   // +0x34, direction at the goal
};

// Vtable 0x8077DF70.
class ControlEndCliffhangZanGurg : public ControlBase {
public:
    ControlEndCliffhangZanGurg(CharaTask* owner, const atn::Vector3 center);  // 0x8019EB7C
    virtual int Execute();  // slot 1, 0x8019EC68
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x8019EF70

private:
    atn::Vector3 mCenter;       // +0x08, centre of the movement
    atn::Vector3 mStartOffset;  // +0x14, start of the movement relative to the centre
};

// Vtable 0x8077DEF8.
class ControlStickZanGurgStand : public ControlBase {
public:
    // 0x8019F0A8
    ControlStickZanGurgStand(CharaTask* owner, const atn::Vector3 position, const atn::Vector3 direction);
    virtual int Execute();  // slot 1, 0x8019F398
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x8019F5BC
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x8019F530

private:
    atn::Vector3 mPosition;   // +0x08
    atn::Vector3 mDirection;  // +0x14
};

// Vtable 0x8077DE80.
class ControlStickZanGurgCliff : public ControlBase {
public:
    // 0x8019F8E8
    ControlStickZanGurgCliff(CharaTask* owner, const atn::Vector3 position, const atn::Vector3 direction);
    virtual int Execute();  // slot 1, 0x8019F998
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x8019FC6C
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x8019FBE0

private:
    atn::Vector3 mPosition;   // +0x08, only set by the constructor
    atn::Vector3 mDirection;  // +0x14
};

// Vtable 0x8077DE08.
class ControlReflectLaser : public ControlBase {
public:
    ControlReflectLaser(CharaTask* owner, const atn::Vector3& direction);  // removed by the linker, see the source
    virtual ~ControlReflectLaser();  // slot 0, 0x8019FE4C
    virtual int Execute();  // slot 1, 0x8019FEC4

    void RequestEnd() { mEndRequested = 1; }  // 0x80319998

private:
    atn::Vector3 mDirection;      // +0x08, direction of the laser
    atn::Matrix3x4 mLaserMatrix;  // +0x14
    int mUnk44;                   // +0x44, only set by the constructor
    float mLength;                // +0x48
    int mEndRequested;            // +0x4C, end the control
};

}  // namespace chr

#endif  // CHR_CONTROL_STICK_BY_QUARK_H
