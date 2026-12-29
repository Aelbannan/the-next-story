#pragma once
#ifndef ARMS_H
#define ARMS_H

#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/Matrix3x4.h"
#include "atn/ModelBase.h"
#include "atn/Vector3.h"
#include "db/EquipParam.h"
#include <boost/scoped_ptr.hpp>

class CharaTask;

namespace db {
struct Skill;
}

// Weapon in the hand of a character, sizeof 0x2A4. Vtable 0x80777494. Bases of Sword and Gun, which CreateArms creates.
// The class name comes from the RTTI; no method name is recovered.
// The names of the members are descriptive, unless a comment says something else.
class Arms {
public:
    // Values of mState: what the next step of loading waits for. Names descriptive, from what each value does.
    enum { STATE_FILE = 0, STATE_PARSE = 1, STATE_MODEL = 2, STATE_READY = 3 };
    // The last argument is not used.
    Arms(int category, int number, int c, CharaTask* owner, int unused);  // 0x80043EAC

    virtual ~Arms();                  // slot 0, 0x80044134
    // slot 1, 0x8004424C: loads the weapon, returns 0 once it is ready, name descriptive
    virtual int IsLoading();
    virtual void UpdateMatrix();      // slot 2, 0x80044780: puts the model at the node of the hand, name descriptive
    virtual void DrawRegister();      // slot 3, 0x80044BB0: draws the model, name descriptive
    // Called by the shot controls (0x801562A0); Gun looks the skill up.
    virtual void VFunc04(const atn::Vector3& a, const atn::Vector3& b, int c, int skillId);  // slot 4, 0x800457A0

    // Inlined in CharaTask::Update, the name is descriptive: a weapon that can be used only so many times.
    bool IsUsedUp() const { return mIsUseLimited != 0 && mUseNum <= 0; }
    int GetCategory() const { return mCategory; }  // 0x8013C43C, weak function in the game
    int GetNumber() const { return mNumber; }      // inlined in Em201ZanGurgFinal::Damaged, name descriptive
    void ReadChrFile();                    // 0x8004439C, name descriptive: reads the .chr file
    // 0x80044BD4, name descriptive: position of the node "shot", else of the weapon
    atn::Vector3 GetShotPosition() const;
    // 0x80044C30, name descriptive: one of mSkills, 0 for a negative index
    const db::Skill* GetSkill(int index) const;
    // 0x80044C50, name descriptive: does the character meet the condition of mEffect
    int IsEffectActive(const CharaTask* chara) const;
    void PlayEfp();                        // 0x80044CCC, name descriptive: starts the effect of the weapon
    void StopEfp(unsigned int stop);       // 0x80044E0C, name descriptive: stops it; the argument goes to GroupClear
    // Is the condition of the special ability met when attacker hits target.
    int CheckSPHit(int index, int kind, const atn::Vector3& position, unsigned int flags, const CharaTask* attacker,
                   const CharaTask* target, const db::Skill* skill) const;   // 0x80044E98, name descriptive
    // 0x80044F54, name descriptive: the same for one character
    int CheckSPChara(int index, const CharaTask* chara) const;
    // Special ability with this condition (mCondition, mArgument) or this type (mType, mValue); -1 means any.
    // 0x80045694, name descriptive
    const db::wp::SP* FindSP(int condition, int argument, int type, int value) const;
    bool HasSp(int condition, int argument, int type, int value) const {  // inlined, name descriptive
        return FindSP(condition, argument, type, value) != 0;
    }

    // Inlined in CharaTask::AttachArms, the names are descriptive.
    void SetParentMtx(const atn::Matrix3x4* mtx) { mParentMtx = mtx; }
    atn::ModelBase* GetModel() { return &mModel; }
    void SetMtx(const atn::Matrix3x4& mtx) { mMtx = mtx; }

    // Weak functions in the game, the names are descriptive.
    const atn::ModelBase* GetModelBase() const { return &mModel; }  // 0x8026615C, name descriptive
    void SetParam(ArmsParam* param) { mParam = param; }            // 0x804D63E4
    const ArmsParam* GetParam() const { return mParam; }           // 0x80266FAC, name descriptive

    int mCategory;                         // +0x004, 0: Sword, 1 and 2: Gun; ArmsParam::mCategory
    int mNumber;                           // +0x008, ArmsParam::mNumber
    int mUnk00C;                           // +0x00C, third argument of the constructor; only set by the constructor
    atn::ModelBase mModel;                 // +0x010
    const atn::Matrix3x4* mParentMtx;      // +0x224, matrix of the node that holds the weapon, or 0
    atn::Matrix3x4 mMtx;                   // +0x228, relative to it
    atn::Vector3 mRotation;                // +0x258, "ROTATION" of the .chr file
    atn::Vector3 mScale;                   // +0x264, "SCALE" of the .chr file
    CharaTask* mOwner;                     // +0x270
    ArmsParam* mParam;                     // +0x274
    int mShotNodeNo;                       // +0x278, node "shot", -1 if there is none
    atn::LH_Binary mFile;                  // +0x27C, /database/equipment/%s.chr
    int mState;                            // +0x284
    int mUseNum;                           // +0x288, -1
    int mIsUseLimited;                     // +0x28C, the uses are counted
    const db::Skill* mSkills[3];           // +0x290, ArmsParam::mSkillIds
    boost::scoped_ptr<atn::EfpFile> mEfp;  // +0x29C
    int mEfpPlaying;                       // +0x2A0
    db::WeaponEffect* mEffect;             // +0x2A4, 0 if the weapon has none
};

// Conditions of the special abilities; the parameters are those of the methods of Arms.
// 0x80044FBC, name descriptive
int CheckSPHitCondition(const db::wp::SP& sp, int kind, const atn::Vector3& position, unsigned int flags,
                           const CharaTask* attacker, const CharaTask* target, const db::Skill* skill);
int CheckSPCharaCondition(const db::wp::SP& sp, const CharaTask* chara);  // 0x80045510, name descriptive

// Creates the Sword or Gun of a category, 0 if there is no such weapon.
Arms* CreateArms(int category, int number, int c, CharaTask* owner, int unused);  // 0x800457A4, name descriptive

#endif  // ARMS_H
