#pragma once
#ifndef ENEMYTASHA_H
#define ENEMYTASHA_H

#include "BattleTask.h"
#include "SpecialEnemyBase.h"
#include "atn/ColliBase.h"
#include "atn/EffectManager.h"
#include "atn/EfpFile.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x16C8 (operator new before 0x805A5FCC). Constructor 0x803559F8, destructor 0x8035B42C, vtable 0x807898B0.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class EnemyTasha : public SpecialEnemyBase {
public:
    // Values of mStance. Names descriptive, from what each value does.
    enum { STANCE_POWER_HIT = 0, STANCE_FULL_GUARD = 1, STANCE_HASTE = 2, STANCE_NONE = 3 };
    // Values of mActionMode from 6 on. Names descriptive, the attacks after the words of the csv file.
    enum {
        ACTION_MODE_IDLE = 6,
        ACTION_MODE_WAIT = 7,                 // with the guard
        ACTION_MODE_APPROACH = 8,
        ACTION_MODE_NORMAL_ATTACK = 9,
        ACTION_MODE_CROSS_ATTACK = 10,
        ACTION_MODE_JUMP_ATTACK = 11,
        ACTION_MODE_SWORD_DANCE = 12,         // SwordDanceAttackBegin and Middle
        ACTION_MODE_SWORD_DANCE_FINISH = 13,
        ACTION_MODE_CHANGE_STANCE = 14,
        ACTION_MODE_COUNTER_ATTACK = 15,
        ACTION_MODE_BACK_STEP = 16,           // mBackstepDistance
        ACTION_MODE_WARP = 17,                // WarpRadius
        ACTION_MODE_WARP_ATTACK = 18          // PrepareWarpAttack
    };
    // An event during the battle, sizeof 0x14. The name is descriptive.
    struct EventParam {
        EventFlag mStartFlag;  // +0x00
        EventFlag mResultFlag;  // +0x08, 1 when the player managed the event
        float mHpRate;         // +0x10
    };

    EnemyTasha(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~EnemyTasha() {}                              // slot 0  0x8035B42C
    virtual bool Query();                                 // slot 1  0x80355C98
    virtual void Execute();                               // slot 2  0x803563E4
    virtual void SetMindows(atn::MindowsFolder* parent);  // slot 10 0x8035B034
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x80357004
    virtual int GetAttackedSpecialType(CharaTask* attacker);  // slot 24 0x8035B234
    virtual void StartAttackedSpecialType(int type, CharaTask* attacker);  // slot 25 0x8035B368
    virtual void StartIdle();                             // slot 61 0x80357344
    virtual void SetActionMode(int mode);                 // slot 62 0x803579FC
    virtual void UpdateActionMode();                      // slot 63 0x80357F48
    virtual void UpdateAction();                          // slot 64 0x80358A5C
    virtual int PreDamaged(AttackInfo& info);            // slot 65 0x80356A98

    void ReadParameter(const char* buffer, unsigned int size);  // 0x80355DD8, name descriptive: reads the text file
    // 0x80357330, name descriptive: takes the player as the target
    void TargetPlayer();
    // 0x8035738C, name descriptive: turns to the target, true if the step was at least limit degrees
    bool TurnToTarget(float rate, float limit);
    // 0x803576F8, name descriptive: chooses mWarpPosition, a point around the target
    void SelectMovePosition(float radius);
    bool PrepareWarpAttack();                   // 0x8035A9F4, name descriptive: prepares the attack after a warp
    bool IsNextEventHP();                       // 0x8035AB78, name descriptive: is the HP low enough for the next event
    void StartMotion(int motionNo, int loop, float speed);  // 0x8035ACB8, name descriptive
    // 0x8035ACF0, name descriptive: starts the effect of an action
    void PlayActionEffect(int actionMode);

    // Inlined wherever an action ends; the name is descriptive.
    void ClearEffect(int actionMode) {
        switch (actionMode) {
        case ACTION_MODE_JUMP_ATTACK:
            atn::EffectManager::instance_->GroupClear(this, 1000, 1);
            break;
        case ACTION_MODE_CHANGE_STANCE:
            atn::EffectManager::instance_->GroupClear(this, 5, 1);
            break;
        case ACTION_MODE_WARP:
            atn::EffectManager::instance_->GroupClear(this, 0, 1);
            break;
        }
    }

    // Inlined tests that leave a bool in a register (0x803568A0, 0x80356EF4); the names are descriptive.
    bool IsHaste() const {
        if (mStance == STANCE_HASTE && mActionMode != ACTION_MODE_CHANGE_STANCE) {
            return true;
        }
        return false;
    }
    bool IsSkillAction() const {
        if ((mActionMode >= ACTION_MODE_JUMP_ATTACK && mActionMode <= ACTION_MODE_SWORD_DANCE_FINISH) ||
            mActionMode == ACTION_MODE_COUNTER_ATTACK) {
            return true;
        }
        return false;
    }

    // Is the target in the active part of an attack that reaches this enemy? Inlined at 0x803568C8.
    bool IsAttackedBy(CharaTask* target) {
        if (target->IsRunning() && target->GetCtrlMode() == CONTROL_MODE_PROGRAM &&
            (target->IsAttackingFrame() || target->IsHitFrame()) &&
            BattleTask::instance_->FindAttackHitSphere(target, this, target->GetSkill(), -1, 0.0f) >= 0) {
            return true;
        }
        return false;
    }

    // Both are inlined at 0x803569EC and 0x803581BC; the names are descriptive.
    void StartEvent();         // the first event that is not set yet
    int SelectAttack() const;  // number of the next attack

    int mPhase;                               // +0x14D4, debug label "Phase"
    int mLastSetMode;                         // +0x14D8, 0x80357A20: last argument of SetActionMode
    int mLastCtrlMode;                        // +0x14DC, 0x80355A74
    int mStance;                              // +0x14E0, 0x80355A78
    int mNextStance;                          // +0x14E4, 0x80355A7C
    float mStanceTimer;                       // +0x14E8, 0x80355A80
    CharaTask* mTarget;                       // +0x14EC, target of the current action, 0x80356858
    float mUnk14F0;                           // +0x14F0, 0x80355A84, only set by the constructor
    float mUnk14F4;                           // +0x14F4, 0x80355A88, only set by the constructor
    float mUnk14F8;                           // +0x14F8, 0x80355A8C, only set by the constructor
    float mAttackDistance;                    // +0x14FC, debug label "AttackDistance"
    atn::Vector3 mMoveEnd;                    // +0x1500, end of the attack after a warp, 0x8035A804
    atn::Vector3 mMoveStart;                  // +0x150C, start of the attack after a warp, 0x8035A8B4
    int mWaitFrame;                           // +0x1518, debug label "WaitFrame"
    int mAttackChanceFrame;                   // +0x151C, debug label "AttackChanceFrame"
    int mChaseCancelFrame;                    // +0x1520, debug label "ChaseCancelFrame"
    float mJumpAttackDistance;                // +0x1524, 0x80355AA0
    float mWarpRadius;                        // +0x1528, 0x80355AA4
    float mWarpAngleMin;                      // +0x152C, 0x80355AA8
    float mWarpAngleMax;                      // +0x1530, 0x80355AAC
    atn::Vector3 mWarpPosition;               // +0x1534, 0x8035784C
    int mCounterWaitFrame;                    // +0x1540, 0x80355AB0
    bool mIsCountering;                       // +0x1544, 0x80355AB4
    bool mTurnsAtGetUp;                       // +0x1545, 0x80355AB8
    float mUnk1548;                           // +0x1548, 0x80355ABC, only set by the constructor
    int mAttackChanceTimer;                   // +0x154C, 0x80355AC0
    int mDamagedTimer;                        // +0x1550, 0x80355AC4: frames after a hit in which a back step is longer
    int mStanceHitCount;                      // +0x1554, 0x80355AC8
    float mBackstepDistance;                  // +0x1558, 0x80355ACC
    const db::Skill* mNormalAttack;           // +0x155C, 0x80355AD0
    const db::Skill* mCrossAttack;            // +0x1560, 0x80355AD4
    const db::Skill* mJumpAttack;             // +0x1564, 0x80355AD8
    const db::Skill* mCounterAttack;          // +0x1568, 0x80355ADC
    const db::Skill* mSwordDanceAttackBegin;  // +0x156C, 0x80355AE0
    const db::Skill* mSwordDanceAttackMiddle;  // +0x1570, 0x80355AE4
    const db::Skill* mSwordDanceAttackFinish;  // +0x1574, 0x80355AE8
    const db::Skill* mStanceSkill[3];          // +0x1578, skills of the stances, indexed by mStance (0x80357C3C)
    const db::Skill* mEventDamageSkill;        // +0x1584, 0x80355AEC
    atn::static_vector<EventParam, 8> mEvent;  // +0x1588, count and items, 0x80355AF0
    int mCurrentEventIndex;                    // +0x162C, 0x80355B3C
    int mLastEventIndex;                       // +0x1630, 0x80355B44
    atn::EfpFile mBs007aEfp;                   // +0x1634, constructed at 0x80355B48
    atn::EfpFile mSp007dEfp;                   // +0x1640, constructed at 0x80355B50
    atn::EfpFile mCm006Efp;                    // +0x164C, constructed at 0x80355B58
    atn::EfpFile mEv027Efp;                    // +0x1658, constructed at 0x80355B60
    EventFlag mProvokeNotifyFlag;              // +0x1664, "ProvokeNotifyFlag" in the text file
    EventFlag mFullGuardActNotifyFlag;         // +0x166C, "FullGuardActNotifyFlag" in the text file
    EventFlag mFullGuardHitNotifyFlag;         // +0x1674, "FullGuardHitNotifyFlag" in the text file
    EventFlag mFullGuardBreakNotifyFlag;       // +0x167C, "FullGuardBreakNotifyFlag" in the text file
    EventFlag mHasteActNotifyFlag;             // +0x1684, "HasteActNotifyFlag" in the text file
    EventFlag mHasteHitNotifyFlag;             // +0x168C, "HasteHitNotifyFlag" in the text file
    EventFlag mHasteBreakNotifyFlag;           // +0x1694, "HasteBreakNotifyFlag" in the text file
    EventFlag mHasteStateNotifyFlag;           // +0x169C, "HasteStateNotifyFlag" in the text file
    EventFlag mPowerHitActNotifyFlag;          // +0x16A4, "PowerHitActNotifyFlag" in the text file
    EventFlag mPowerHitHitNotifyFlag;          // +0x16AC, "PowerHitHitNotifyFlag" in the text file
    atn::MindowsScopePtr mMindows;             // +0x16B4, destroyed at 0x8035B474
    int mDebugDisp;                            // +0x16B8, debug label "DebugDisp"
    int mDebugLog;                             // +0x16BC, debug label "DebugLog"
    float mBackstepDisRate;                    // +0x16C0, debug label "BackstepDisRate"
    int mAttackTest;                           // +0x16C4, debug label "AttackTest"
};

#endif  // ENEMYTASHA_H
