#pragma once
#ifndef ENEMYTRISTA_H
#define ENEMYTRISTA_H

#include "EnemyTask.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x15B8 (operator new before 0x805A5C8C). Constructor 0x8035BEA4, destructor 0x8035DE10, vtable 0x80789B88.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class EnemyTrista : public EnemyTask {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_WAIT = 6,
        ACTION_MODE_NORMAL_ATTACK = 7,
        ACTION_MODE_HIGH_JUMP_ATTACK = 8,
        ACTION_MODE_BACK_STEP = 9,
        ACTION_MODE_SHINGAN = 10,
        ACTION_MODE_EVENT = 11  // waits for the attack that starts the event; nothing sets it
    };

    // An event during the battle (the name is descriptive), sizeof 0x0C, filled from a text file at 0x8035C424.
    struct EventParam {
        int mStartFlag;  // +0x00, local flag, set when the event starts
        int mResultFlag;  // +0x04, local flag, set when the player missed the event (0x8035C540)
        float mHpRate;   // +0x08, rate of the HP at which the event starts
    };

    EnemyTrista(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~EnemyTrista() {}                            // slot 0  0x8035DE10
    virtual bool Query();                                 // slot 1  0x8035C0E4
    virtual void Execute();                               // slot 2  0x8035C47C
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x8035D7D4
    virtual void SetDead();                               // slot 15 0x8035DA0C
    virtual int GetOverrideAttackBonus(int kind, const CharaTask* target) const;  // slot 40 0x8035D6B8

    void ReadParameter();                     // 0x8035C1B4, name descriptive: reads mParamFile
    void UpdateWait();                        // 0x8035C8CC, name descriptive: waits and chooses the next action
    void StartNormalAttack();                 // 0x8035CE58, name descriptive
    void UpdateNormalAttack();                // 0x8035CF78, name descriptive: ACTION_MODE_NORMAL_ATTACK
    void UpdateHighJumpAttack();              // 0x8035D294, name descriptive: ACTION_MODE_HIGH_JUMP_ATTACK
    // 0x8035D4E0, name descriptive: calculates mBackStepPosition, the position after a knock back
    bool CalcKnockBackPosition(const AttackInfo& info);
    bool IsEventAttack();  // 0x8035DA94, name descriptive: does the attack of the target start an event
    // 0x8035DC58, name descriptive: changes mShinganActive with its effects
    void SetShinganActive(int enable, float time);

    // Inlined; the names are descriptive.
    void SetAction(int mode, int timer);
    void EndCamera(GameCamera* camera);
    void StartEvent();
    // The order of the temporaries in EnemyTrista::SetShinganActive shows this inline function;
    // the name is descriptive.
    void PlayEfpOnModel(const atn::EfpFile& efp);
    bool IsHighJumpAttack() const;
    bool IsInvalidSkill(const db::Skill* skill);
    void KeepEventHp();

    atn::LH_Binary mParamFile;                // +0x14B0, constructed at 0x8035BEE0
    int mActionTimer;                         // +0x14B8, frames in the action
    int mDiveNext;                            // +0x14BC, step to the side or forwards; never set to 1
    int mUseShingan;                          // +0x14C0, use ControlShingan next
    atn::Vector3 mBackStepPosition;           // +0x14C4, 0x8035D5F0
    int mCurrentEventIndex;                   // +0x14D0, index of the running event, or -1
    int mLastEventIndex;                      // +0x14D4, index of the last finished event, or -1
    int mCameraActive;                        // +0x14D8, the camera follows the high jump attack
    int mShinganBroken;                       // +0x14DC, 0x8035BF18: the last attack broke the Shingan
    int mShinganActive;                       // +0x14E0, attacks are avoided while it is set (ControlShingan)
    float mShinganTimer;                      // +0x14E4, frames left of mShinganActive
    const db::Skill* mNormalAttack;           // +0x14E8, "NormalAttackID"
    const db::Skill* mGuardCounter;           // +0x14EC, "GuardCounterID"
    const db::Skill* mHighJumpAttack;         // +0x14F0, "HighJumpAttackID"
    const db::Skill* mEventDamageSkill;       // +0x14F4, "EventDamageSkillID"
    atn::EfpFile mShinganEfp;                 // +0x14F8, constructed at 0x8035BF34
    atn::EfpFile mShinganLoopEfp;             // +0x1504, constructed at 0x8035BF3C
    atn::EfpFile mShinganEndEfp;              // +0x1510, constructed at 0x8035BF44
    // +0x151C, skills that cannot hit while mShinganActive is set
    atn::static_vector<const db::Skill*, 8> mAvoidSkills;
    atn::static_vector<EventParam, 8> mEvent;  // +0x1540, count and items, 0x8035BF6C
    int mWaitFrame;                            // +0x15A4, debug label "WaitFrame"
    int mDamageSubtractWait;                   // +0x15A8, debug label "DamageSubtractWait"
    float mAttackChanceFrame;                  // +0x15AC, debug label "AttackChanceFrame"
    int mChaseCancelFrame;                     // +0x15B0, debug label "ChaseCancelFrame"
    atn::MindowsScopePtr mMindows;             // +0x15B4, destroyed at 0x8035DE58
};

#endif  // ENEMYTRISTA_H
