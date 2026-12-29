#pragma once
#ifndef EM301LSHADE_H
#define EM301LSHADE_H

#include "GameScene.h"
#include "SpecialEnemyBase.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"
#include "std/vector.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x16B0 (operator new before 0x805A5508). Constructor 0x802D0038, destructor 0x802D710C, vtable 0x80786C44.
// Members with a real name have the name of the line in db_em301_00_00.csv that sets them (0x802D0594). The names of
// the methods without a slot are descriptive or neutral.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em301LShade : public SpecialEnemyBase {
public:
    // Values of mMagicType. Names from db::SkillBase::ELEMENT_FIRE and ELEMENT_FOREST, which select them.
    enum { MAGIC_TYPE_FIRE = 0, MAGIC_TYPE_FOREST = 1 };
    // Values of mCallKind. Names descriptive, from ChangeFriendsToShades and UpdateCallEnemies.
    enum {
        CALL_KIND_QUARK = 0,     // makes Quark a shade
        CALL_KIND_PLAYERS = 1,   // makes some players shades
        CALL_KIND_REINFORCE = 3  // only the reinforcements
    };
    // Values of mBattleState. Names descriptive.
    enum { BATTLE_STATE_APPEAR = 0, BATTLE_STATE_FIGHT = 1, BATTLE_STATE_CALL_ENEMIES = 2, BATTLE_STATE_HIDDEN = 3 };
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_APPEAR = 6, ACTION_MODE_DISAPPEAR = 7, ACTION_MODE_SHADES_ATTACK = 8, ACTION_MODE_ABSORB = 9,
        ACTION_MODE_SWING = 10, ACTION_MODE_ROAR = 11, ACTION_MODE_CALL_ENEMIES = 12
    };

    // A character that is absorbed (0x802D6004), sizeof 0x1C. The type name is descriptive.
    struct AbsorbChara {
        CharaTask* mChara;            // +0x00
        atn::Vector3 mPosition;       // +0x04, moves from mStartPosition to mAbsorbHeadPosition
        atn::Vector3 mStartPosition;  // +0x10, position of the hips at the start
    };

    Em301LShade(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em301LShade() {}                             // slot 0  0x802D710C
    virtual bool Query();                                 // slot 1  0x802D0594
    virtual void Execute();                               // slot 2  0x802D0B84
    virtual void Draw();                                  // slot 3  0x802D228C
    virtual void UpdateCollision();                       // slot 6  0x802D320C
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x802D22A0
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x802D2820
    virtual void InitDamageSphere();                      // slot 18 0x802D2844
    virtual void UpdateDamageSphere();                    // slot 19 0x802D30DC
    virtual atn::Vector3 GetTargetPosition(int kind) const;  // slot 23 0x802D32C8
    virtual void ControlDead();                           // slot 57 0x802D52A0
    virtual void StartIdle() {}                           // slot 61 0x802D7108
    virtual void SetActionMode(int mode) {}               // slot 62 0x802D7104
    virtual void UpdateActionMode() {}                    // slot 63 0x802D7100
    virtual void UpdateAction() {}                        // slot 64 0x802D70FC

    void UpdatePhase();         // 0x802D3370, name descriptive: carries out mPhase and mBattleState
    int SelectAttack();         // 0x802D3C74, name descriptive: chooses the next attack; 0 when the state ends
    int UpdateHiddenWait();     // 0x802D404C, name descriptive: waits while it is hidden; 0 when the state ends
    void UpdateDisappear();     // 0x802D4238, name descriptive: ACTION_MODE_DISAPPEAR
    // 0x802D4378, name descriptive: ACTION_MODE_SHADES_ATTACK: attacks the place of the target
    void UpdateShadesAttack();
    void UpdateAbsorb();  // 0x802D4628, name descriptive: ACTION_MODE_ABSORB: absorbs the characters of mAbsorbCharas
    int GetActionTimer() const { return mActionTimer; }  // inlined in Em301LShade::UpdateAbsorb
    void UpdateRoar();          // 0x802D4E9C, name descriptive: ACTION_MODE_ROAR
    void UpdateCallEnemies();   // 0x802D5020, name descriptive: ACTION_MODE_CALL_ENEMIES: calls other enemies
    void AppearAtPoint(int no);  // 0x802D5674, name descriptive: appears at an element of mAppearPoint
    void StartDeath();          // 0x802D57B8, name descriptive
    // 0x802D5D18, name descriptive: turns friends into shades; the argument is not used
    void ChangeFriendsToShades(int callKind);
    int CollectAbsorbTargets();  // 0x802D6004, name descriptive: collects the characters to absorb
    // 0x802D67F8, name descriptive: brings back the characters of mReinforceChara
    void ReviveReinforcements(int phase);
    int IsAllShadesDead();  // 0x802D7058, name descriptive: is no shade left

    // Inlined at every use, names descriptive.
    void SetAction(int mode);
    void StartMotion(int motionNo, int loop);
    float GetNearPlayerRate() const;
    void StartShades();
    void StartDisappear();
    void StartAbsorb();
    void UpdateSwing();
    void UpdateWait();
    void MoveWait();  // inlined in UpdateWait
    bool IsWeak() const { return mVulnerableTimer > 0; }  // inlined in Em301LShade::Execute, name descriptive

    int mBigShade;                           // +0x14D4
    int mAppearPointIndex;                   // +0x14D8, index in mAppearPoint, -1 while it is hidden
    int mPhase;                              // +0x14DC, 0 to 3, order of the states
    int mBattleState;                        // +0x14E0, BATTLE_STATE_
    int mBattleStateTimer;                   // +0x14E4, frames in this state
    int mActionTimer;                        // +0x14E8, frames in this action
    int mDamagedCount;                       // +0x14EC, number of hits, compared with mDamagedCountMax
    int mDamagedCountMax;                    // +0x14F0
    int mStateEndTimer;                      // +0x14F4, frames since it appeared, without those of the weakness
    int mStateEndTime;                       // +0x14F8
    int mAttackCount;                        // +0x14FC, attacks since the last roar
    int mSinceAttackTimer;                   // +0x1500, frames since the last attack
    int mUnk1504;                            // +0x1504, only cleared
    int mEndBattleState;                     // +0x1508, 1 = the state ends
    int mUnk150C;                            // +0x150C, counted down, never read
    int mCallKind;                           // +0x1510, CALL_KIND_, what ACTION_MODE_CALL_ENEMIES does
    atn::EfpFile mSk006aEfp;                 // +0x1514, ef_sk006a
    atn::EfpFile mSk006cEfp;                 // +0x1520, ef_sk006c
    int mIsFirstCall;                        // +0x152C, 1 until ACTION_MODE_CALL_ENEMIES ends for the first time
    int mSwingSkillId;                       // +0x1530
    int mShadesSkillId;                      // +0x1534
    int mShadesStarted;                      // +0x1538, set by the start of ACTION_MODE_SHADES_ATTACK
    atn::Vector3 mAttackPosition;            // +0x153C, place of the attack of ACTION_MODE_SHADES_ATTACK
    atn::EfpFile mSk012aEfp;                 // +0x1548, ef_sk012a
    atn::EfpFile mSk012cEfp;                 // +0x1554, ef_sk012c
    int mAbsorbCount;                        // +0x1560, number of times that it absorbed characters
    float mAbsorbRate;                       // +0x1564
    float mAbsorbSubtractRate;               // +0x1568
    float mAbsorbMinRate;                    // +0x156C
    atn::Vector3 mAbsorbHeadPosition;        // +0x1570, position of the head when it starts to absorb
    atn::EffFile mMb001bEff;                 // +0x157C, ef_mb001b
    atn::EfpFile mSk013aEfp;                 // +0x1588, ef_sk013a
    atn::EfpFile mSk013dEfp;                 // +0x1594, ef_sk013d
    atn::EfpFile mSk013cEfp;                 // +0x15A0, ef_sk013c
    std::vector<AbsorbChara> mAbsorbCharas;  // +0x15AC
    int mDeadType;                           // +0x15B8
    atn::Vector3 mDeadCamera;                // +0x15BC
    int mHidden;                             // +0x15C8, 1 = not drawn
    atn::EfpFile mUc020dEfp;                 // +0x15CC, ef_uc020d
    atn::EfpFile mUc020aEfp;                 // +0x15D8, ef_uc020a
    int mMagicType;                          // +0x15E4, MAGIC_TYPE_, kind of the magic that hit it;
                                             // index in mMagicEfps
    int mVulnerableTimer;                    // +0x15E8, frames in which it can be hurt after a hit of magic
    int mWeakStateTimer;                     // +0x15EC, never above mVulnerableTimer
    atn::EfpFile mMagicEfps[2];              // +0x15F0, ef_uc063 and ef_uc064
    atn::EfpFile mUc015Efp;                  // +0x1608, ef_uc015
    atn::EfpFile mBd013Efp;                  // +0x1614, ef_bd013
    CharaTask* mTarget;                      // +0x1620
    int mFirstReinforce;                     // +0x1624, 1 until the first reinforcement
    int mFirstAppearNumber;                  // +0x1628
    std::vector<const gs::WarpPoint*> mAppearPoint;     // +0x162C
    std::vector<const gs::WarpPoint*> mReinforcePoint;  // +0x1638
    std::vector<CharaTask*> mReinforceChara;               // +0x1644
    atn::LH_Binary mParamFile;         // +0x1650, text file with the values
    TargetPoint mHeadPoint;            // +0x1658, its flag is "head_objectlock_notify_flag"
    EventFlag mDisappearNotifyFlag;    // +0x1678
    EventFlag mHitMagicNotifyFlag;     // +0x1680
    EventFlag mAttackMissNotifyFlag;   // +0x1688
    EventFlag mFriendShadeNotifyFlag;  // +0x1690
    EventFlag mAbsorbNotifyFlag;       // +0x1698
    EventFlag mReinforceNotifyFlag;    // +0x16A0
    atn::MindowsScopePtr mMindows;     // +0x16A8
    int mUnk16AC;                      // +0x16AC, 0x802D0274, possibly the folder returned by CreateFolder; only set by
                                       // the constructor
};

#endif  // EM301LSHADE_H
