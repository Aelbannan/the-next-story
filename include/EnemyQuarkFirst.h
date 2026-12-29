#pragma once
#ifndef ENEMYQUARKFIRST_H
#define ENEMYQUARKFIRST_H

#include "SpecialEnemyBase.h"
#include "atn/EfpFile.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1588 (operator new before 0x805A5F64). Constructor 0x80334CD8, destructor 0x803387DC, vtable 0x807891D4.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
class EnemyQuarkSecond;

// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class EnemyQuarkFirst : public SpecialEnemyBase {
public:
    // Values of mStance and mNextStance. Names descriptive, from what each value does.
    enum { STANCE_POWER_HIT = 0, STANCE_FULL_GUARD = 1, STANCE_NONE = 2 };
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_WAIT = 6,
        ACTION_MODE_APPROACH = 7,
        ACTION_MODE_JUMP_ATTACK = 8,    // mJumpAttack
        ACTION_MODE_CHANGE_STANCE = 9,
        ACTION_MODE_WARP = 10,
        ACTION_MODE_DASH = 11           // SetDashPositions
    };
    EnemyQuarkFirst(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~EnemyQuarkFirst();                           // slot 0  0x803387DC
    virtual bool Query();                                 // slot 1  0x80334E74
    virtual void Execute();                               // slot 2  0x80335374
    virtual void SetMindows(atn::MindowsFolder* folder);  // slot 10 0x80338568
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x80335788
    // slot 17 0x803386FC
    virtual int GetMagicGuardType(CharaTask* attacker, const db::Skill* skill,
                                  const atn::Vector3& position, const atn::Vector3& direction) const;
    virtual int GetOverrideAttackBonus(int kind, const CharaTask* target) const;  // slot 40 0x80338770
    virtual void StartIdle();                             // slot 61 0x80335940
    virtual void SetActionMode(int mode);                 // slot 62 0x80335988
    virtual void UpdateActionMode();                      // slot 63 0x80336518
    virtual void UpdateAction();                          // slot 64 0x80336C8C
    virtual int PreDamaged(AttackInfo& info);            // slot 65 0x80335600

    void ReadParameter(const char* text, unsigned int size);  // 0x80334FDC, name descriptive
    // 0x803383E4, name descriptive: sets the start and the end of the dash attack
    bool SetDashPositions();

private:
    // Inlined, the names are descriptive.
    bool TurnToTarget(float rate, float limit);
    bool FindWarpPosition();
    void StartWarpEffect();
    void EndWarpEffect();
    void EndCamera(GameCamera* camera);
    bool IsHit(CharaTask* target, const db::Skill* skill);
    void NotifyEvent(const EventFlag& flag);

public:

    int mPhase;                     // +0x14D4, debug label "Phase"
    int mStance;                    // +0x14D8, STANCE_, index in mStanceSkill
    int mNextStance;                // +0x14DC, next value of mStance
    float mStanceTimer;             // +0x14E0, time until the stance changes
    CharaTask* mTarget;             // +0x14E4, 0x80335890
    float mAttackDistance;          // +0x14E8, debug label "AttackDistance"
    atn::Vector3 mMoveEnd;          // +0x14EC, end of the dash attack or of the warp
    atn::Vector3 mMoveStart;        // +0x14F8, start of the dash attack
    int mWaitFrame;                 // +0x1504, debug label "WaitFrame"
    int mChaseCancelFrame;          // +0x1508, debug label "ChaseCancelFrame"
    int mCounterWaitFrame;          // +0x150C, this and the next ones have the names of the CSV file (ReadParameter)
    const db::Skill* mNormalAttack;   // +0x1510
    const db::Skill* mCounterAttack;  // +0x1514
    const db::Skill* mPikeSkill;      // +0x1518
    const db::Skill* mJumpAttack;     // +0x151C
    const db::Skill* mStanceSkill[2];  // +0x1520
    atn::EfpFile mBs007aEfp;        // +0x1528, ef_bs007a
    atn::EfpFile mBu047aEfp;        // +0x1534
    EnemyQuarkSecond* mSecond;      // +0x1540, enemy with the script id "SecondScriptId"
    EventFlag mFullGuardActNotifyFlag;    // +0x1544
    EventFlag mFullGuardHitNotifyFlag;    // +0x154C
    EventFlag mFullGuardBreakNotifyFlag;  // +0x1554
    EventFlag mPowerHitActNotifyFlag;     // +0x155C
    EventFlag mPowerHitHitNotifyFlag;     // +0x1564
    atn::MindowsScopePtr mMindows;  // +0x156C, destroyed at 0x80338824
    int mDebugDisp;                 // +0x1570, debug label "DebugDisp"
    int mDebugLog;                  // +0x1574, debug label "DebugLog"
    int mAfterWarpAction;           // +0x1578, action mode after the warp
    int mCameraActive;              // +0x157C, the camera looks at this enemy
    CharaTask* mManamia;            // +0x1580, player with the script id "Manamia"
    // +0x1584: tail padding or an unused member
};

#endif  // ENEMYQUARKFIRST_H
