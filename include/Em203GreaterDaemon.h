#pragma once
#ifndef EM203GREATERDAEMON_H
#define EM203GREATERDAEMON_H

#include "EnemyTask.h"
#include "GameScene.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/Texture.h"
#include "atn/LH_Binary.h"
#include "atn/Matrix3x4.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"
#include "std/vector.h"

class PlayerTask;

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x19D0 (operator new before 0x805A59B4). Constructor 0x80287E7C, destructor 0x802883A4, vtable 0x807857E0.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em203GreaterDaemon : public EnemyTask {
public:
    // Values of mTargetLineType. Names descriptive.
    enum {
        TARGET_LINE_HATE = 0,
        TARGET_LINE_ARGANAN = 1,  // one line to mArganan
        TARGET_LINE_ALL = 2,      // a line to each player
        TARGET_LINE_PLAYER = 3    // one line to the player who draws the hate
    };
    // Values of mNextAirAction. Names descriptive, from what SelectAirAction starts.
    enum {
        AIR_ACTION_FLY = 0, AIR_ACTION_ABSORB = 1, AIR_ACTION_SKILL = 2, AIR_ACTION_NONE = 3,
        AIR_ACTION_SPECIAL_BREATH = 4
    };
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_AIR_WAIT = 6, ACTION_MODE_FLY = 7, ACTION_MODE_HOVER = 8, ACTION_MODE_FLARE = 9,
        ACTION_MODE_BREATH = 10, ACTION_MODE_LASER = 11, ACTION_MODE_ABSORB = 12, ACTION_MODE_TACKLE = 13,
        ACTION_MODE_GROUND_WAIT = 14, ACTION_MODE_CLAW = 15, ACTION_MODE_GROUND_TURN = 16, ACTION_MODE_TAKE_OFF = 17,
        ACTION_MODE_STUN = 18, ACTION_MODE_SILENCED = 19, ACTION_MODE_AIR_DAMAGE = 20,
        ACTION_MODE_SPECIAL_BREATH = 21
    };

    // Two effects that are loaded together, for the line and for the character. The name is descriptive.
    struct LineEffect {
        // 0x80288DD8
        bool IsLoading() { return mLineEff.IsLoading() || mTargetEff.IsLoading(); }

        atn::EffFile mLineEff;    // +0x00
        atn::EffFile mTargetEff;  // +0x0C
    };

    // Line from the head to a character, sizeof 0x74. The name is descriptive.
    struct TargetLine {
        TargetLine() : mIsAttackLine(0), mChara(0) {}

        void Clear();  // inlined at every use, the name is descriptive

        atn::Vector3 mDirection;       // +0x00
        atn::Matrix3x4 mTargetMatrix;  // +0x0C, at the character
        atn::Matrix3x4 mLineMatrix;    // +0x3C, at the head, scaled to the length
        int mIsAttackLine;             // +0x6C, IsAboutToAttack was true in the last frame
        CharaTask* mChara;             // +0x70, the character
    };

    Em203GreaterDaemon(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em203GreaterDaemon();                        // slot 0  0x802883A4
    virtual bool Query();                                 // slot 1  0x802885EC
    virtual void Execute();                               // slot 2  0x80288E38
    virtual void Draw();                                  // slot 3  0x80289974
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x80289978
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x80289C98
    virtual void InitDamageSphere();                      // slot 18 0x8028A024
    virtual void UpdateDamageSphere();                    // slot 19 0x8028A5D4
    virtual atn::Vector3 GetChantCountPos() const;        // slot 20 0x80291440
    virtual atn::Vector3 GetTargetPosition(int kind) const;  // slot 23 0x8028A97C
    virtual float GetConditionEffScale() const { return 5.0f; }  // slot 34 0x80293730
    // slot 48 0x802936B4
    virtual atn::Vector3 GetTacViewPosition() const { return mModel.GetNodeMatrix("neck")->GetTranslation(); }
    // slot 49 0x80293368
    virtual void GetMeteorShootPositions(atn::Vector3* positions, const atn::Vector3& shootDirection) const;
    virtual atn::Vector3 GetMeteorCameraTargetPosition(float rotationY) const;  // slot 50 0x8029350C
    virtual float GetMeteorCameraAddScale() const { return -6.0f; }  // slot 51 0x802936AC
    virtual atn::Vector3 GetKagenuiTargetPosition(const CharaTask* attacker) const;  // slot 52 0x8029358C
    virtual float GetKagenuiCameraAddScale() const { return 0.4f; }  // slot 53 0x802936A4
    virtual float GetKagenuiTargetRotate(const atn::Vector3& direction) const;  // slot 54 0x80293694
    virtual bool IsAboutToAttack();                       // slot 55 0x80289F98

    void SetMindows();  // removed by the linker, see the source

    // Methods, by address. The names are descriptive.
    // 0x8028AA38, name descriptive: moves along the curve through four points
    void MoveOnCurve(const atn::Vector3* points, float rate);
    // 0x8028ADF4, name descriptive: chooses the target and the lines to the characters
    void UpdateTarget();
    void FlyToNextPoint(int curve);        // 0x8028AFD8, name descriptive: flies to the next point of the route
    void SetMoveDistance(const atn::Vector3& moveDistance) { mMoveDistance = moveDistance; }  // inlined in Damaged
    void SelectAirAction();                // 0x8028B47C, name descriptive: chooses the next action in the air
    void SelectGroundAction(int force);    // 0x8028B75C, name descriptive: chooses the next action on the ground
    void UpdateFly();                      // 0x8028BFE0, name descriptive: ACTION_MODE_FLY: flies around
    void UpdateFlare();                    // 0x8028C834, name descriptive: ACTION_MODE_FLARE
    void UpdateBreath();                   // 0x8028CB38, name descriptive: ACTION_MODE_BREATH
    void UpdateLaser();                    // 0x8028CFE0, name descriptive: ACTION_MODE_LASER
    void UpdateAbsorb();  // 0x8028D5C8, name descriptive: ACTION_MODE_ABSORB: absorbs the HP of Arganan
    void UpdateTackle();                   // 0x8028DF34, name descriptive: ACTION_MODE_TACKLE
    void UpdateClaw();                     // 0x8028E1A0, name descriptive: ACTION_MODE_CLAW
    void UpdateGroundTurn();               // 0x8028E488, name descriptive: ACTION_MODE_GROUND_TURN
    void ControlTakeOff();  // inlined, the name is descriptive
    void UpdateStun();                     // 0x8028E800, name descriptive: ACTION_MODE_STUN
    void UpdateSilenced();  // 0x8028EDC4, name descriptive: ACTION_MODE_SILENCED: was silenced; a tackle follows
    void UpdateAirDamage();  // 0x8028EF20, name descriptive: ACTION_MODE_AIR_DAMAGE: was hit by a skill with tension
    void UpdateSpecialBreath();            // 0x8028F1D0, name descriptive: ACTION_MODE_SPECIAL_BREATH
    void StartAirWait();                   // 0x8028F4AC, name descriptive
    void StartFly();                       // 0x8028F560, name descriptive: starts ACTION_MODE_FLY
    void StartFlare();                     // 0x8028F8E4, name descriptive
    void StartBreath();                    // 0x8028F998, name descriptive
    void StartLaser();                     // 0x8028FA60, name descriptive
    void StartAbsorbArganan();             // 0x8028FB30, name descriptive: starts ACTION_MODE_ABSORB
    void StartTackle();                    // 0x8028FC28, name descriptive
    void StartClaw();                      // 0x8028FDB0, name descriptive
    void StartGroundTurn();                // 0x80290088, name descriptive: starts the turn on the ground
    void StartSpecialBreath();             // 0x8029055C, name descriptive
    // 0x80290674, name descriptive: rotation from a point before it to the target; not used
    void CalcBreathRotation();
    void ShootLasers();                    // 0x80290AB4, name descriptive: shoots one laser at every player
    // 0x8029101C, name descriptive: shoots one bullet of the special breath
    void ShootSpecialBreath(CharaTask* target, float angle);
    bool SetChargeSkill(const db::Skill* skill);  // 0x80291390, name descriptive: sets the skill that is charged
    bool UpdateCharge();                   // 0x802913B0, name descriptive: moves the charge on, true at the end
    void ClearTargetLines();               // 0x802914F8, name descriptive: clears mTargetLines
    // 0x802915F4, name descriptive: starts the line to one character
    void StartTargetLine(CharaTask* chara, int no, bool attack);
    void StartTargetLines();               // 0x8029207C, name descriptive: starts the lines for mTargetLineType
    void UpdateTargetLines();              // 0x802921F8, name descriptive: moves the lines
    bool FindNearFlyPoint();               // 0x80292C9C, name descriptive: finds the nearest point of mFlyPoint
    bool FindFarHoverPoint();              // 0x80292DB4, name descriptive: finds the farthest point of mHoverPoint

    // Inlined at every use, names descriptive.
    void ResetAction();
    void StartGroundWait();
    void StartTakeOff();
    void UpdateGroundWait();  // ACTION_MODE_GROUND_WAIT, inlined in Execute (0x80288E38), the name is descriptive
    bool CanStartAirDamage(int mode) const;
    bool IsWaitEnd();

    CharaTask* mTarget;                // +0x14B0
    int mActionState;                  // +0x14B4, step of the action
    int mActionTimer;                  // +0x14B8, frames of the step
    int mStepNo;                       // +0x14BC, index of mStepSkill
    int mNextAirAction;                // +0x14C0
    int mFirstFlightDone;              // +0x14C4, 1 after the first flight
    int mLowHp;                        // +0x14C8, 1 after the HP went below 10 percent
    const db::Skill* mLaserID;         // +0x14CC
    const db::Skill* mBreathID;        // +0x14D0
    const db::Skill* mFlareID;         // +0x14D4
    const db::Skill* mAbsorbSkill;     // +0x14D8
    const db::Skill* mTackleID;        // +0x14DC
    const db::Skill* mClawID;          // +0x14E0
    const db::Skill* mSpecialBreathID; // +0x14E4
    std::vector<const gs::WarpPoint*> mHoverPoint;  // +0x14E8
    std::vector<const gs::WarpPoint*> mFlyPoint;  // +0x14F4
    const gs::WarpPoint* mCenterPoint;  // +0x1500
    int mRoutePoint;                   // +0x1504, number of the point that is flown to
    int mPrevRoutePoint;               // +0x1508, number of the point before it
    int mNextRoutePoint;               // +0x150C, number of the point after it
    float mRouteRate;                  // +0x1510, 0 to 1 between two points
    float mFlownDistance;              // +0x1514
    float mFlyingDist;                 // +0x1518, a flight ends after this distance
    atn::Vector3 mMoveDistance;        // +0x151C, distance to move
    float mTurnAngle;                  // +0x1528, angle to turn
    const gs::WarpPoint* mFlightStartPoint;  // +0x152C
    const gs::WarpPoint* mFlightEndPoint;    // +0x1530
    float mTurnStartRotation;          // +0x1534, rotation at the start of a turn
    float mTurnEndRotation;            // +0x1538, rotation at the end of a turn
    int mGroundTimer;                  // +0x153C, frames on the ground
    int mCameraActive;                 // +0x1540, the camera looks at the enemy
    int mUnk1544;                      // +0x1544, 0x80287F04, only set by the constructor
    int mBreathTimer;                  // +0x1548, frames of the breath
    int mBreathActive;                 // +0x154C
    int mBreathHitId;                  // +0x1550
    int mUnk1554;                      // +0x1554, another hit id, never read
    float mTargetDistance;             // +0x1558, distance to the target
    atn::EfpFile mBs012aEfp;           // +0x155C, ef_bs012a
    atn::EffFile mBs012b01Eff;         // +0x1568, ef_bs012b_01
    atn::EfpFile mEv093Efp;            // +0x1574, ef_ev093
    atn::Matrix3x4 mBreathMatrix;      // +0x1580
    PlayerTask* mBulletTarget;         // +0x15B0, next target of the special breath
    float mBulletAngle;                // +0x15B4, angle of the next bullet
    atn::EfpFile mBs014aEfp;           // +0x15B8, ef_bs014a
    atn::EfpFile mUnk15C4;             // +0x15C4, constructed at 0x80287F34, never used
    const db::Skill* mChargeSkill;     // +0x15D0, skill that is charged
    int mChargeTimer;                  // +0x15D4, frames of the charge
    atn::EfpFile mMb005cEfp;           // +0x15D8, ef_mb005c
    float mUnk15E4;                    // +0x15E4, 0x80287F50, only set by the constructor
    unsigned char mUnk15E8[0x4];       // +0x15E8, never used
    std::vector<int> mStepSkill[5];    // +0x15EC, "1stStepSkill" to "5thStepSkill"
    int mStepSkillIndex;               // +0x1628, index in one of them
    int mAbsorbCount;                  // +0x162C, counts to mAbsorbNum
    CharaTask* mArganan;               // +0x1630
    atn::EfpFile mBs034cEfp;           // +0x1634, ef_bs034c
    int mTargetLineType;               // +0x1640, TARGET_LINE_, kind of the lines
    atn::Texture mUnk1644;   // +0x1644, constructed at 0x80287F84, never used
    TargetLine mTargetLines[6];        // +0x1674, lines to the characters
    LineEffect mIdleLineEffect;        // +0x192C, lines without an attack
    LineEffect mReadyLineEffect;       // +0x1944, lines before an attack
    LineEffect mAttackLineEffect;      // +0x195C, lines during an attack
    int mUnk1974;                      // +0x1974, 0x8028800C, only cleared
    atn::Vector3 mCenterPosition;      // +0x1978, position of point 1001
    atn::LH_Binary mParamFile;         // +0x1984, database/chara/special/db_em203_00_00.csv or another
    atn::MindowsScopePtr mMindows;     // +0x198C, destroyed at 0x802883EC
    int mDebugDisp;                    // +0x1990, debug label "DebugDisp"; draws the nearest point
    float mFlySpeed;                   // +0x1994
    float mHoverSpeed;                 // +0x1998
    float mBulletSpeed;                // +0x199C
    float mLimitAngle;                 // +0x19A0
    int mAngryAttachWaitTime;          // +0x19A4
    int mAbsorbTime;                   // +0x19A8
    int mAbsorbNum;                    // +0x19AC
    int mAbsorbValue;                  // +0x19B0
    int mStunTime;                     // +0x19B4
    int mStunAttackNum;                // +0x19B8
    int mBreathExplodeDelay;           // +0x19BC
    int mGrandTime;                    // +0x19C0
    int mGrandAttackTime;              // +0x19C4
    int mGrandBreathTime;              // +0x19C8
    // +0x19CC: tail padding or an unused member
};

#endif  // EM203GREATERDAEMON_H
