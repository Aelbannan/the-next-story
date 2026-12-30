#pragma once
#ifndef EM203GREATERDAEMONREDMP_H
#define EM203GREATERDAEMONREDMP_H

#include "GameTask.h"
#include "SpecialEnemyBase.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"
#include "std/vector.h"

namespace gs {
struct NpcSetPoint;
}

// Em203GreaterDaemonRed for multiplayer: there are two of them, one waits in the air while the other is on the ground.
// sizeof 0x16D0 (operator new before 0x805A5A1C). Constructor 0x8029CB00, destructor 0x802A4A04, vtable 0x80785B38.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em203GreaterDaemonRedMp : public SpecialEnemyBase {
public:
    // Values of mNextAirAction. Names descriptive, from what SelectAirAction starts; 1 flies like AIR_ACTION_FLY, with
    // the second list of skills.
    enum { AIR_ACTION_FLY = 0, AIR_ACTION_SKILL = 2, AIR_ACTION_LAND = 4, AIR_ACTION_TAKE_OFF = 5 };
    // Numbers of the skills. Names from the legend of the skill table in db_em203_02_00.csv and db_em203_03_00.csv.
    enum {
        SKILL_DAMAGE_CIRCLE = 1,  // 「ダメージ床魔法」
        SKILL_FLARE = 2,          // 「フレアラス」
        SKILL_BREATH = 3,         // 「ブレス」
        SKILL_HOMING = 4,         // 「ホーミング」, ACTION_MODE_LASER
        SKILL_THUNDERBOLT = 5,    // 「落雷」
        SKILL_TACKLE = 6          // 「突進爪」
    };
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_WAIT = 6, ACTION_MODE_HOVER = 7, ACTION_MODE_FLY = 8, ACTION_MODE_FLARE = 9, ACTION_MODE_LASER = 10,
        ACTION_MODE_THUNDERBOLT = 11, ACTION_MODE_TACKLE = 12, ACTION_MODE_GROUND_WAIT = 13, ACTION_MODE_TAKE_OFF = 14,
        ACTION_MODE_CLAW = 15, ACTION_MODE_GROUND_TURN = 16, ACTION_MODE_BREATH = 17, ACTION_MODE_ROAR = 18,
        ACTION_MODE_ARRIVAL = 19
    };

    // One thunderbolt, sizeof 0x10.
    struct ThunderBolt {
        atn::Vector3 mPosition;  // +0x00
        int mTime;               // +0x0C, value of mThunderBoltTimer at the start
    };

    // One hit of the breath on the ground, sizeof 0x10.
    struct BreathHit {
        int mTime;               // +0x00, value of mBreathTimer that shakes the camera
        atn::Vector3 mPosition;  // +0x04
    };

    // State sent to the other consoles, sizeof 0x10 (0x802A4454). The name is descriptive.
    struct DaemonSyncState : public SyncState {
        short mSecondHalf;  // +0x08, mSecondHalf
        int mLaserCount;    // +0x0C, mLaserCount
    };

    Em203GreaterDaemonRedMp(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em203GreaterDaemonRedMp() {}                 // slot 0  0x802A4A04
    virtual bool Query();                                 // slot 1  0x8029CF00
    virtual void Execute();                               // slot 2  0x8029D7AC
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x8029DEF8
    virtual void InitDamageSphere();                      // slot 18 0x8029E2AC
    virtual void UpdateDamageSphere();                    // slot 19 0x8029E480
    virtual atn::Vector3 GetTargetPosition(int kind) const;  // slot 23 0x8029E848
    virtual void StartIdle();                             // slot 61 0x802A4628
    virtual void SetActionMode(int mode);                 // slot 62 0x802A46E0
    virtual void UpdateActionMode();                      // slot 63 0x802A46E4
    virtual void UpdateAction();                          // slot 64 0x802A49C4
    virtual int PreDamaged(AttackInfo& info);            // slot 65 0x8029DECC
    virtual void GetSyncState(SyncState* state);          // slot 66 0x802A4454
    virtual void SetSyncState(const SyncState* state);    // slot 67 0x802A4478
    virtual const char* GetSyncLayout() const { return "w2 h1 b2 w1"; }
    virtual void UpdateBodyColli();                       // slot 69 0x8029E0B4, new, name descriptive

    // Methods, by address. The names are descriptive.
    void fn_8029DB54();                      // 0x8029DB54, empty; called at the end of UpdateActionMode
    void MoveToHoverHeight();                // 0x8029DB58, name descriptive: moves to the hover height
    // 0x8029DBE0, name descriptive: turns to the target, 3 degrees per frame for speed 1
    void TurnToTarget(float speed);
    void SelectAirAction();                  // 0x8029E950, name descriptive: chooses the next action in the air
    void SelectGroundAction(int force);      // 0x8029F148, name descriptive: chooses the next action on the ground
    bool CanSelectAirAction();               // 0x8029F3F4, name descriptive: always true
    void MoveToPoint();  // inlined in Em203GreaterDaemonRedMp::UpdateFly, the name is descriptive
    void UpdateFly();  // 0x8029F3FC, name descriptive: ACTION_MODE_HOVER and ACTION_MODE_FLY: flies to mNextHoverPoint
    void UpdateFlare();                      // 0x8029F738, name descriptive: ACTION_MODE_FLARE: flare or damage circle
    void UpdateLaser();                      // 0x8029FAC0, name descriptive: ACTION_MODE_LASER
    void UpdateThunderbolt();                // 0x8029FD34, name descriptive: ACTION_MODE_THUNDERBOLT
    void UpdateTackle();                     // 0x802A057C, name descriptive: ACTION_MODE_TACKLE
    void UpdateClaw();                       // 0x802A0818, name descriptive: ACTION_MODE_CLAW
    void UpdateGroundTurn();                 // 0x802A0B00, name descriptive: ACTION_MODE_GROUND_TURN
    void UpdateBreath();                     // 0x802A118C, name descriptive: ACTION_MODE_BREATH
    // 0x802A16A4, name descriptive: ACTION_MODE_ROAR: roar, starts the second half of the battle
    void UpdateRoar();
    void UpdateArrival();                    // 0x802A17CC, name descriptive: ACTION_MODE_ARRIVAL
    void UpdateGroundWait();                 // 0x802A19B0, name descriptive: ACTION_MODE_GROUND_WAIT
    void UpdateTakeOff();                    // 0x802A1BFC, name descriptive: ACTION_MODE_TAKE_OFF: takes off
    void UpdateDeath();                      // 0x802A2070, name descriptive: ACTION_MODE_DEAD: death
    void StartFly(int type);  // 0x802A239C, name descriptive: starts ACTION_MODE_HOVER or ACTION_MODE_FLY
    void StartFlare();                       // 0x802A2494, name descriptive: starts ACTION_MODE_FLARE
    void StartThunderbolt();                 // 0x802A254C, name descriptive
    void StartTackle();                      // 0x802A2600, name descriptive
    void StartClaw();                        // 0x802A2790, name descriptive
    void StartGroundTurn();                  // 0x802A2A68, name descriptive: starts the turn to the target
    // 0x802A2F48, name descriptive: starts the turn to the outside, with a breath at the end
    void StartOutsideTurn();
    void StartBreath();                      // 0x802A325C, name descriptive
    void StartRoar();                        // 0x802A3520, name descriptive
    void StartTakeOff(int next);             // 0x802A35B0, name descriptive: starts to take off
    void AimBreath();                        // removed by the linker, the name is descriptive
    int UpdateBreathBullet();                // 0x802A36B8, name descriptive: moves the breath on, 1 at the end
    void ShootFlare(float angle);            // removed by the linker, the name is descriptive
    bool SetChargeSkill(const db::Skill* skill);  // 0x802A3D6C, name descriptive: selects the skill that is charged
    void ShootLasers(int leaderOnly);        // 0x802A3D80, name descriptive: shoots one laser at every target
    int FindNearHoverPoint(int unused);      // 0x802A4194, name descriptive: finds the hover point nearest to the enemy
    // 0x802A42CC, name descriptive: finds the one farthest from the target; is it another one
    int FindFarHoverPoint();
    bool IsInAir();                          // 0x802A49C8, name descriptive

    void InitMindows();                      // removed by the linker, see the source

    // Inlined at every use, names descriptive.
    void ResetAction();
    void StartWait();
    void StartGroundWait();
    void StartArrival();
    void StartLaser();
    void StartDeath();
    bool IsChargeEnd();
    bool IsMotionEnd(float rest) const;

    CharaTask* mTarget;                // +0x14D4
    int mActionState;                  // +0x14D8, step of the action
    int mActionTimer;                  // +0x14DC, frames of the step
    int mSkillListNo;                  // +0x14E0, 0 or 1, argument of StartFly
    int mNextAirAction;                // +0x14E4, next action in the air, 0 to 5
    // The names in this block and in the one at the end are the labels of the file read by Query.
    const db::Skill* mLaserID;         // +0x14E8
    const db::Skill* mTackleID;        // +0x14EC
    const db::Skill* mClawID;          // +0x14F0
    const db::Skill* mBreathID;        // +0x14F4
    const db::Skill* mFlareID;         // +0x14F8
    const db::Skill* mDamageCircleID;  // +0x14FC
    const db::Skill* mThunderBoltID;   // +0x1500
    const db::Skill* mThunderBoltPreID;  // +0x1504
    std::vector<int> mSkillList[2][3];  // +0x1508, "1stHoverSkill" to "3rdHoverSkill", "1stFlySkill" to "3rdFlySkill"
    int mSkillListIndex;               // +0x1550, index in mSkillList
    int mCameraActive;                 // +0x1554, the camera looks at the enemy
    int mLastHoverPointId;             // +0x1558, id of the hover point reached last
    float mHoverRate;                  // +0x155C, 0 to 1 on the way to the hover point
    atn::Vector3 mMoveDistance;        // +0x1560, distance to move
    const gs::MovePoint* mNearestHoverPoint;  // +0x156C, hover point nearest to the enemy
    const gs::MovePoint* mNextHoverPoint;     // +0x1570, hover point to fly to
    float mTurnStartRotation;           // +0x1574, rotation at the start of a turn
    float mTurnEndRotation;             // +0x1578, rotation at the end of a turn
    atn::Vector3 mMoveStart;            // +0x157C, start of a movement
    atn::Vector3 mMoveEnd;              // +0x1588, end of the movement
    int mMoveWithTurn;                  // +0x1594, the turn moves from mMoveStart to mMoveEnd
    int mBreathAfterTurn;               // +0x1598, a breath follows the turn
    atn::Vector3 mFlightStartPosition;  // +0x159C, position at the start of a flight
    std::vector<const gs::WarpPoint*> mHighInsideHoverPoint;  // +0x15A8
    std::vector<int> mHoverDirection;    // +0x15B4
    int mUnk15C0;                        // +0x15C0, 0x8029CBB8, only set by the constructor
    int mBreathTimer;                    // +0x15C4, frames of the breath
    int mBreathActive;                   // +0x15C8
    int mBreathHitId;                    // +0x15CC
    atn::Vector3 mBreathStart;           // +0x15D0
    atn::Vector3 mBreathRotation;        // +0x15DC, direction of the breath
    int mUnk15E8;                        // +0x15E8, never used
    std::vector<BreathHit> mBreathHits;  // +0x15EC
    const db::Skill* mChargeSkill;       // +0x15F8, skill that is charged
    int mChargeTimer;                    // +0x15FC, frames of the charge
    std::vector<ThunderBolt> mThunderBolts;  // +0x1600
    int mThunderBoltTimer;             // +0x160C, frames of the thunderbolts
    int mGroundTimer;                  // +0x1610, frames on the ground
    int mStunPhase;                    // +0x1614, index in mStunHPRate, second index of mSkillList
    int mUnk1618;                      // +0x1618, 0x8029CBEC, only cleared
    int mUnk161C;                      // +0x161C, 0x8029CBF0, only set by the constructor
    int mUnk1620;                      // +0x1620, 0x8029CBF4, only set by the constructor
    std::vector<float> mStunHPRate;    // +0x1624
    int mClawCount;                    // +0x1630, number of claw attacks
    int mTurnCount;                    // +0x1634, number of turns
    atn::Vector3 mCenterPoint;         // +0x1638
    int mHasOwnerDaemon;               // +0x1644, the file has an "OwnerDaemon"
    Em203GreaterDaemonRedMp* mOwnerDaemon;  // +0x1648
    Em203GreaterDaemonRedMp* mSubDaemon;    // +0x164C
    int mSecondHalf;                   // +0x1650, the second half of the battle has started
    int mSubDaemonCameraTimer;         // +0x1654, frames until the camera leaves mSubDaemon
    int mSubDaemonCameraDone;          // +0x1658, that is over
    int mArrivalDone;                  // +0x165C, the arrival is over
    int mLaserCount;                   // +0x1660, how often the lasers were shot
    int mHandledLaserCount;            // +0x1664, number of those that this console has shot too
    atn::EfpFile mUc015Efp;            // +0x1668, ef_uc015
    int mDeathStarted;                 // +0x1674, the death has started
    int mDeathCameraTimer;             // +0x1678, frames that the camera looks at the death
    atn::LH_Binary mParamFile;         // +0x167C, database/chara/special/db_em203_02_00.csv or another
    atn::MindowsScopePtr mMindows;     // +0x1684
    int mDebugDisp;                    // +0x1688, only cleared; the debug keys work while it is set
    float mHoverSpeed;                 // +0x168C
    float mBulletSpeed;                // +0x1690
    float mLimitAngle;                 // +0x1694, degrees
    int mAtackedMax;                   // +0x1698
    int mGunPerAttac;                  // +0x169C
    int mMagicPerAttack;               // +0x16A0
    int mStunTime;                     // +0x16A4, seconds
    int mGrandTime;                    // +0x16A8, seconds
    int mGrandAttackTime;              // +0x16AC
    int mGrandBreathTime;              // +0x16B0
    float mThunderBoltAreaRadius;      // +0x16B4
    int mThunderBoltMax;               // +0x16B8
    int mThunderBoltNum;               // +0x16BC
    int mThunderBrankTime;             // +0x16C0
    int mThunderChargeTime;            // +0x16C4
    int mThunderTimeLag;               // +0x16C8
    // +0x16CC: tail padding or an unused member
};

#endif  // EM203GREATERDAEMONREDMP_H
