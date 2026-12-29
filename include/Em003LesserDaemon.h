#pragma once
#ifndef EM003LESSERDAEMON_H
#define EM003LESSERDAEMON_H

#include "EnemyTask.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/ModelBase.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x16F0 (operator new before 0x805A5980). Constructor 0x8024A650, destructor 0x8024AB20, vtable 0x80784210.
// Members that have a key in db_em003_*.csv or in the debug menu are named after it.
//
// mActionMode: 0 waits, 1 attack, 2 dead, 6 dash, 7 homing laser, 8 penetrate laser, 9 sets up the barrier,
// 10 walks to mMoveGoal (StartFarDash replaces it at once), 12 a child that was hit and runs to its target.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em003LesserDaemon : public EnemyTask {
public:
    // More values of mNextActionMode and mAfterNextActionMode, which else are those of mActionMode. Names descriptive,
    // from what each value does.
    enum {
        NEXT_ACTION_FIRST_DASH = 11,  // after the barrier
        NEXT_ACTION_DASH_AWAY = 13    // to the farthest point
    };
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_DASH = 6, ACTION_MODE_HOMING_LASER = 7, ACTION_MODE_PENETRATE_LASER = 8, ACTION_MODE_BARRIER = 9,
        ACTION_MODE_APPROACH = 10, ACTION_MODE_CHILD_DAMAGED = 12
    };

    Em003LesserDaemon(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em003LesserDaemon();                   // slot 0  0x8024AB20
    virtual bool Query();                           // slot 1  0x8024AD30
    virtual void Execute();                         // slot 2  0x8024B4F0
    virtual void Draw();                            // slot 3  0x8024C468
    virtual void ControlMotion();                   // slot 7  0x8024CD24
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13 0x8024C46C
    virtual void DamagedSub(AttackInfo& info);      // slot 14 0x8024CC78
    virtual void StartBombDead();                   // slot 32 0x8024BE90
    virtual void ControlDead();                     // slot 57 0x8024E690

    void UpdateGlowColor();       // 0x8024BE94, name descriptive: colors of the materials that glow
    void SelectAction();          // 0x8024D120, name descriptive: decides what to do next
    void StartSelectedAction();   // 0x8024E1C0, name descriptive: carries out mNextActionMode
    void UpdateDash();            // 0x8024E7E4, name descriptive
    void UpdateHomingLaser();     // 0x8024ED68, name descriptive
    void UpdatePenetrateLaser();  // 0x8024F1DC, name descriptive
    // 0x8024F9B8, name descriptive: looks for a free place in front of the target for the dash
    bool FindDashPosition();
    void StartDeath();            // 0x8024FCDC, name descriptive: starts to die
    void StartChildDeath(int explode);  // 0x8024FE18, name descriptive: a child disappears
    void StartBarrier();          // 0x8024FFE8, name descriptive: sets up the barrier and lets the children appear
    void StartFarDash();          // 0x802506AC, name descriptive: dashes to the point farthest from the target
    int CountEnemiesInRange(float distance);  // 0x80250884, name descriptive: number of enemies within a distance

    void InitMindows();  // removed by the linker, see the source

    // Inlined, the names are descriptive.
    bool IsAngry() const { return mBarrierHitsLeft == 0; }
    void SetAction(int mode);
    void StartWait();
    void TurnTo(const atn::Vector3& position);
    void StartAttack();
    void StartDash();
    void StartHomingLaser();
    void StartPenetrateLaser();
    void StartDashToFarthestPoint();
    void ClearEnemyHate();
    void UpdateAttack();
    void UpdateBarrier();
    void UpdateApproach();
    void UpdateChildDamaged();
    int GetFarthestPoint();
    int GetNearestPoint();
    void ThrowPenetrateLaser(const atn::Vector3& position, const atn::Vector3& target, int count);

    CharaTask* mTarget;                            // +0x14B0
    int mTargetChanged;                            // +0x14B4, 1 in the frame in which the target changes
    int mActionState;                              // +0x14B8, step of the action
    int mActionTimer;                              // +0x14BC, frames since the action started
    int mPhase;                                    // +0x14C0, 0 to 5; the even ones set up the barrier
    int mAttackNum;                                // +0x14C4, attacks since the last dash
    const db::Skill* mNormalAttack;                // +0x14C8
    const db::Skill* mDashAttack;                  // +0x14CC
    const db::Skill* mHomingLaser;                 // +0x14D0
    const db::Skill* mPenetrateLaser;              // +0x14D4
    const db::Skill* mDeadExplodeSkill;            // +0x14D8
    CharaTask* mNextTarget;                        // +0x14DC, attacker that becomes the target
    int mUnk14E0;                                  // +0x14E0, 0x8024D1E8, never read
    CharaTask* mLastAttackChara;                   // +0x14E4, last attacker
    int mCounterActionMode;                        // +0x14E8, value for mNextActionMode against it
    atn::EfpFile mCm007Efp;                        // +0x14EC, constructed at 0x8024A6B0
    atn::EfpFile mSk047aEfp;                       // +0x14F8, constructed at 0x8024A6B8
    atn::EfpFile mSk047bEfp;                       // +0x1504, constructed at 0x8024A6C0
    atn::EfpFile mSk047dEfp;                       // +0x1510, constructed at 0x8024A6C8
    atn::EfpFile mSk047eEfp;                       // +0x151C, constructed at 0x8024A6D0
    atn::EffFile mBu040h01Eff;                     // +0x1528, constructed at 0x8024A6D8
    atn::EffFile mBu040g01Eff;                     // +0x1534, constructed at 0x8024A6E0
    atn::EfpFile mSk047fEfp;                       // +0x1540, constructed at 0x8024A6E8
    atn::EfpFile mSk045aEfp;                       // +0x154C, constructed at 0x8024A6F0
    atn::EfpFile mSk046aEfp;                       // +0x1558, constructed at 0x8024A6F8
    atn::EfpFile mSk040Efp;                        // +0x1564, constructed at 0x8024A700
    atn::EfpFile mSk021aEfp;                       // +0x1570, constructed at 0x8024A708
    atn::EfpFile mBs007aEfp;                       // +0x157C, constructed at 0x8024A710
    atn::LH_Binary mParamFile;                     // +0x1588, constructed at 0x8024A71C
    atn::static_vector<atn::Vector3, 8> mWarpPoint;         // +0x1590, 0x8024A80C; capacity up to the next known member
    atn::Vector3 mMoveGoal;                                 // +0x15F4, goal of the dash and of the appearance
    atn::Vector3 mMoveStart;                                // +0x1600, position when the barrier was set up
    float mMoveRate;                                        // +0x160C, part of the way from mMoveStart to mMoveGoal
    atn::Vector3 mFirstDashGoal;                            // +0x1610, goal of the first dash after the appearance
    int mAttackCount;                                       // +0x161C, 0x8024B0F8
    int mEnableBarrier;                                     // +0x1620, 0x8024B04C
    int mBarrierHitsLeft;                                   // +0x1624, hits that the barrier still takes,
                                                            // 0 without a barrier
    int mBarrierHitCount[6];                                // +0x1628, for each phase;
                                                            // the file has one value for two phases
    int mBarrierBreakCount;                                 // +0x1640, barriers that were broken
    float mGlowAngle;                                       // +0x1644, angle of the pulsing glow in degrees
    float mSkinGlow;                                        // +0x1648, glow of the skin, 0.1 to 1
    int mLaserShotsLeft;                                    // +0x164C, shots of the penetrate laser that are left
    int mWarpPointIndex;                                    // +0x1650, index in mWarpPoint or -1
    int mNextActionMode;                                    // +0x1654, ACTION_MODE_ or NEXT_ACTION_ value, or -1
    int mAfterNextActionMode;                               // +0x1658, action after mNextActionMode
    unsigned char mUnk165C[0x4];                            // +0x165C, never used
    float mAttackRange;                                     // +0x1660, 0x8024B0D0
    float mApproachRange;                                   // +0x1664, 0x8024B120
    float mArrowRange;                                      // +0x1668, 0x8024B148
    float mDashRange;                                       // +0x166C, 0x8024B170
    int mNoBarrierTimer;                                    // +0x1670, frames without a barrier
    int mAngryCount[6];                                     // +0x1674, for each phase
    int mWaitCount[6];                                      // +0x168C, for each phase
    int mAngryWaitCount[6];                                 // +0x16A4, for each phase
    int mPiyoBarrierBreak;                                  // +0x16BC, 0x8024B2C8
    float mPlayerHateRatio;                                 // +0x16C0, 0x8024B2F0
    int mEventEndSeen;                                      // +0x16C4, 1 after the flag mEventEndGlobalFlag was seen
    float mWeaponGlow;                                      // +0x16C8, glow of the weapon, 0 to 1
    int mEventEndGlobalFlag;                                // +0x16CC, 0x8024B3C4
    int mBarrierLocalFlag;                                  // +0x16D0, 0x8024B3EC
    int mBarrierBreakFlag;                                  // +0x16D4, 0x8024B414
    atn::static_vector<Em003LesserDaemon*, 2> mChildren;    // +0x16D8, 0x8024B460
    int mIsChild;                                           // +0x16E4, 1 for a child
    atn::MindowsScopePtr mMindows;                          // +0x16E8, destroyed at 0x8024AB68
    int mDebugDisp;                                         // +0x16EC, 0x8024A834, only cleared
};

#endif  // EM003LESSERDAEMON_H
