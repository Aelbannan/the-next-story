#pragma once
#ifndef SKILLEFFECT_H
#define SKILLEFFECT_H

#include "atn/MatrixUtil.h"
#include "atn/SoundHandle.h"
#include "atn/Vector3.h"
#include "boost/function.h"
#include "db/Skill.h"

class CharaTask;

namespace atn {
class EffFile;
}

// Area on the ground made by a skill, sizeof 0x140 (elements of SkillEffectManager::mEffects), constructor 0x80598878,
// destructor 0x80598904. The class name is in LastWorld_tools.rso (SkillEffect::SkillEffect); that it is this
// type is inferred: only the name is there, among the members of CharaAIData, which points to one.
// The names of the members are descriptive, unless a comment says something else.
struct SkillEffect {
    // Values of mState. Names descriptive, from what each value does.
    enum {
        STATE_START = 0,
        STATE_ACTIVE = 1,
        STATE_END = 2,     // the next update ends it
        STATE_FREE = 3
    };
    SkillEffect();
    ~SkillEffect();

    // 0x8013C514, inlined in SkillEffectManager::Play and SkillEffect::Draw. The name is descriptive.
    bool IsActive() const { return mSkill != 0 && mState != STATE_FREE; }
    // Inlined in SkillEffectManager::CountHealCircles, the name is from the offset.
    const db::SkillBase* GetChangedSkill() const { return &mChangedSkill; }
    float GetRadius() const { return mRadius * mScale; }  // 0x8013C544, inlined in Em205Ogre, name descriptive
    // Inlined in SkillEffect::Start and Update, the name is descriptive.
    void UpdateMatrix() {
        mMatrix.SetIdentity();
        mMatrix.Rotate(mRotation);
        mMatrix.m[0][3] = mPosition.x;
        mMatrix.m[1][3] = mPosition.y;
        mMatrix.m[2][3] = mPosition.z;
    }
    // The skill, or the changed copy of it when there is one. Inlined, the name is descriptive.
    const db::SkillBase* GetSkill() const {
        const db::SkillBase* skill = mSkill;
        if (IsSkillChanged()) {
            skill = &mChangedSkill;
        }
        return skill;
    }

    // Inlined in SkillEffectManager::TakeEnemyCircles, which tests the address of mChangedSkill.
    // The name is descriptive.
    void SetRadius(const db::SkillBase* skill) {
        if (skill != 0) {
            mRadius = skill->mEffect.mRadius;
        }
    }

    // The names are descriptive.
    // Starts the effect.
    // 0x805989A8, name descriptive
    void Start(const db::SkillBase* skill, CharaTask* owner, CharaTask* target, const atn::Vector3& position,
               const atn::Vector3& rotation, float scale, boost::function<void(SkillEffect*)> callback);
    void Finish();                                                  // 0x805991E4, name descriptive: ends the effect
    // 0x80599458, name descriptive: called for every effect in every frame
    void Update(int isPaused);
    // 0x80599C70, name descriptive: called by SkillEffectManager::Draw, does nothing
    void Draw();
    // 0x80599C94, name descriptive: does it apply to the character
    bool IsTarget(const CharaTask* chara) const;
    // 0x80599D64, name descriptive: is the character hit by it
    bool IsInside(const CharaTask* chara, int checkSide) const;
    // 0x80599FB8, name descriptive: scale for its effects; limitScale: 1 unless the radius is 15 to 150
    float GetEfpScale(int limitScale) const;
    // 0x8013C53C, name descriptive: weak function in the game
    const atn::Vector3& GetPosition() const { return mPosition; }

    void PlayLoopEfp(const atn::Vector3& position);  // 0x8059A000, name descriptive: plays the effect Skill +0xB0 there
    void PlayEff(const atn::EffFile* eff);  // 0x8059A0B8, name descriptive
    // 0x8059A200, name descriptive: clears the effects of mMatrix
    void ClearEff(int atOnce);
    // 0x8059A268, name descriptive: is mChangedSkill in use
    bool IsSkillChanged() const;
    // 0x8059C3F8, name descriptive
    void SetCallback(boost::function<void(SkillEffect*)> callback) { mCallback = callback; }

    int mState;                                     // +0x000
    const db::Skill* mSkill;                        // +0x004
    CharaTask* mOwner;                              // +0x008
    CharaTask* mTarget;                             // +0x00C
    atn::Vector3 mPosition;                         // +0x010
    atn::Vector3 mRotation;                         // +0x01C
    float mScale;                                   // +0x028: 1
    atn::Matrix3x4 mMatrix;                         // +0x02C: made of mPosition and mRotation by SkillEffect::Start
    float mRadius;                                  // +0x05C: copied from Skill +0x58
    int mFrame;                                     // +0x060, frames in the present state, compared with the duration
    atn::SoundHandle mSound;                        // +0x064
    boost::function<void(SkillEffect*)> mCallback;  // +0x068: last argument of Start, called with this by Finish
    int mIsAreaEffectShown;                         // +0x07C, the effect of its area is running
    db::SkillBase mChangedSkill;                    // +0x080: a changed copy of the skill
    int mIsSkillChanged;                            // +0x13C, mChangedSkill is in use
};

// 0x8059A29C, name descriptive: moves a position to the ground below it and turns the
// rotation to the ground; false without ground. onlyFlat: also false on steep ground.
bool FitToGround(atn::Vector3& position, atn::Vector3& rotation, int onlyFlat);

#endif  // SKILLEFFECT_H
