#pragma once
#ifndef EM202SPIDER_H
#define EM202SPIDER_H

#include "EnemyTask.h"
#include "GameScene.h"
#include "atn/Color.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/SoundHandle.h"
#include "std/vector.h"

class PlayerTask;

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x15B0 (operator new before 0x805A54A0). Constructor 0x8027C990, destructor 0x8027CD9C, vtable 0x80785500.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em202Spider : public EnemyTask {
public:
    // Values of mNeedleState. Names descriptive.
    enum { NEEDLE_START = 0, NEEDLE_CHARGE = 1, NEEDLE_SHOOT = 2 };
    // Values of mStartState. Names from the texts of the parameter "start_state".
    enum { START_STATE_1ST = 0, START_STATE_2ND = 1 };
    // Values of mActionMode from 1 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_CROW = 1, ACTION_MODE_JUMP_ATTACK = 2, ACTION_MODE_TACKLE = 3, ACTION_MODE_JUMP = 4,
        ACTION_MODE_NEEDLE = 5, ACTION_MODE_RUN = 6, ACTION_MODE_RUN_TO_NEEDLE_POINT = 7, ACTION_MODE_RUN_AWAY = 8,
        ACTION_MODE_TURN = 9, ACTION_MODE_DEATH = 10, ACTION_MODE_GUARDED = 11, ACTION_MODE_STUN = 12
    };

    Em202Spider(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em202Spider();                         // slot 0  0x8027CD9C
    virtual bool Query();                           // slot 1  0x8027CF28
    virtual void Execute();                         // slot 2  0x8027D838
    virtual void Draw();                            // slot 3  0x8027E19C
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13 0x8027E410
    virtual void DamagedSub(AttackInfo& info);      // slot 14 0x8027E678
    virtual void UpdateDamageSphere();              // slot 19 0x8027E8EC
    virtual void StartGuarded(int noPush);          // slot 29 0x8027EA84
    virtual void ControlDead();                     // slot 57 0x80280EF8

    void UpdateMove();                     // 0x8027EB14, name descriptive: moves
    void SelectAction();                   // 0x8027F504, name descriptive: chooses the next action
    // 0x8027F69C, name descriptive: sound and smoke where a leg goes through a wall
    void UpdateWallEffect();
    void UpdateJump();                     // 0x8027F8A8, name descriptive: ACTION_MODE_JUMP: jumps up
    void UpdateNeedle();                   // 0x8027FA7C, name descriptive: ACTION_MODE_NEEDLE: needle attack
    void UpdateRun();                      // 0x80280184, name descriptive: ACTION_MODE_RUN: runs
    void UpdateTurn();                     // 0x802805C8, name descriptive: ACTION_MODE_TURN: turns
    void StartCrow(CharaTask* target);     // 0x80281054, name descriptive: starts ACTION_MODE_CROW
    void StartTackle(CharaTask* target);   // 0x80281344, name descriptive: starts ACTION_MODE_TACKLE
    void StartJump(CharaTask* target, int next);  // 0x80281634, name descriptive: starts ACTION_MODE_JUMP
    void StartNeedle(CharaTask* target);   // 0x80281924, name descriptive: starts ACTION_MODE_NEEDLE
    // 0x80281ED8, name descriptive: starts ACTION_MODE_RUN_TO_NEEDLE_POINT: runs to the first needle point
    void StartRunToNeedlePoint();
    // 0x80281F88, name descriptive: starts ACTION_MODE_RUN_AWAY: runs away along the outer points
    void StartRunAway();
    // 0x802826A0, name descriptive: starts ACTION_MODE_TURN if the target is not in front
    int StartTurn(CharaTask* target, int next);
    void StartDeath();  // 0x802829DC, name descriptive: starts ACTION_MODE_DEATH: dies

    atn::LH_Binary mParamFile;       // +0x14B0, constructed at 0x8027C9C8
    int m1stNeedlePoint;             // +0x14B8, 0x8027CB08, id of the "1st_needle_point"
    int mTacklePoint;                // +0x14BC, 0x8027CB0C, id of the "tackle_point"
    std::vector<const gs::WarpPoint*> mNeedlePoint;  // +0x14C0, "needle_point" in the file (0x8027D26C)
    std::vector<const gs::WarpPoint*> mOuterPoint;  // +0x14CC, "outer_point" in the file (0x8027D514)
    int mActionTimer;                // +0x14D8, 0x8027CA08
    float mStopDistance;             // +0x14DC, 0x8027CA0C
    float mOrgCollisionRadius;       // +0x14E0, 0x8027D7F0: value before Query changed it; set back every frame
    int mStartState;                 // +0x14E4, 0x8027CA10, "start_state", START_STATE_
    int mMustJump;                   // +0x14E8, 0x8027CA14: ends the first state
    CharaTask* mTarget;              // +0x14EC, 0x8027CA18
    int mRunPointIndex;              // +0x14F0, 0x8027CA1C
    int mRunPoints[2];               // +0x14F4, ids of the points to run to, indexed by mRunPointIndex (0x8027DE24)
    int mDamageSum;                  // +0x14FC, 0x8027CA20
    int mMustRunAway;                // +0x1500, 0x8027CA24: hit by magic in the second state
    int mRunPointId;                 // +0x1504, 0x8027CA28
    const db::Skill* mCrowSkill;     // +0x1508, 0x8027CA2C, "CrowSkillID"
    const db::Skill* mJumpAttackSkill;  // +0x150C, 0x8027CA30, "JumpAttackSkillID"
    const db::Skill* mTackleSkill;        // +0x1510, 0x8027CA34, "TackleSkillID"
    const db::Skill* mDashSkill;          // +0x1514, 0x8027CA38, "DashSkillID"
    const db::Skill* mNeedleSkill;        // +0x1518, 0x8027CA3C, "NeedleSkillID"
    int mIsRunning;                       // +0x151C, 0x8027CA40
    int mStepTimer;                       // +0x1520, 0x8027CA44: frames of the current step of the jump or the needle;
                                          // -1 before the jump
    int mAttackCount;                     // +0x1524, 0x8027CA48
    int mActionAfterJump;                 // +0x1528, 0x8027CA4C
    int mNeedleCount;                     // +0x152C, 0x8027CA50
    int mNeedleState;                     // +0x1530, 0x8027FAEC
    int mNeedleChargeTime;                // +0x1534, 0x8027CA54, "NeedleChargeTime"
    int mAfterTurnAction;                 // +0x1538, 0x8027CA58
    float mTurnAngle;                     // +0x153C, 0x8027CA5C
    CharaTask* mTurnTarget;               // +0x1540, 0x80282948
    int mTackleCount;                     // +0x1544, 0x8027CA60
    int mWallEffectTimer;                 // +0x1548, 0x8027CA64
    int mPlayUc019Efp;                    // +0x154C, 0x8027CA68: played in the first frame of the battle
    atn::EfpFile mUc019Efp;               // +0x1550, constructed at 0x8027CA6C
    atn::EffFile mSk002bEff;              // +0x155C, constructed at 0x8027CA74
    atn::EfpFile mUc001Efp;               // +0x1568, constructed at 0x8027CA7C
    atn::EfpFile mSk002dEfp;              // +0x1574, constructed at 0x8027CA84
    atn::EfpFile mUc007Efp;               // +0x1580, constructed at 0x8027CA8C
    atn::EfpFile mSc00301bEfp;            // +0x158C, constructed at 0x8027CA94
    atn::Color mBodyColor;                // +0x1598, 0x8027CAA0
    atn::SoundHandle mNeedleChargeSound;  // +0x15A8, constructed at 0x8027CAB0
    // +0x15AC: tail padding or an unused member

private:
    // Inlined; the names are descriptive.
    inline void ResetAction();
    inline void StopEffects();
    inline void StartWait();
    inline void StartStun();
    inline PlayerTask* GetNearestPlayer() const;
    inline void RunToNeedlePoint();
    inline void RunAway();
    inline void StartRun(int pointId);
    inline void StartRun(CharaTask* target);
};

#endif  // EM202SPIDER_H
