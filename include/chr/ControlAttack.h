#pragma once
#ifndef CHR_CONTROL_ATTACK_H
#define CHR_CONTROL_ATTACK_H

#include "chr/ControlBase.h"
#include "atn/static_vector.h"
#include "db/CharaParam.h"

class HomingBullet;

namespace db {
struct Skill;
}

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Base of the attack controls. Its own vtable label is 0x8077D578.
// Vtable 0x8077D580.
class ControlAttackBase : public ControlBase {
public:
    ControlAttackBase(CharaTask* owner, const atn::Vector3& direction)
        : ControlBase(owner), mHitTimes(0), mHitStarted(0), mDirection(direction) {}
    virtual atn::Vector3 GetDirection() const { return mDirection; }  // slot 4, 0x8018EBB0
    virtual float GetHitEndFrame();  // slot 6, 0x801897B4
    virtual int IsHitFrame();  // slot 7, 0x80189634
    virtual int IsAttackingFrame() const;  // slot 8, 0x8018982C
    virtual int GetHitNum();  // slot 9, 0x80189A14
    virtual int GetHitIndex();  // slot 10, 0x801899B0
    virtual int GetHitEffectNo();  // slot 11, 0x80189A30
    virtual int GetDamageMotionNo(int isKnockdown);  // slot 12, 0x80189A8C
    virtual float GetMotionSpeed() const;  // slot 22, 0x80189B28, name descriptive

protected:
    const db::MotionAttack* GetHitTimes() const { return mHitTimes; }  // inlined in 0x801899B0, the name is descriptive
    void SetHitTimes();  // inlined in every constructor, the name is descriptive
    float GetStartFrame() const;  // inlined in the constructors of the normal attacks, the name is descriptive

    const db::MotionAttack* mHitTimes;  // +0x08, times of the hits, or null
    int mHitStarted;          // +0x0C, set at the first hit
    atn::Vector3 mDirection;  // +0x10
};

// Vtable 0x8077D500.
class ControlAttack : public ControlAttackBase {
public:
    ControlAttack(CharaTask* owner, const atn::Vector3& direction);  // 0x80189CB4
    virtual int Execute();  // slot 1, 0x8018A4D0
};

// Vtable 0x8077D480.
class ControlAttackNext : public ControlAttackBase {
public:
    ControlAttackNext(CharaTask* owner, const atn::Vector3& direction);  // 0x8018A8CC
    virtual int Execute();  // slot 1, 0x8018B090
};

// Vtable 0x8077D408.
class ControlAttackSetup : public ControlBase {
public:
    ControlAttackSetup(CharaTask* owner, int time);  // 0x8018B48C
    virtual int Execute();  // slot 1, 0x8018B610

    bool IsEnd() const { return mTimer <= 0.0f; }  // inlined at 0x802522D8, the name is descriptive

private:
    float mTimer;  // +0x08
};

// Vtable 0x8077D388.
class ControlDashAttack : public ControlAttackBase {
public:
    ControlDashAttack(CharaTask* owner, const atn::Vector3& target);  // 0x8018B6A0
    virtual int Execute();  // slot 1, 0x8018B87C

private:
    atn::Vector3 mTargetPosition;  // +0x1C
    atn::Vector3 mStartPosition;   // +0x28
};

// Vtable 0x8077D308.
class ControlJumpAttack : public ControlAttackBase {
public:
    ControlJumpAttack(CharaTask* owner, const atn::Vector3& target, const atn::Vector3& move);  // 0x8018BB7C
    virtual int Execute();  // slot 1, 0x8018BD74
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x8018C084

private:
    atn::Vector3 mTargetPosition;  // +0x1C, only set by the constructor
    atn::Vector3 mStartPosition;  // +0x28
    atn::Vector3 mJumpMove;       // +0x34, way of the jump
};

// Vtable 0x8077D288.
class ControlJumpAttack2 : public ControlAttackBase {
public:
    ControlJumpAttack2(CharaTask* owner, const atn::Vector3& target, const atn::Vector3& move);  // 0x8018C0EC
    virtual int Execute();  // slot 1, 0x8018C2E0
    virtual atn::Vector3 GetPosition() const;  // slot 3, 0x8018C650

private:
    atn::Vector3 mTargetPosition;  // +0x1C, only set by the constructor
    atn::Vector3 mStartPosition;  // +0x28
    atn::Vector3 mJumpMove;       // +0x34, way of the jump
};

// Vtable 0x8077D208.
class ControlMultiAttack : public ControlAttackBase {
public:
    ControlMultiAttack(CharaTask* owner, const atn::Vector3& direction);  // 0x8018C6B8
    virtual int Execute();  // slot 1, 0x8018C84C
    virtual void Cancel();  // slot 5, 0x8018CADC
};

// Vtable 0x8077D188.
class ControlSideWallAttack : public ControlAttackBase {
public:
    ControlSideWallAttack(CharaTask* owner, const atn::Vector3& direction);  // 0x8018CAEC
    virtual int Execute();  // slot 1, 0x8018CC74
};

// Vtable 0x8077D108.
class ControlGuardCounter : public ControlAttackBase {
public:
    ControlGuardCounter(CharaTask* owner, const atn::Vector3& direction);  // 0x8018CEF8
    virtual int Execute();  // slot 1, 0x8018D160
    virtual void Cancel();  // slot 5, 0x8018D49C

    void SetGuarded(int guarded) { mGuarded = guarded; }  // inlined in 0x80261948; the name is descriptive

private:
    int mGuarded;  // +0x1C, an attack was met; without it the counter ends early
};

// Vtable 0x8077D088.
class ControlHitBackBullet : public ControlAttackBase {
public:
    ControlHitBackBullet(CharaTask* owner, const atn::Vector3& direction, HomingBullet* bullet);  // 0x8018D4AC
    virtual int Execute();  // slot 1, 0x8018D840
    virtual void Cancel();  // slot 5, 0x8018DA70

private:
    atn::static_vector<HomingBullet*, 8> mBullets;  // +0x1C, bullets to hit back
};

// Vtable 0x8077D008.
class ControlSwapAttack : public ControlAttackBase {
public:
    ControlSwapAttack(CharaTask* owner, CharaTask* target);  // 0x8018DAE4
    virtual int Execute();  // slot 1, 0x8018DD34
    virtual void Cancel();  // slot 5, 0x8018E434

private:
    CharaTask* mTarget;               // +0x1C
    atn::Vector3 mStartPosition;      // +0x20
    atn::Vector3 mTurnStartRotation;  // +0x2C, rotation at the start of the turn
    float mTime;                      // +0x38, time since the start
};

// Vtable 0x8077CF88.
class ControlAttackLastOne : public ControlAttackBase {
public:
    ControlAttackLastOne(CharaTask* owner, const atn::Vector3& direction, CharaTask* target, int kind,
                         const db::Skill* skill);  // 0x8018E438
    virtual int Execute();  // slot 1, 0x8018E5BC
    virtual void Cancel();  // slot 5, 0x8018EB70

private:
    int mHitId;                   // +0x1C, never read
    int mHitNo;                   // +0x20, number of the current hit
    bool mBgmLowered;             // +0x24
    bool mBgmRestored;            // +0x25
    int mHitCount;                // +0x28, number of hits so far
    int mKind;                    // +0x2C, kind of the attack, 9 to 12
    const db::Skill* mNextSkill;  // +0x30, skill of the second hit
    CharaTask* mTarget;           // +0x34, target, may be null
};

}  // namespace chr

#endif  // CHR_CONTROL_ATTACK_H
