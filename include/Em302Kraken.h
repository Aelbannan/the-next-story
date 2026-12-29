#pragma once
#ifndef EM302KRAKEN_H
#define EM302KRAKEN_H

#include "EnemyTask.h"
#include "GameScene.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/SoundHandle.h"
#include "atn/Vector3.h"
#include "std/vector.h"

class Em303KrakenFoot;
class GimmickCommon;
struct CharaParam;

namespace gs {
struct NpcSetPoint;
}

// Order from the kraken to one of its feet, sizeof 0x08. The name is descriptive.
struct KrakenFootOrder {
    int mActionMode;  // +0x00
    int mTime;        // +0x04, frames to wait if the mode is 15
};

// sizeof 0x16B8 (operator new before 0x805A5A84). Constructor 0x802D7480, destructor 0x802D7A3C, vtable 0x80786E20.
// Members with a real name have the name of the line in db_em302_00_00.csv that sets them (0x802D7E80). The names of
// the methods without a slot are descriptive or neutral.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em302Kraken : public EnemyTask {
public:
    // Values of mBattleState. Names descriptive.
    enum {
        BATTLE_STATE_APPEAR = 0,
        BATTLE_STATE_FIGHT = 1,
        BATTLE_STATE_CALL_ENEMIES = 2,
        BATTLE_STATE_HIDDEN = 3,
        BATTLE_STATE_LASER = 4          // or the thunder
    };
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_APPEAR = 6, ACTION_MODE_DISAPPEAR = 7, ACTION_MODE_SHADES_ATTACK = 8, ACTION_MODE_ABSORB = 9,
        ACTION_MODE_CALL_ENEMIES = 10, ACTION_MODE_LASER_CHARGE = 11, ACTION_MODE_LASER = 12,
        ACTION_MODE_THUNDER_CHARGE = 13, ACTION_MODE_THUNDER = 14, ACTION_MODE_THRUST_DAMAGE = 15
    };

    // A character whose HP are absorbed (0x802DAA38), sizeof 0x1C. The type name is descriptive. Nothing in this file
    // adds an element.
    struct AbsorbChara {
        CharaTask* mChara;            // +0x00
        atn::Vector3 mPosition;       // +0x04, moves from mStartPosition to mAbsorbHeadPosition
        atn::Vector3 mStartPosition;  // +0x10, position of the hips at the start
    };

    // Only cleared and destroyed; the real type is unknown.
    struct Unk15BC {
        int mUnk00;  // never used
    };

    Em302Kraken(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em302Kraken();                               // slot 0  0x802D7A3C
    virtual bool Query();                                 // slot 1  0x802D7E80
    virtual void Execute();                               // slot 2  0x802D8B7C
    virtual void Draw();                                  // slot 3  0x802D9234
    virtual void UpdateCollision();                       // slot 6  0x802D9834
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x802D9248
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x802D92CC
    virtual void InitDamageSphere();                      // slot 18 0x802D92E4
    virtual void UpdateDamageSphere();                    // slot 19 0x802D977C
    virtual float GetConditionEffScale() const { return 1.3f; }  // slot 34 0x802DDCF4
    virtual atn::Vector3 GetConditionEffOffset() const {  // slot 35 0x802DDCDC
        return atn::Vector3(0.0f, 50.0f, 0.0f);
    }
    virtual bool GetWallSlashTarget(atn::Vector3& target) const;  // slot 42 0x802D9938
    // slot 43 0x802D99D8
    virtual boost::function<void(), std::allocator<void> > GetSpecialWallSlashFunc(CharaTask* chara);
    virtual atn::Vector3 GetTacViewPosition() const {           // slot 48 0x802DDC3C
        return mModel.GetNodeMatrix("head")->GetTranslation() + mColliOffset;
    }
    // slot 49 0x802D9D5C
    virtual void GetMeteorShootPositions(atn::Vector3* positions, const atn::Vector3& shootDirection) const;
    virtual atn::Vector3 GetMeteorCameraTargetPosition(float rotationY) const;  // slot 50 0x802DA01C
    virtual float GetMeteorCameraAddScale() const { return 1.0f; }  // slot 51 0x802DDC34
    virtual atn::Vector3 GetKagenuiTargetPosition(const CharaTask* attacker) const;  // slot 52 0x802DA0C8
    virtual float GetKagenuiCameraAddScale() const { return 0.7f; }  // slot 53 0x802DDC2C
    virtual void ControlDead();                           // slot 57 0x802DBE04

    void UpdatePhase();          // 0x802DA174, name descriptive: carries out mBattleState
    // 0x802DA718, name descriptive: ACTION_MODE_SHADES_ATTACK: attacks the place of the target
    void UpdateShadesAttack();
    void UpdateAbsorb();  // 0x802DAA38, name descriptive: ACTION_MODE_ABSORB: absorbs the characters of mAbsorbCharas
    void UpdateCallEnemies();    // 0x802DB2D0, name descriptive: ACTION_MODE_CALL_ENEMIES: calls other enemies
    void UpdateLaser();          // 0x802DB534, name descriptive: ACTION_MODE_LASER: fires the laser
    void UpdateThunderCharge();  // 0x802DB7C8, name descriptive: ACTION_MODE_THUNDER_CHARGE: charges the thunder
    void UpdateThunder();        // 0x802DBA3C, name descriptive: ACTION_MODE_THUNDER
    void UpdateThrustDamage();   // 0x802DBC68, name descriptive: ACTION_MODE_THRUST_DAMAGE: is hit by a thrust
    void StartAppearAction(int type);  // 0x802DBE70, name descriptive
    void StartDisappear();       // 0x802DC014, name descriptive
    void StartLaserCharge();  // 0x802DC1C0, name descriptive: starts ACTION_MODE_LASER_CHARGE, which charges the laser
    void StartLaser();           // 0x802DC3D0, name descriptive: starts ACTION_MODE_LASER
    void StartThrustDamage(Em303KrakenFoot* foot);  // 0x802DC5B4, name descriptive: starts ACTION_MODE_THRUST_DAMAGE
    void StartDeath();  // 0x802DC618, name descriptive
    // 0x802DC8B0, name descriptive: next order for a foot, 0 if there is none
    const KrakenFootOrder* GetNextFootOrder();
    void GivePlayersCondition(int type, int count);  // 0x802DCA34, name descriptive: gives a condition to some players
    void ReviveReinforcements(int phase);  // 0x802DD1B4, name descriptive: brings back characters of mReinforceChara
    void ReviveFeet();           // 0x802DDA90, name descriptive: brings back the feet
    void CreateMindows();        // 0x802DDBB0, name descriptive: adds the values of this enemy to the debug menu

    // Inlined at every use, names descriptive.
    void ResetAction();
    void SetAction(int mode);
    void StopCharge();
    void EndAction();
    void SetState(int state);
    void SetEnable(int enable);
    void UpdatePosition();
    void MoveWait();  // inlined in UpdateWait
    void UpdateWait();
    void StartReinforce();
    void StartThunderCharge();
    void StartThunder();
    int UpdateFight();
    int UpdateHidden();
    int GetFootCount() const;
    GimmickCommon* BreakPillar(int no);
    void RepairPillars(int no);

    int mQueryStep;                          // +0x14B0
    int mUnk14B4;                            // +0x14B4, 0x802D74CC, only set by the constructor
    int mBattleState;                        // +0x14B8, BATTLE_STATE_
    int mPrevBattleState;                    // +0x14BC, previous state
    int mBattleStateTimer;                   // +0x14C0, frames in this state
    int mActionTimer;                        // +0x14C4, frames in this action
    int mUnk14C8;                            // +0x14C8, only cleared
    float mPosYOffset;                       // +0x14CC
    int mAttackCount;                        // +0x14D0, number of times ACTION_MODE_SHADES_ATTACK was started
    int mSinceAttackTimer;                   // +0x14D4, frames since the last attack
    int mUnk14D8;                            // +0x14D8, 0x802D74F0, 10; only set by the constructor
    int mCallKind;  // +0x14DC, condition that ACTION_MODE_CALL_ENEMIES gives, type of GivePlayersCondition
    atn::EfpFile mBs033aEfp;                 // +0x14E0, ef_bs033a
    atn::EfpFile mBs033cEfp;                 // +0x14EC, ef_bs033c
    int mShadesSkillId;                      // +0x14F8
    atn::Vector3 mAttackPosition;            // +0x14FC, place of the attack of ACTION_MODE_SHADES_ATTACK
    atn::EfpFile mBs030cEfp;                 // +0x1508, ef_bs030c
    float mAbsorbRate;                       // +0x1514
    atn::Vector3 mAbsorbHeadPosition;        // +0x1518, position of the head when it starts to absorb
    atn::EffFile mBs034b01Eff;               // +0x1524, ef_bs034b_01
    atn::EfpFile mBs034cEfp;                 // +0x1530, ef_bs034c
    atn::EfpFile mBs034aEfp;                 // +0x153C, ef_bs034a
    atn::EfpFile mBs034eEfp;                 // +0x1548, ef_bs034e
    std::vector<AbsorbChara> mAbsorbCharas;  // +0x1554
    int mHidden;                             // +0x1560, 1 = not drawn
    atn::EfpFile mBu022Efp;                  // +0x1564, ef_bu022
    atn::EfpFile mBu023Efp;                  // +0x1570, ef_bu023
    int mAppearType;                         // +0x157C, how it appears, 0 or 1 (Em302Kraken::StartAppearAction)
    int mEndBattleState;                     // +0x1580, 1 = the state ends
    int mLaserSkillId;                       // +0x1584
    atn::SoundHandle mChargeSound;           // +0x1588
    atn::EfpFile mBs028Efp;                  // +0x158C, ef_bs028
    atn::EfpFile mBs029aEfp;                 // +0x1598, ef_bs029a
    atn::EfpFile mBs029cEfp;                 // +0x15A4, ef_bs029c
    atn::EfpFile mAngerEfp;                  // +0x15B0
    std::vector<Unk15BC> mUnk15BC;           // +0x15BC, never read
    atn::Vector3 mPositionOffset;            // +0x15C8, added to mPosition
    const gs::WarpPoint* mChargePoint;  // +0x15D4
    int mGimmickOffTimer;                      // +0x15D8, frames until the gimmicks 1092 are turned off
    atn::Vector3 mExplodeCenter;               // +0x15DC
    atn::EfpFile mBd005Efp;                    // +0x15E8, ef_bd005
    atn::EfpFile mBd004Efp;                    // +0x15F4, ef_bd004
    Em303KrakenFoot* mThrustFoot;              // +0x1600, foot from which the thrust came
    int mShootThunder;                         // +0x1604
    int mThunderSkillId;                       // +0x1608
    atn::EfpFile mBs081aEfp;                   // +0x160C, ef_bs081a
    atn::EfpFile mBs081bEfp;                   // +0x1618, ef_bs081b
    atn::EfpFile mBs049cEfp;                   // +0x1624, ef_bs049c
    CharaTask* mTarget;                        // +0x1630
    const gs::WarpPoint* mCurrentAppearPoint;  // +0x1634, element of mAppearPoint where it is
    int mAppearPointIndex;                     // +0x1638, index in mAppearPoint and mPillarId
    std::vector<const gs::WarpPoint*> mAppearPoint;     // +0x163C
    std::vector<int> mPillarId;        // +0x1648
    GimmickCommon* mBrokenPillar;      // +0x1654, pillar that the laser hits
    int mPillarCameraTimer;            // +0x1658, frames in which the camera looks at mBrokenPillar
    int mCameraActive;                 // +0x165C, 1 while the camera looks at mBrokenPillar
    std::vector<const gs::WarpPoint*> mReinforcePoint;  // +0x1660
    std::vector<CharaTask*> mReinforceChara;            // +0x166C
    std::vector<Em303KrakenFoot*> mFootChara;           // +0x1678
    atn::LH_Binary mParamFile;         // +0x1684, text file with the values
    std::vector<KrakenFootOrder> mActCommand;  // +0x168C
    int mActCommandIndex;              // +0x1698, index in mActCommand
    int mCatchWaitTimer;               // +0x169C, frames until a foot may catch a character again
    float mRainRate;                   // +0x16A0, strength of RenderConfig::mRain
    atn::MindowsScopePtr mMindows;     // +0x16A4, destroyed at 0x802D7A84
    int mDebugDisp;                    // +0x16A8, debug label "DebugDisp"
    unsigned char mUnk16AC[0x4];       // +0x16AC, never used
    CharaParam* mWeekParam;            // +0x16B0
    // +0x16B4: tail padding or an unused member
};

#endif  // EM302KRAKEN_H
