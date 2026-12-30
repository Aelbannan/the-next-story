#pragma once
#ifndef EM302KRAKENMP_H
#define EM302KRAKENMP_H

#include "SpecialEnemyBase.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/SoundHandle.h"
#include "atn/Vector3.h"
#include "std/vector.h"

class Em303KrakenFootMp;

namespace gs {
struct NpcSetPoint;
}

// Order from the kraken to one of its feet, sizeof 0x08. The name is descriptive. It is not the type of Em302Kraken:
// both files have their own push_back for it (0x802D8854 and 0x802DEB00).
struct KrakenFootMpOrder {
    int mActionMode;  // +0x00
    int mTime;        // +0x04, frames to wait if the mode is 10
};

// Em302Kraken for the online battles. sizeof 0x1660 (operator new before 0x805A5AEC). Constructor 0x802DDDB8,
// destructor 0x802E1DF0, vtable 0x80786F9C. Members with a real name have the name of the line in
// db_em302_00_00.csv that sets them (0x802DE27C). The names of the methods without a slot are descriptive or neutral.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em302KrakenMp : public SpecialEnemyBase {
public:
    // Values of mPillarCommand. Names descriptive.
    enum { PILLAR_NONE = 0, PILLAR_BREAK = 1, PILLAR_REPAIR = 2 };
    // Values of mBattleState. Names descriptive.
    enum {
        BATTLE_STATE_APPEAR = 0, BATTLE_STATE_FIGHT = 1, BATTLE_STATE_DISAPPEAR = 2, BATTLE_STATE_HIDDEN = 3,
        BATTLE_STATE_LASER = 4
    };
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_APPEAR = 6, ACTION_MODE_DISAPPEAR = 7, ACTION_MODE_SHADES_ATTACK = 8, ACTION_MODE_LASER_CHARGE = 9,
        ACTION_MODE_LASER = 10, ACTION_MODE_THRUST_DAMAGE = 11
    };

    // Written by slot 66 and read by slot 67, sizeof 0x10. The name is descriptive.
    struct KrakenSyncState : public SyncState {
        short mHidden;                  // +0x08, mHidden
        short mAppearPointIndex;        // +0x0A, mAppearPointIndex
        signed char mBattleState;       // +0x0C, BATTLE_STATE_
        signed char mReinforceType;     // +0x0D, mReinforceType
        signed char mGimmickOffToggle;  // +0x0E, mGimmickOffToggle
        signed char mPillarCommand;     // +0x0F, mPillarCommand
    };

    // Only cleared and destroyed; the real type is unknown.
    struct Unk1594 {
        int mUnk00;  // never used
    };

    Em302KrakenMp(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em302KrakenMp() {}                           // slot 0  0x802E1DF0
    virtual bool Query();                                 // slot 1  0x802DE27C
    virtual void Execute();                               // slot 2  0x802DEE28
    virtual void Draw();                                  // slot 3  0x802DF384
    virtual void UpdateCollision();                       // slot 6  0x802DFFF4
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x802DF96C
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x802DFA78
    virtual void InitDamageSphere();                      // slot 18 0x802DFA9C
    virtual void UpdateDamageSphere();                    // slot 19 0x802DFF3C
    virtual bool GetWallSlashTarget(atn::Vector3& target) const;  // slot 42 0x802E0100
    // slot 43 0x802E01A0
    virtual boost::function<void(), std::allocator<void> > GetSpecialWallSlashFunc(CharaTask* chara);
    virtual atn::Vector3 GetTacViewPosition() const {           // slot 48 0x802E1D50
        return mModel.GetNodeMatrix("head")->GetTranslation() + mColliOffset;
    }
    virtual void ControlDead();                           // slot 57 0x802E1054
    virtual float GetConditionEffScale() const { return 1.3f; }  // slot 34 0x802E1D48
    virtual atn::Vector3 GetConditionEffOffset() const {  // slot 35 0x802E1D30
        return atn::Vector3(0.0f, 50.0f, 0.0f);
    }
    virtual atn::Vector3 GetPopupDefaultPos() {           // slot 41 0x802E1CA0
        if (mDamageSpheres.empty()) {
            return CharaTask::GetPopupDefaultPos();
        }
        return mDamageSpheres[0].mPosition + atn::Vector3(0.0f, 15.0f, 0.0f);
    }
    virtual void StartIdle();                             // slot 61 0x802DF398
    virtual void SetActionMode(int mode);                 // slot 62 0x802DF428
    virtual void UpdateActionMode();                      // slot 63 0x802DF570
    virtual void UpdateAction();                          // slot 64 0x802DF968
    virtual void GetSyncState(SyncState* state);          // slot 66 0x802E1A88
    virtual void SetSyncState(const SyncState* state);    // slot 67 0x802E1ACC
    virtual const char* GetSyncLayout() const { return "w2 h2 b4"; }

    void UpdatePhase();          // 0x802E03F0, name descriptive: carries out mBattleState
    int UpdateHiddenWait();      // 0x802E0890, name descriptive: waits while it is hidden; 0 when the state ends
    // 0x802E094C, name descriptive: ACTION_MODE_SHADES_ATTACK: attacks the place of the target
    void UpdateShadesAttack();
    void UpdateLaser();          // 0x802E0C60, name descriptive: ACTION_MODE_LASER: fires the laser
    void UpdateThrustDamage();   // 0x802E0EC8, name descriptive: ACTION_MODE_THRUST_DAMAGE: is hit by a thrust
    void StartAppearAction(int type);  // 0x802E10D8, name descriptive
    void StartDisappear();       // 0x802E1290, name descriptive
    void StartLaserCharge();  // 0x802E1414, name descriptive: starts ACTION_MODE_LASER_CHARGE, which charges the laser
    void StartLaser();           // 0x802E1624, name descriptive: starts ACTION_MODE_LASER
    void StartDeath();           // 0x802E177C, name descriptive
    void CreateMindows();        // 0x802E1A0C, name descriptive: adds the values of this enemy to the debug menu

    // Inlined at every use, names descriptive.
    void ResetAction();
    void SetAction(int mode);
    void StopCharge();
    void EndAction();
    void SetState(int state);
    void SelectReinforce();
    void UpdatePosition();
    void MoveWait();  // inlined in UpdateWait
    void UpdateWait();
    void UpdateDisappear();
    void StartShades();
    int UpdateFight();
    int GetFootCount() const;
    GimmickCommon* BreakPillar(int no);
    void RepairPillars(int no);

    int mQueryStep;                    // +0x14D4
    unsigned char mUnk14D8[0x4];       // +0x14D8, never used
    int mBattleState;                  // +0x14DC, BATTLE_STATE_
    int mPrevBattleState;              // +0x14E0, previous state
    int mBattleStateTimer;             // +0x14E4, frames in this state
    int mActionTimer;                  // +0x14E8, frames in this action
    int mUnk14EC;                      // +0x14EC, only cleared
    float mPosYOffset;                 // +0x14F0
    int mAttackCount;                  // +0x14F4, number of times ACTION_MODE_SHADES_ATTACK was started
    int mSinceAttackTimer;             // +0x14F8, frames since the last attack
    int mBattleTimer;                  // +0x14FC, frames since the start
    int mShadesSkillId;                // +0x1500
    atn::Vector3 mAttackPosition;      // +0x1504, place of the attack of ACTION_MODE_SHADES_ATTACK
    atn::EfpFile mBs030cEfp;           // +0x1510, ef_bs030c
    int mHidden;                       // +0x151C, 1 = not drawn
    atn::EfpFile mBu022Efp;            // +0x1520, ef_bu022
    atn::EfpFile mBu023Efp;            // +0x152C, ef_bu023
    int mAppearType;                   // +0x1538, how it appears, 0 or 1 (Em302KrakenMp::StartAppearAction)
    int mEndBattleState;               // +0x153C, 1 = the state ends
    int mReinforceType;                // +0x1540, enemies to call, 1 to 4 (Em302KrakenMp::Execute)
    int mPrevReinforceType;            // +0x1544, mReinforceType of the last frame
    int mNextReinforceType;            // +0x1548, next value of mReinforceType
    int mGimmickOffToggle;             // +0x154C, changes when the gimmicks 1092 are turned off
    int mPrevGimmickOffToggle;         // +0x1550, mGimmickOffToggle of the last frame
    int mPillarCommand;                // +0x1554, PILLAR_
    int mPrevPillarCommand;            // +0x1558, mPillarCommand of the last frame
    int mLaserSkillId;                 // +0x155C
    atn::SoundHandle mChargeSound;     // +0x1560
    atn::EfpFile mBs028Efp;            // +0x1564, ef_bs028
    atn::EfpFile mBs029aEfp;           // +0x1570, ef_bs029a
    atn::EfpFile mBs029cEfp;           // +0x157C, ef_bs029c
    atn::EfpFile mAngerEfp;            // +0x1588
    std::vector<Unk1594> mUnk1594;     // +0x1594, never used
    atn::Vector3 mPositionOffset;      // +0x15A0, added to mPosition
    const gs::WarpPoint* mChargePoint;  // +0x15AC
    int mGimmickOffTimer;                      // +0x15B0, frames until the gimmicks 1092 are turned off
    atn::Vector3 mExplodeCenter;               // +0x15B4
    atn::EfpFile mUnk15C0;                     // +0x15C0, never loaded, never used
    atn::EfpFile mBd005Efp;                    // +0x15CC, ef_bd005
    int mUnk15D8;                              // +0x15D8, 0x802DDEE8, only set by the constructor
    int mUnk15DC;                              // +0x15DC, 0x802DDEF0, only set by the constructor
    const gs::WarpPoint* mCurrentAppearPoint;  // +0x15E0, element of mAppearPoint where it is
    int mAppearPointIndex;                     // +0x15E4, index in mAppearPoint and mPillarId
    std::vector<const gs::WarpPoint*> mAppearPoint;     // +0x15E8
    std::vector<int> mPillarId;        // +0x15F4
    unsigned char mUnk1600[0x8];       // +0x1600, never used
    int mUnk1608;                      // +0x1608, 0x802DDF14, only set by the constructor
    std::vector<const gs::WarpPoint*> mReinforcePoint;  // +0x160C
    std::vector<CharaTask*> mReinforceChara;            // +0x1618
    std::vector<Em303KrakenFootMp*> mFootChara;         // +0x1624
    atn::LH_Binary mParamFile;         // +0x1630, text file with the values
    std::vector<KrakenFootMpOrder> mActCommand;  // +0x1638
    int mUnk1644;                      // +0x1644, 0x802DE220, only cleared
    int mReinforceCount;               // +0x1648, number of times it called enemies
    int mLeaderCommandUsed;            // +0x164C, 1 = it has used db::SKILL_ID_MP_LEADER_COMMAND
    bool mDeathStarted;                // +0x1650, the death was started
    int mDeathTimer;                   // +0x1654, frames until the end of the death
    atn::MindowsScopePtr mMindows;     // +0x1658
    int mDebugDisp;                    // +0x165C, debug label "DebugDisp"
};

#endif  // EM302KRAKENMP_H
