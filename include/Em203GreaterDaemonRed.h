#pragma once
#ifndef EM203GREATERDAEMONRED_H
#define EM203GREATERDAEMONRED_H

#include "EnemyTask.h"
#include "GameTask.h"
#include "atn/Color.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"
#include "std/vector.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x16D0 (operator new before 0x805A59E8). Constructor 0x80293738, destructor 0x80293BC8, vtable 0x80785978.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em203GreaterDaemonRed : public EnemyTask {
public:
    // Values of mNextAirAction. Names descriptive, from what SelectAirAction starts; 1 flies like AIR_ACTION_FLY, with
    // the second list of skills.
    enum {
        AIR_ACTION_FLY = 0, AIR_ACTION_SKILL = 2, AIR_ACTION_LAND = 4, AIR_ACTION_TAKE_OFF = 5, AIR_ACTION_TACKLE = 6
    };
    // Numbers of the skills. Names from the legend of the skill table in db_em203_01_00.csv.
    enum {
        SKILL_FLARE = 1,        // 「フレアラス」
        SKILL_BREATH = 2,       // 「ブレス」
        SKILL_HOMING = 3,       // 「ホーミング」, ACTION_MODE_LASER
        SKILL_THUNDERBOLT = 4,  // 「落雷」
        SKILL_TACKLE = 5        // 「突進爪」
    };
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_FLY = 6, ACTION_MODE_FLY_2 = 7, ACTION_MODE_FLARE = 8, ACTION_MODE_LASER = 9,
        ACTION_MODE_THUNDERBOLT = 10, ACTION_MODE_TACKLE = 11, ACTION_MODE_GROUND_WAIT = 12, ACTION_MODE_TAKE_OFF = 13,
        ACTION_MODE_CLAW = 14, ACTION_MODE_GROUND_TURN = 15, ACTION_MODE_BREATH = 16, ACTION_MODE_STUN = 17,
        ACTION_MODE_SILENCED = 19, ACTION_MODE_AIR_DAMAGE = 20, ACTION_MODE_THUNDERBOLT_TURN = 21,
        ACTION_MODE_DEATH_END = 22, ACTION_MODE_SPECIAL_ATTACKED = 23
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

    Em203GreaterDaemonRed(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em203GreaterDaemonRed();                     // slot 0  0x80293BC8
    virtual bool Query();                                 // slot 1  0x80293E30
    virtual void Execute();                               // slot 2  0x802946BC
    virtual void Draw();                                  // slot 3  0x80294F88
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x802956D8
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x80295988
    virtual void InitDamageSphere();                      // slot 18 0x80295BE4
    virtual void UpdateDamageSphere();                    // slot 19 0x80295DB8
    virtual atn::Vector3 GetChantCountPos() const;        // slot 20 0x8029BDC8
    virtual atn::Vector3 GetTargetPosition(int kind) const;  // slot 23 0x80296160
    virtual int GetAttackedSpecialType(CharaTask* attacker);  // slot 24 0x8029A564
    virtual void StartAttackedSpecialType(int type, CharaTask* attacker);  // slot 25 0x8029A580
    // This one first: weak functions are written in reverse order at the end of the file.
    // slot 48 0x8029CA84
    virtual atn::Vector3 GetTacViewPosition() const { return mModel.GetNodeMatrix("neck")->GetTranslation(); }
    virtual float GetSpecialAttackLimit() { return 100.0f; }  // slot 26 0x8029CA7C
    virtual float GetConditionEffScale() const { return 4.0f; }  // slot 34 0x8029CA74
    // slot 49 0x8029C728
    virtual void GetMeteorShootPositions(atn::Vector3* positions, const atn::Vector3& shootDirection) const;
    virtual atn::Vector3 GetMeteorCameraTargetPosition(float rotationY) const;  // slot 50 0x8029C8CC
    virtual float GetMeteorCameraAddScale() const { return -7.0f; }  // slot 51 0x8029CA6C
    virtual atn::Vector3 GetKagenuiTargetPosition(const CharaTask* attacker) const;  // slot 52 0x8029C94C
    virtual float GetKagenuiCameraAddScale() const { return 0.7f; }  // slot 53 0x8029CA64
    virtual float GetKagenuiTargetRotate(const atn::Vector3& direction) const;  // slot 54 0x8029CA54
    virtual bool IsAboutToAttack();                       // slot 55 0x8029C69C
    virtual void ControlDead();                           // slot 57 0x80299EF8
    virtual void UpdateBodyColli();                       // slot 60 0x802959EC, new, name descriptive

    // Methods, by address. The names are descriptive.
    void TurnToTarget();                   // 0x802953C8, name descriptive: turns to the target, 3 degrees per frame
    void MoveOnCurve(const atn::Vector3* points, float rate);  // removed by the linker, see the source
    void SelectAirAction();                // 0x80296268, name descriptive: chooses the next action in the air
    void SelectGroundAction(int force);    // 0x80296B8C, name descriptive: chooses the next action on the ground
    void MoveToPoint();  // inlined in Em203GreaterDaemonRed::UpdateFly, the name is descriptive
    void UpdateFly();  // 0x80296DB8, name descriptive: ACTION_MODE_FLY and ACTION_MODE_FLY_2: flies to mNextHoverPoint
    void SetMoveDistance(const atn::Vector3& moveDistance) { mMoveDistance = moveDistance; }  // inlined in Damaged
    void UpdateFlare();                    // 0x80297114, name descriptive: ACTION_MODE_FLARE
    void UpdateLaser();                    // 0x80297474, name descriptive: ACTION_MODE_LASER
    void UpdateThunderbolt();              // 0x8029795C, name descriptive: ACTION_MODE_THUNDERBOLT
    void UpdateTackle();                   // 0x80298580, name descriptive: ACTION_MODE_TACKLE
    void UpdateClaw();                     // 0x80298850, name descriptive: ACTION_MODE_CLAW
    void UpdateGroundTurn();               // 0x80298B10, name descriptive: ACTION_MODE_GROUND_TURN
    void UpdateBreath();                   // 0x80298E98, name descriptive: ACTION_MODE_BREATH
    void UpdateTakeOff();                  // 0x80299134, name descriptive: ACTION_MODE_TAKE_OFF: takes off
    void UpdateStun();                    // 0x802992F8, name descriptive: ACTION_MODE_STUN
    void UpdateSilenced();                 // 0x802995D4, name descriptive: ACTION_MODE_SILENCED: was silenced
    void UpdateAirDamage();  // 0x802997B8, name descriptive: ACTION_MODE_AIR_DAMAGE: was hit by a skill with tension
    // 0x80299A7C, name descriptive: ACTION_MODE_THUNDERBOLT_TURN: turn before the thunderbolts
    void UpdateThunderboltTurn();
    // 0x8029A0A8, name descriptive: ACTION_MODE_SPECIAL_ATTACKED: special attack of a player
    void UpdateSpecialAttacked();
    void StartFly(int type);               // 0x8029A674, name descriptive: starts ACTION_MODE_FLY or ACTION_MODE_FLY_2
    void StartTackle();                    // 0x8029A788, name descriptive
    void StartClaw();                      // 0x8029A928, name descriptive
    void StartGroundTurn();                // 0x8029AC1C, name descriptive: starts the turn on the ground
    void StartBreath();                    // 0x8029AF6C, name descriptive
    void StartThunderboltTurn();           // 0x8029B24C, name descriptive: starts the turn before the thunderbolts
    void StartDeath();                     // 0x8029B59C, name descriptive
    int UpdateBreathBullet();              // 0x8029B704, name descriptive: moves the breath on, 1 at the end
    void ShootLasers();                    // 0x8029BE7C, name descriptive: shoots one laser at every player
    int FindNearHoverPoint(int unused);    // 0x8029C564, name descriptive: finds the hover point nearest to the enemy
    void SetMindows();                     // removed by the linker, see the source

    // Inlined at every use, names descriptive.
    void ResetAction();
    void StartWait();
    void StartGroundWait();
    void StartTakeOff();
    void StartThunderBolt(int motionNo);
    bool IsChargeEnd();
    float GetTargetAngle() const;
    int SelectFarPoint();
    void MoveHeight();

    CharaTask* mTarget;              // +0x14B0
    int mActionState;                // +0x14B4, step of the action
    int mActionTimer;                // +0x14B8, frames of the step
    int mUnk14BC;                    // +0x14BC, 0x80293798, only set by the constructor
    int mSkillListNo;                // +0x14C0, 0 or 1, argument of StartFly
    int mNextAirAction;              // +0x14C4, next action in the air, 0 to 6
    int mLvDown;                     // +0x14C8, 1 after the level went down; index of the skills:
                                     // 0 with wings, 1 without
    int mLevelOfsBefore;             // +0x14CC, names in this block are the labels of the file read by Query
    int mLevelOfsAfter;              // +0x14D0
    const db::Skill* mLaserID[2];         // +0x14D4
    const db::Skill* mTackleID[2];        // +0x14DC
    const db::Skill* mClawID[2];          // +0x14E4
    const db::Skill* mBreathID[2];        // +0x14EC
    const db::Skill* mFlareID[2];         // +0x14F4
    const db::Skill* mThunderBoltID[2];   // +0x14FC
    std::vector<int> mSkillList[2];  // +0x1504, "FlySkill" and "GroundSkill"
    int mSkillListIndex;             // +0x151C, index in mSkillList
    int mAirActionWait;              // +0x1520, counted down every frame
    int mCameraActive;               // +0x1524, the camera looks at the enemy
    int mLastHoverPointId;           // +0x1528, id of the hover point reached last
    float mHoverRate;                // +0x152C, 0 to 1 on the way to the hover point
    atn::Vector3 mMoveDistance;      // +0x1530, distance to move
    const gs::MovePoint* mNearestHoverPoint;  // +0x153C, hover point nearest to the enemy
    const gs::MovePoint* mNextHoverPoint;     // +0x1540, hover point to fly to
    float mTurnStartRotation;           // +0x1544, rotation at the start of a turn
    float mTurnEndRotation;             // +0x1548, rotation at the end of a turn
    atn::Vector3 mFlightStartPosition;  // +0x154C, position at the start of a flight
    atn::Vector3 mCenterPoint;          // +0x1558
    std::vector<const gs::WarpPoint*> mHighInsideHoverPoint;  // +0x1564
    std::vector<int> mHoverDirection;  // +0x1570
    int mUnk157C;                    // +0x157C, 0x802937F8, only set by the constructor
    int mBreathTimer;                // +0x1580, frames of the breath
    int mBreathActive;               // +0x1584
    int mBreathHitId;                // +0x1588
    atn::Vector3 mBreathStart;       // +0x158C
    atn::Vector3 mBreathRotation;    // +0x1598, direction of the breath
    int mUnk15A4;                    // +0x15A4, never used
    std::vector<BreathHit> mBreathHits;  // +0x15A8
    const db::Skill* mChargeSkill;   // +0x15B4, skill that is charged
    int mChargeTimer;                // +0x15B8, frames of the charge
    atn::EfpFile mLaserChargeEfp;    // +0x15BC, never loaded
    atn::EfpFile mLaserEfp;          // +0x15C8, never loaded
    std::vector<ThunderBolt> mThunderBolts;  // +0x15D4
    int mThunderBoltTimer;           // +0x15E0, frames of the thunderbolts
    atn::EfpFile mBs049eEfp;         // +0x15E4, ef_bs049e
    atn::EfpFile mUnk15F0;           // +0x15F0, never used
    int mGroundTimer;                // +0x15FC, frames on the ground
    int mUnk1600;                    // +0x1600, 0x80293848, only set by the constructor
    int mUnk1604;                    // +0x1604, 0x8029384C, only set by the constructor
    int mUnk1608;                    // +0x1608, 0x80293850, only set by the constructor
    int mUnk160C;                    // +0x160C, 0x80293854, only set by the constructor
    std::vector<float> mStunHPRate;     // +0x1610
    std::vector<float> mRecoverHPRate;  // +0x161C
    int mUnk1628;                      // +0x1628, never used
    atn::EfpFile mMb005cEfp;           // +0x162C, ef_mb005c
    CharaTask* mSpecialAttacker;       // +0x1638, attacker of the special attack
    atn::Vector3 mDeathStartPosition;  // +0x163C, position at the start of the death
    atn::Vector3 mDeathEndPosition;    // +0x1648, ground below it
    atn::Vector3 mPoint600Position;    // +0x1654, position of point 600, or 0; never read
    atn::LH_Binary mParamFile;         // +0x1660, database/chara/special/db_em203_00_00.csv or another
    atn::MindowsScopePtr mMindows;     // +0x1668
    int mDebugDisp;                    // +0x166C, only cleared; the member after the menu folder,
                                       // as in the sister classes
    float mHoverSpeed;                 // +0x1670
    float mBulletSpeed;                // +0x1674
    float mLimitAngle;                 // +0x1678, degrees
    int mStunTime;                     // +0x167C, seconds
    int mGrandTime;                    // +0x1680
    int mGrandAttackTime;              // +0x1684
    int mGrandBreathTime;              // +0x1688
    float mThunderBoltAreaRadius;      // +0x168C
    int mThunderBoltMax;               // +0x1690
    int mThunderBoltNum;               // +0x1694
    int mThunderBrankTime;             // +0x1698
    int mThunderChargeTime;            // +0x169C
    int mThunderTimeLag;               // +0x16A0
    int mPlayerHateValueSky;           // +0x16A4
    int mPlayerHateValueGrand;         // +0x16A8
    int mPlayerHateValueAttHate;       // +0x16AC
    float mPlayerHateRatioSky;         // +0x16B0
    float mPlayerHateRatioGrand;       // +0x16B4
    float mPlayerHateRatioAttHate;     // +0x16B8
    float mRecoverHPRateForStun;       // +0x16BC
    atn::Color mLvDownColor;           // +0x16C0, color of the materials while mLvDown is 1
};

#endif  // EM203GREATERDAEMONRED_H
