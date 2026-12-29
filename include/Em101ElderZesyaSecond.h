#pragma once
#ifndef EM101ELDERZESYASECOND_H
#define EM101ELDERZESYASECOND_H

#include "EnemyTask.h"
#include "GameScene.h"
#include "atn/ColliSphere.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"
#include "std/vector.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x15E8 (operator new before 0x805A6000). Constructor 0x8025A060, destructor 0x8025A4A4, vtable 0x807847E0.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em101ElderZesyaSecond : public EnemyTask {
public:
    // Values of mActionMode from 7 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_CHANT = 7, ACTION_MODE_THUNDER = 8, ACTION_MODE_BARRIER = 9, ACTION_MODE_WARP = 10,
        ACTION_MODE_APPEAR = 11
    };

    Em101ElderZesyaSecond(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em101ElderZesyaSecond();                     // slot 0  0x8025A4A4
    virtual bool Query();                                 // slot 1  0x8025A67C
    virtual void Execute();                               // slot 2  0x8025ACA0
    virtual void Draw();                                  // slot 3  0x8025B5D4
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x8025B5D8
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x8025B7DC
    // slot 17 0x8025C92C
    virtual int GetMagicGuardType(CharaTask* attacker, const db::Skill* skill,
                                  const atn::Vector3& position, const atn::Vector3& direction) const;

    // Methods, by address. The names are descriptive.
    void UpdateMove();  // 0x8025B9EC, name descriptive: moves the character
    // The four are inlined in Execute (0x8025ACA0): the order of the stack slots shows them. The names are descriptive.
    atn::Color GetBarrierColor() const;
    void PlayBarrierEfp();
    void ControlBarrier();        // ACTION_MODE_BARRIER
    void UpdateMagicFlag();       // local flag 236: the magic began
    void UpdateChant();           // 0x8025BD1C, name descriptive: ACTION_MODE_CHANT: chants a skill
    void UpdateThunder();         // 0x8025BF58, name descriptive: ACTION_MODE_THUNDER: thunder at the target
    void StartSkillChant(int index);   // 0x8025C29C, name descriptive: starts ACTION_MODE_CHANT
    void AppearAtOtherPoint();    // 0x8025C460, name descriptive: appears at another point
    void StartBarrierBreak();     // 0x8025C624, name descriptive
    // 0x8025C7A8, name descriptive: one of the three points farthest away
    int SelectFarPoint(atn::Vector3& position, float& angle);

    atn::LH_Binary mParamFile;                       // +0x14B0, constructed at 0x8025A098
    int mWarpCount;                                  // +0x14B8, "warp_count"
    float mWarpCountDist;                            // +0x14BC, "warp_count_dist"
    std::vector<const gs::WarpPoint*> mWarpPoint;  // +0x14C0, "warp_point"
    const gs::WarpPoint* mCenterWarpPoint;        // +0x14CC, "center_warp_point"
    CharaTask* mTarget;                              // +0x14D0
    int mUnk14D4;                                    // +0x14D4, step of the action, only cleared
    int mActionTimer;                                // +0x14D8, frames since the start of the action
    int mBarrierReady;                               // +0x14DC, 1 when the barrier may start
    int mSkillIndex;                                 // +0x14E0, index in mSkillIds
    atn::Vector3 mThunderPosition;                   // +0x14E4
    atn::Vector3 mRiseStartPosition;                 // +0x14F0, position at the start of ACTION_MODE_CHANT
    int mSkillIds[2];                                // +0x14FC, thunder and damage circle; the name is descriptive
    int mNearPlayerCount;                            // +0x1504, warps at mWarpCount
    atn::Vector3 mWarpPosition;                      // +0x1508, position to appear at
    float mWarpRotationY;                            // +0x1514, rotation to appear with
    atn::EfpFile mCm00200Efp;                        // +0x1518, cm002_00
    atn::EfpFile mSk026aEfp;                         // +0x1524, ef_sk026a
    atn::EfpFile mBs007aEfp;                         // +0x1530, ef_bs007a
    atn::EfpFile mBs066eEfp;                         // +0x153C, ef_bs066e
    atn::EfpFile mUnk1548;                           // +0x1548, never loaded, never used
    int mBarrierActive;                              // +0x1554, 1 while the barrier is active
    int mUnk1558;                                    // +0x1558, 0x8025AFF0, only cleared
    atn::EfpFile mBs067aEfp;                         // +0x155C, ef_bs067a
    atn::EfpFile mBs067bEfp;                         // +0x1568, ef_bs067b
    atn::EfpFile mUi002bEfp;                         // +0x1574, ef_ui002b
    atn::ColliSphere mBarrierSphere;                 // +0x1580, around the barrier
    int mFirstBarrierHit;                            // +0x15CC, 1 until the barrier stops an attack
    int mFirstBarrierBreak;                          // +0x15D0, 1 until the barrier breaks
    int mBarrierType;                                // +0x15D4, color of the barrier
    int mDamagedCount;                               // +0x15D8, hits taken
    int mBarrierBreakCount;                          // +0x15DC, how often the barrier broke
    atn::MindowsScopePtr mMindows;                   // +0x15E0, destroyed at 0x8025A4EC
    int mUnk15E4;                                    // +0x15E4, 0x8025A180, only set by the constructor

private:
    // Inlined at every use; the names are descriptive.
    void ResetAction();
    int CountNearPlayers(const atn::Vector3& position, float range) const;
};

#endif  // EM101ELDERZESYASECOND_H
