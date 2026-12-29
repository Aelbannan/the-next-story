#pragma once
#ifndef EM209SMALLGOLEM_H
#define EM209SMALLGOLEM_H

#include "EnemyTask.h"
#include "atn/Color.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1558 (operator new before 0x805A5EC8). Constructor 0x802CCFD8, destructor 0x802CD2E4, vtable 0x80786B18.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em209SmallGolem : public EnemyTask {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_NEEDLE = 6, ACTION_MODE_REVIVE = 7, ACTION_MODE_NORMAL_ATTACK = 8, ACTION_MODE_APPEAR = 9,
        ACTION_MODE_APPEAR_END = 10
    };

    Em209SmallGolem(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em209SmallGolem();                           // slot 0  0x802CD2E4
    virtual bool Query();                                 // slot 1  0x802CD3BC
    virtual void Execute();                               // slot 2  0x802CD73C
    virtual void Draw();                                  // slot 3  0x802CE42C
    // slot 5 0x802CFE78
    virtual int CalcMatrixStackCallbackSub(atn::Matrix3x4* matrix,
                                           const atn::NodeChunk& node, const atn::ModelNodeCallbackContext& context);
    virtual void UpdateCollision();                       // slot 6  0x802CEF60
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x802CE430
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x802CE504
    virtual void InitDamageSphere();                      // slot 18 0x802CE8EC
    virtual void UpdateDamageSphere();                    // slot 19 0x802CED80
    virtual void StartAppear(const atn::Vector3& position, const atn::Vector3& offset);  // slot 30 0x802CEDFC
    virtual void StartAppearEnd(int motionNo, float frame);  // slot 31 0x802CEF0C
    virtual void PlayModelEfp();                          // slot 36 0x802CE638
    virtual void StopModelEfp(unsigned int stop);         // slot 37 0x802CE808
    virtual void ControlDead();                           // slot 57 0x802CF9AC, called by ACTION_MODE_DEAD

    void UpdateMove();   // 0x802CF054, name descriptive: moves
    void SelectAttack();  // 0x802CF3AC, name descriptive: chooses the next attack
    void UpdateGetUp();  // 0x802CF728, name descriptive: ACTION_MODE_REVIVE: gets up again
    // 0x802CFAE4, name descriptive: clears the counters and takes a new hit id; every action starts with it
    void ResetCounter();
    void StartNeedle();  // 0x802CFB24, name descriptive: starts ACTION_MODE_NEEDLE

    // Inlined everywhere; the names are descriptive.
    void StartMotion(int motionNo, int loop) {
        mModel.SetActiveSetNum(1);
        mModel.SetMotionWeight(0, 1.0f);
        mModel.SetMotionSpeed(0, 1.0f);
        mModel.SetMotion(0, motionNo, 0.0f, loop, 0, 0.1f, 1);
    }
    void StartWait();                    // ACTION_MODE_NORMAL
    void StartRevive(CharaTask* chara);  // ACTION_MODE_REVIVE
    // ACTION_MODE_DEAD, inlined in Em209SmallGolem::DamagedSub and in Em209BigGolem (0x802CCC24).
    void StartDead() {
        ResetCounter();
        ClearConditionEffect();
        ClearBufferedSkills();
        ClearAiAction(0, 1, 1, 1);
        ClearChant();
        mActionMode = ACTION_MODE_DEAD;
        SetControlMode(CONTROL_MODE_ACTION);
        StartMotion(MOTION_ID::CH_DDA00A, 0);
        mVelocity = atn::constant::VEC3_ZERO;
        mDeadTime = 30;
        StopModelEfp(1);
    }
    void StartAttack();                  // ACTION_MODE_NORMAL_ATTACK
    void Appear(const atn::Vector3& position, const atn::Vector3& offset);  // ACTION_MODE_APPEAR
    void ControlNeedle();                // ACTION_MODE_NEEDLE
    void ControlAppear();                // ACTION_MODE_APPEAR

    atn::LH_Binary mParamFile;      // +0x14B0, constructed at 0x802CD014
    CharaTask* mTarget;             // +0x14B8, 0x802CD01C
    int mUnk14BC;                   // +0x14BC, cleared with mActionTimer, never read
    int mActionTimer;               // +0x14C0, frames since the start of the action
    int mUnk14C4;                   // +0x14C4, 0x802CD02C, only set by the constructor
    int mHeadTurned;                // +0x14C8, 1: the head is turned (0x802CFE90); nothing sets it
    atn::Vector3 mNeedleDirection;  // +0x14CC
    atn::Vector3 mNeedleGoal;       // +0x14D8, position the needle flies to
    atn::Vector3 mAppearStart;      // +0x14E4, start of the appearance
    atn::Vector3 mAppearEnd;        // +0x14F0, end of the appearance
    atn::Color mStoneColor;         // +0x14FC, debug label "StoneColor"
    int mAIType;                    // +0x150C, "AIType" of the parameter file; 1 does not walk
    int mAttackSkill;               // +0x1510, "AttackSkill" of the parameter file
    int mNeedleSkill;               // +0x1514, "NeedleSkill"
    float mAttackDistance;          // +0x1518, "AttackDistance"
    float mNeedleDistance;          // +0x151C, "NeedleDistance"
    int mAttackInterval;            // +0x1520, "AttackInterval"
    int mNeedleInterval;            // +0x1524, "NeedleInterval"
    atn::EfpFile mUc058Efp;         // +0x1528, constructed at 0x802CD098
    atn::EfpFile mUc051aEfp;        // +0x1534, constructed at 0x802CD0A0
    CharaParam* mDefaultParam;      // +0x1540, mParam at the start (0x802CD4A8)
    CharaParam* mFriendsParam;           // +0x1544, "FriendsParam", used when a player wakes it up
    bool mCanRevive;                // +0x1548, can be woken up; the opposite of "NoneRevive"
    bool mEnemyReboot;              // +0x1549, "enemy_reboot" in the user data of the point
    CharaTask* mWakeUpPlayer;       // +0x154C, player that wakes it up, 0 if nobody does
    atn::MindowsScopePtr mMindows;  // +0x1550, constructed at 0x802CD0BC
    int mDebugDisp;                 // +0x1554, debug label "DebugDisp"
};

#endif  // EM209SMALLGOLEM_H
