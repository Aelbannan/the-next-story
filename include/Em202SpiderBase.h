#pragma once
#ifndef EM202SPIDERBASE_H
#define EM202SPIDERBASE_H

#include "EnemyTask.h"
#include "GameScene.h"
#include "atn/Color.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/SoundHandle.h"
#include "atn/Vector3.h"
#include "std/vector.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x15E0 (operator new before 0x805A54D4). Constructor 0x80282AE8, destructor 0x80282EA4, vtable 0x80785670.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em202SpiderBase : public EnemyTask {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_WAIT = 6, ACTION_MODE_TACKLE = 7, ACTION_MODE_NEEDLE = 8, ACTION_MODE_TURN = 9,
        ACTION_MODE_APPROACH = 10, ACTION_MODE_KEEP_DISTANCE = 11, ACTION_MODE_ESCAPE = 12, ACTION_MODE_JUMP = 13,
        ACTION_MODE_GUARDED = 14, ACTION_MODE_STUN = 15
    };

    Em202SpiderBase(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em202SpiderBase();                           // slot 0  0x80282EA4
    virtual bool Query();                                 // slot 1  0x80283004
    virtual void Execute();                               // slot 2  0x802837F4
    virtual void Draw();                                  // slot 3  0x80283D60
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x80283FD4
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x8028429C
    virtual void StartGuarded(int noPush);                // slot 29 0x802846F8
    virtual void StartAppear(const atn::Vector3& position, const atn::Vector3& offset);  // slot 30 0x802844E0
    virtual void ControlDead();                           // slot 57 0x80286B78

    void UpdateMove();                              // 0x802847CC, name descriptive: moves the spider
    void SelectAction();                            // 0x80284CC8, name descriptive: chooses the next action
    void UpdateNeedle();                            // 0x80285064, name descriptive: ACTION_MODE_NEEDLE
    void UpdateTurn();                              // 0x802857B4, name descriptive: ACTION_MODE_TURN
    void UpdateApproach();                          // 0x80285B7C, name descriptive: ACTION_MODE_APPROACH
    void UpdateKeepDistance();                      // 0x80285FA0, name descriptive: ACTION_MODE_KEEP_DISTANCE
    void UpdateEscape();                            // 0x802868A0, name descriptive: ACTION_MODE_ESCAPE
    void StartTackle(CharaTask* target);            // 0x80286CB0, name descriptive: starts ACTION_MODE_TACKLE
    void StartNeedle(CharaTask* target);            // 0x8028702C, name descriptive: starts ACTION_MODE_NEEDLE
    // 0x80287400, name descriptive: starts ACTION_MODE_TURN unless the target is in front; returns whether
    int StartTurn(CharaTask* target, int mode);
    void StartDeath();                              // 0x80287788, name descriptive: starts ACTION_MODE_DEAD
    void StartEscape(CharaTask* target);            // 0x802878EC, name descriptive: starts ACTION_MODE_ESCAPE

    // Always inlined; the names are descriptive.
    int GetNeedleWaitFrame() const;
    int GetTackleWaitFrame() const;
    float GetTackleDistance() const;
    void ResetAction();
    void StartWait();
    void StartApproach();
    void StartKeepDistance();
    void UpdateJump();
    void StartStun();
    void StartJump(const atn::Vector3& position, const atn::Vector3& offset);

    // The members with a label are read from the parameter file under that name.
    int mActionTimer;                     // +0x14B0, frames in the current action
    int mUnk14B4;                         // +0x14B4, 0x80282B24, only set by the constructor
    char mMoveSE[0x20];                   // +0x14B8, label "MoveSE"
    atn::SoundHandle mUnk14D8;            // +0x14D8, constructed at 0x80282B28, never used
    atn::EfpFile mUc007Efp;               // +0x14DC, ef_uc007
    int mNeedleChargeTime;                // +0x14E8, label "NeedleChargeTime"
    int mNeedleChargeTime2;               // +0x14EC, label "NeedleChargeTime2"
    float mNeedleDist;                    // +0x14F0, label "NeedleDist"
    const db::Skill* mNeedle;             // +0x14F4, label "NeedleID"
    float mNeedleTheta;                   // +0x14F8, label "NeedleTheta"
    char mNeedleChargeSE[0x20];           // +0x14FC, label "NeedleChargeSE"
    atn::SoundHandle mNeedleChargeSound;  // +0x151C
    atn::EfpFile mSk002dEfp;              // +0x1520, ef_sk002d, effect of the needle charge
    float mAttackDist;                    // +0x152C, label "AttackDist"
    const db::Skill* mTackle;             // +0x1530, label "TackleID"
    float mGuardTheta;                    // +0x1534, label "GuardTheta"
    int mAfterTurnAction;                 // +0x1538
    int mTurnProgress;                    // +0x153C
    float mTurnStartRotation;             // +0x1540, rotation at the start of the turn
    float mTurnEndRotation;               // +0x1544, rotation at the end of the turn
    atn::Vector3 mAppearSpeed;            // +0x1548, speed of the jump of StartAppear
    int mDamagedCount;                    // +0x1554, hits taken since the last escape
    int mEscapeCount;                     // +0x1558, label "EscapeCount"
    float mEscapeSpeed;                   // +0x155C, label "EscapeSpeed"
    const gs::WarpPoint* mEscapePoint;           // +0x1560
    atn::Vector3 mEscapePosition;                   // +0x1564
    std::vector<const gs::WarpPoint*> mBasePoints;  // +0x1570, label "BasePoints"
    // Bits of mEnableActions, names from the words of the csv file (0x80745190 and the following).
    enum { ENABLE_MOVE = 1, ENABLE_NORMAL_ATTACK = 2, ENABLE_NEEDLE = 4 };
    int mEnableActions;              // +0x157C, allowed actions: 1 "Move", 2 "NormalAttack", 4 "Needle"
    CharaTask* mTarget;              // +0x1580, target of the current action
    CharaTask* mLastActionTarget;    // +0x1584, target when the last action started
    CharaTask* mTurnTarget;          // +0x1588
    int mActionState;                // +0x158C, state of the current action
    int mTimer;                      // +0x1590
    int mNeedleTimer;                // +0x1594, frames until the next needle
    int mNeedleChargeFrame;          // +0x1598, frames of the needle charge
    int mAppearJumpTime;             // +0x159C, frames of the jump of StartAppear
    float mUnk15A0;                  // +0x15A0, 0x80282BBC, only set by the constructor
    atn::EfpFile mUc001Efp;          // +0x15A4, ef_uc001, effect of the death
    atn::EfpFile mSc00301bEfp;       // +0x15B0, ef_sc003_01b
    atn::LH_Binary mParamFile;       // +0x15BC, parameter file
    atn::Color mBodyColor;           // +0x15C4
    atn::MindowsScopePtr mMindows;   // +0x15D4, destroyed at 0x80282EEC
    int mDebugDisp;                  // +0x15D8, debug label "DebugDisp"
    // +0x15DC: tail padding or an unused member
};

// Color of the body while the guard is disabled; the name is descriptive.
extern const atn::Color gGuardOffColor;

#endif  // EM202SPIDERBASE_H
