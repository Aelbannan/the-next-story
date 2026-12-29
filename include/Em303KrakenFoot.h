#pragma once
#ifndef EM303KRAKENFOOT_H
#define EM303KRAKENFOOT_H

#include "EnemyTask.h"
#include "GameScene.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"

class Em302Kraken;
class PlayerTask;

namespace gs {
struct NpcSetPoint;
}

// One foot of the kraken. sizeof 0x1510 (operator new before 0x805A5AB8). Constructor 0x802E211C, destructor
// 0x802E2270, vtable 0x80787160.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em303KrakenFoot : public EnemyTask {
public:
    // Values of mActionMode from 7 on. SWING to WAIT from the words of the table sFootActionNames in Em302Kraken.cpp,
    // the others descriptive.
    enum {
        ACTION_MODE_APPEAR = 7, ACTION_MODE_CATCH = 8, ACTION_MODE_CATCH_MISS = 9, ACTION_MODE_HOLD_END = 10,
        ACTION_MODE_HOLD = 11, ACTION_MODE_SWING = 12, ACTION_MODE_POUND = 13, ACTION_MODE_STICK = 14,
        ACTION_MODE_WAIT = 15, ACTION_MODE_STAGGER = 16
    };

    Em303KrakenFoot(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em303KrakenFoot();                     // slot 0  0x802E2270
    virtual bool Query();                           // slot 1  0x802E2470
    virtual void Execute();                         // slot 2  0x802E289C
    virtual void Draw();                            // slot 3  0x802E2E84
    virtual void ControlMotion();                   // slot 7  0x802E5970
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13 0x802E2E88
    virtual void DamagedSub(AttackInfo& info);      // slot 14 0x802E2F24
    virtual void UpdateDamageSphere();              // slot 19 0x802E315C
    virtual void ControlDead();                     // slot 57 0x802E58C8

    // The names are descriptive.
    // 0x802E2328, name descriptive: is it dead or not taking part in an attack of the kraken
    bool IsNotAttacking() const;
    // 0x802E2360, name descriptive: shake of the camera, by the distance to the player
    float GetCameraShake();
    void SetKraken(Em302Kraken* kraken);    // 0x802E2468, name descriptive: stores mKraken
    void ReadParameter(const char* str, unsigned int len);  // 0x802E2640, name descriptive: reads the csv file
    void SelectTarget();                    // 0x802E3604, name descriptive
    void UpdateMove();                      // 0x802E37DC, name descriptive: moves
    void SelectAction();                    // 0x802E3B24, name descriptive: selects the next action
    void AppearAtBasePoint();               // 0x802E3D60, name descriptive
    void StartCatch(CharaTask* target);     // 0x802E3E38, name descriptive: starts to catch the target
    void UpdateCatch();                     // 0x802E3EE8, name descriptive: catches the target
    void UpdateCarryTarget();               // 0x802E470C, name descriptive: brings the target to the kraken
    void StartSwing();                      // 0x802E4D6C, name descriptive: starts ACTION_MODE_SWING
    void StartPound();                      // 0x802E500C, name descriptive: starts ACTION_MODE_POUND
    void StartStick();                      // 0x802E52AC, name descriptive: starts ACTION_MODE_STICK
    void StartWaitTime(int time);           // 0x802E554C, name descriptive
    void StartDeath(int type);              // 0x802E55B0, name descriptive: dies

    // Inlined in the game; the names are descriptive.
    void ResetAction();
    void ChangeActionMode(int mode);
    void StartMotion(int motionNo, float blend, int loop, int force);
    void StartStagger();
    void StartHoldEnd();
    void ReleaseTarget();
    void MoveCollision();
    PlayerTask* GetNearestPlayer();
    bool CanCatch(CharaTask* target);

    atn::LH_Binary mParamFile;          // +0x14B0, constructed at 0x802E215C
    int mUnk14B8;                       // +0x14B8, 0x802E2180, only cleared
    int mActionTimer;                   // +0x14BC, 0x802E2184, frames in this mode
    int mActionState;                   // +0x14C0, 0x802E2188, step of an attack that the kraken orders (SelectAction)
    int mOrderedActionMode;             // +0x14C4, 0x802E3BA8, mode that the kraken orders
    float mYOffset;                     // +0x14C8, "YOffset" in the csv file
    CharaTask* mTarget;                 // +0x14CC, 0x802E2190
    CharaTask* mCaughtChara;            // +0x14D0, 0x802E2194, caught character
    atn::Matrix3x4* mCatchPointMatrix;  // +0x14D4, 0x802E25EC, matrix of "catch_point"
    const db::Skill* mSwingSkill;       // +0x14D8, "SwingSkillId"
    const db::Skill* mPoundSkill;       // +0x14DC, "PoundSkillId"
    int mHoldDamageInterval;            // +0x14E0, "HoldDamageInterval"
    float mCatchDistance;               // +0x14E4, "CatchDistance"
    const gs::WarpPoint* mBasePoint;  // +0x14E8, "BasePoint"
    int mStayTime;                  // +0x14EC, 0x802E21AC: frames of ACTION_MODE_WAIT
    int mCatchNotifyFlagKind;       // +0x14F0, "CatchNotifyFlag": 1 for a global flag, 0 for a local flag
    int mCatchNotifyFlag;           // +0x14F4, number of the flag
    atn::EfpFile mBd006Efp;         // +0x14F8, constructed at 0x802E21B8
    Em302Kraken* mKraken;           // +0x1504, stored by Em303KrakenFoot::SetKraken
    atn::MindowsScopePtr mMindows;  // +0x1508, destroyed at 0x802E22B8
    int mDebugDisp;                 // +0x150C, debug label "DebugDisp"
};

#endif  // EM303KRAKENFOOT_H
