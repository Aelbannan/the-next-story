#pragma once
#ifndef CHR_CONTROL_MAGIC_H
#define CHR_CONTROL_MAGIC_H

#include "atn/SoundHandle.h"
#include "chr/ControlDropDown.h"
#include "chr/ControlMoveCursor.h"

namespace db {
struct Skill;
}

namespace chr {

// The names of the members and the methods are descriptive, unless a comment says something else.

// Vtable 0x80781840, sizeof 0x4C.
class ControlChant : public ControlMoveCursor {
public:
    // The order of the float and the integer arguments is not proven.
    // 0x801BC5B8
    ControlChant(CharaTask* owner, CharaTask* target, const atn::Vector3& position, float range, int time);
    virtual ~ControlChant();  // slot 0, 0x801BC904
    virtual int Execute();  // slot 1, 0x801BC97C
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801BDA9C
    virtual void StopSound() { mChantSound.Stop(5, 0); }  // slot 21, 0x801C038C

    // Inlined in CharaTask::ChangeChantSkill, names descriptive.
    void SetTarget(CharaTask* target) { mTarget = target; }
    void SetTime(int time) { mChantTime = time; }

private:
    // The skill that is used if the chant is cut short; inlined in ControlChant::Execute, the name is descriptive.
    const db::Skill* GetBaseSkill() const {
        const db::Skill* skill = mSkill;
        if (skill->mWeakSkillId > 0) {
            skill = db::GetSkill(skill->mWeakSkillId);
        }
        return skill;
    }

    float mRadius;                 // +0x28, range of the magic, mEffect.mRadius of the skill
    float mChantFrame;             // +0x2C, time of the chant
    atn::SoundHandle mChantSound;  // +0x30
    CharaTask* mTarget;            // +0x34
    int mChantTime;                // +0x38, time that the chant needs
    const db::Skill* mSkill;       // +0x3C, skill of the owner
    float mSpeedRate;              // +0x40, given to BattleTask::CalcChantSpeed
    bool mMagicNext;               // +0x44, the magic starts at the end
    bool mChanted;                 // +0x45, the chant is long enough
    bool mLastEffectStarted;       // +0x46, the effect of the last 90 frames is shown
    bool mUsePosition;             // +0x47, the magic goes to the cursor, not to mTarget
    float mExplodeScale;           // +0x48, size of the explosion
};

// Vtable 0x807817C8.
class ControlMagic : public ControlBase {
public:
    float GetMagicHitFrame() const;  // frame of the motion at which the magic starts, inlined, descriptive
    // 0x801BE10C
    ControlMagic(CharaTask* owner, CharaTask* target, const atn::Vector3& position, int atPosition, float explodeScale);
    virtual int Execute();  // slot 1, 0x801BE630
    virtual boost::function<void()> GetNextFunc() const;  // slot 2, 0x801BFF28
    virtual atn::Vector3 GetDirection() const;  // slot 4, 0x801C0280
    virtual int IsAttackingFrame() const;  // slot 8, 0x801C0144
    virtual int VFunc15() { return mMagicStarted && mMagicTime < 2.0f; }  // slot 15, 0x801C0360
    virtual int VFunc16() { return 0x41; }  // slot 16, 0x801C0358
    virtual atn::Vector3 GetTargetPosition() const { return mTargetPosition; }  // slot 17, 0x801C0344
    virtual bool IsAboutToAttack() const;  // slot 18, 0x801C01E0

    bool IsMagicStarted() const { return mMagicStarted; }  // inlined at 0x8025B254
    void SetMagicStarted(bool started) { mMagicStarted = started; }  // inlined at 0x80258B3C
    CharaTask* GetTarget() const { return mTarget; }  // inlined at 0x80258CC8

private:
    // sizeof 0x24.
    atn::Vector3 mTargetPosition;  // +0x08
    CharaTask* mTarget;            // +0x14
    float mMagicTime;              // +0x18
    bool mMagicEndNext;            // +0x1C, ControlMagicEnd follows
    bool mMagicStarted;            // +0x1D
    bool mUsePosition;             // +0x1E, the magic goes to mTargetPosition, not to mTarget
    bool mIsSpecialMotion;         // +0x1F
    float mExplodeScale;           // +0x20, size of the explosion
};

// Vtable 0x80781748.
class ControlMagicEnd : public ControlDropDown {
public:
    explicit ControlMagicEnd(CharaTask* owner);  // 0x801C02F4
};

}  // namespace chr

#endif  // CHR_CONTROL_MAGIC_H
