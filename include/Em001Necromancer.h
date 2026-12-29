#pragma once
#ifndef EM001NECROMANCER_H
#define EM001NECROMANCER_H

#include "EnemyTask.h"
#include "GameScene.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"
#include "std/vector.h"

namespace gs {
struct NpcSetPoint;
}

namespace atn {
class D2A_Task;
}  // namespace atn

// sizeof 0x15C8 (operator new before 0x805A5404). Constructor 0x80244228, destructor 0x802446F0, vtable 0x80783D08.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em001Necromancer : public EnemyTask {
public:
    // Values of mActionMode from 7 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_CHANT = 7,
        ACTION_MODE_MAGIC = 8,
        ACTION_MODE_REINFORCE = 9,
        ACTION_MODE_WARP_OUT = 10,
        ACTION_MODE_WARP_IN = 11,
        ACTION_MODE_RISE = 12,        // rises and turns, then StartWarpOut; never set
        ACTION_MODE_DEFEATED = 13,    // mIsDefeated
        ACTION_MODE_PUSHED_DEAD = 14
    };
    Em001Necromancer(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em001Necromancer();                          // slot 0  0x802446F0
    virtual bool Query();                                 // slot 1  0x80244898
    virtual void Execute();                               // slot 2  0x80245340
    virtual void Draw();                                  // slot 3  0x802458BC
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x80245ADC
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x80245BBC
    virtual int GetAttackedSpecialType(CharaTask* attacker);  // slot 24 0x80246450
    virtual void StartAttackedSpecialType(int type, CharaTask* attacker);  // slot 25 0x80246478
    virtual void ControlDead();                           // slot 57 0x80246508

    void UpdateMove();   // 0x80245F14, name descriptive
    void SelectAction();  // 0x80246244, name descriptive
    void UpdateChant();  // 0x80246594, name descriptive
    void StartSkillAction(int skillNo);  // 0x8024675C, name descriptive
    void StartPushedDead(atn::Vector3 direction);  // 0x80246914, name descriptive
    void StartWarpOut(int unused);  // 0x80246C30, name descriptive
    void StartWarpIn();  // 0x80246E48, name descriptive
    bool SelectWarpPoint(int* pointNo, atn::Vector3* position, float* rotationY);  // 0x802470CC, name descriptive
    void CallReinforce();  // 0x80247258, name descriptive

    // Inlined at every use; the names are descriptive.
    void ChangeAction(int action);
    void StartMotion(int motionNo, int loop, float blend);
    void StartDead();
    int CountNearPlayers(float distance) const;
    bool IsEnableReinforce();

    atn::LH_Binary mParamFile;                // +0x14B0, constructed at 0x80244260
    int mNecroType;                           // +0x14B8, "necro_type" (0x80244ADC)
    int mWarpCount;                           // +0x14BC, "warp_count" (0x80244960)
    float mWarpCountDist;                     // +0x14C0, "warp_count_dist" (0x80244988)
    std::vector<const gs::WarpPoint*> mWarpPoint;  // +0x14C4, points from "warp_point" (0x802449A4)
    std::vector<const gs::WarpPoint*> mReinforcePoint;  // +0x14D0, points from "reinforce_point" (0x802449FC)
    std::vector<CharaTask*> mReinforceChara;  // +0x14DC, from "reinforce_chara" (0x80244A54)
    // +0x14E8, from "alter" (0x80244B10), used as this class at 0x80246E10
    atn::static_vector<Em001Necromancer*, 8> mAlter;
    Em001Necromancer* mSummoner;              // +0x150C, 0x80246E10
    CharaTask* mTarget;                       // +0x1510, 0x802442AC
    int mUnk1514;                             // +0x1514, 0x802442B0, only cleared
    int mActionTimer;                         // +0x1518, 0x802442B4
    int mUnk151C;                             // +0x151C, 0x802442B8, only set by the constructor
    const db::Skill* mMagicSkill[3];          // +0x1520, "magic_skill" (0x80244B6C)
    int mMagicSkillIndex;                     // +0x152C, index into mMagicSkill (0x802467C8)
    int mSkillCount;                          // +0x1530, 0x802442C0: times of the skill 0 since the last skill 2
    atn::Vector3 mMagicPosition;              // +0x1534, place of the magic (0x802455E0); no store found
    atn::Vector3 mRiseStartPosition;          // +0x1540, 0x802467EC
    int mUnk154C;                             // +0x154C, 0x802442C4, only set by the constructor
    int mSecondMagicTimer;                    // +0x1550, 0x802442C8: frames until the second magic
    int mNearPlayerCount;                     // +0x1554, 0x802442CC
    int mWarpPointIndex;                      // +0x1558, 0x80246E6C
    atn::Vector3 mWarpPosition;               // +0x155C, 0x80246FE8
    float mWarpRotationY;                     // +0x1568, 0x8024703C
    float mWarpFrame;                         // +0x156C, 0x802457C4
    int mDamagedSinceWarp;                    // +0x1570, 0x802442D0: the players near it only count after a hit
    int mReinforceCalled;                     // +0x1574, 0x802456F0, 1 after the reinforcement was called
    atn::EfpFile mCm00200Efp;                 // +0x1578, constructed at 0x802442D4
    atn::EfpFile mSk026aEfp;                  // +0x1584, constructed at 0x802442DC
    atn::EfpFile mBs007aEfp;                  // +0x1590, constructed at 0x802442E4
    atn::EfpFile mReinforceEfp;               // +0x159C, named by the csv file
    int mQueryStep;                           // +0x15A8, 0x80244350
    int mIsDefeated;  // +0x15AC, 0x80244354: its last hit point is gone, ACTION_MODE_DEFEATED follows
    atn::Vector3 mDamageRotation;             // +0x15B0, 0x80246BFC, against the push of the last hit; never read
    atn::D2A_Task* mUiPointSlash;             // +0x15BC, 0x802445EC
    atn::MindowsScopePtr mMindows;            // +0x15C0, destroyed at 0x80244738
    int mUnk15C4;                             // +0x15C4, 0x8024435C, possibly the folder returned by CreateFolder; only
                                              // set by the constructor
};

#endif  // EM001NECROMANCER_H
