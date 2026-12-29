#pragma once
#ifndef ENEMYQUARKSECOND_H
#define ENEMYQUARKSECOND_H

#include "EnemyTask.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/Matrix3x4.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"
#include "std/vector.h"

class Bullet;
class EnemyQuarkStand;
class PlayerTask;

namespace gs {
struct NpcSetPoint;
}

namespace atn {
class Csv;
}

// sizeof 0x1788 (operator new before 0x805A5F98). Constructor 0x803388A4, destructor 0x8034515C, vtable 0x80789388.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class EnemyQuarkSecond : public EnemyTask {
public:
    // Values of mBarrierState. Names descriptive.
    enum {
        BARRIER_NONE = 0,
        BARRIER_ACTIVE = 1,
        BARRIER_DEFEATED = 2  // the HP are used up
    };
    // Numbers of the skills. Names from the legend of the skill table in db_enemy_quark_second.csv; those of 6 to 9 are
    // descriptive, from the functions that they start.
    enum {
        SKILL_SWORD_ATTACK = 1,     // 「縦斬り」
        SKILL_PIERCE = 2,           // 「突き」
        SKILL_BULLET_RAIN = 3,      // 「死の雨」
        SKILL_LASER = 4,            // 「レーザー」
        SKILL_HOMING_SWORD = 5,     // 「魔剣」
        SKILL_SHOCK_WAVE = 6,
        SKILL_BURST = 7,
        SKILL_GATHERING_BURST = 8,
        SKILL_BARRIER = 9
    };
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_LASER = 6, ACTION_MODE_SHOCK_WAVE = 7, ACTION_MODE_HOMING_SWORD = 8, ACTION_MODE_SWORD_ATTACK = 9,
        ACTION_MODE_PIERCE = 10, ACTION_MODE_BARRIER = 11, ACTION_MODE_FALL = 12, ACTION_MODE_DOWN = 13,
        ACTION_MODE_BURST = 14, ACTION_MODE_BULLET_RAIN = 15, ACTION_MODE_GATHERING_BURST = 16, ACTION_MODE_END = 17
    };

    // Way of an attack that moves, sizeof 0x30. The constructor 0x80338D04 is made by the compiler. The
    // names of the type and the members are descriptive.
    struct AttackWay {
        atn::Vector3 mTarget;     // +0x00
        atn::Vector3 mRotation;   // +0x0C, rotation towards mTarget
        atn::Vector3 mDirection;  // +0x18, unit vector towards mTarget
        atn::Vector3 mStart;      // +0x24
    };

    EnemyQuarkSecond(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~EnemyQuarkSecond();                          // slot 0  0x8034515C
    virtual bool Query();                                 // slot 1  0x80338FD0
    virtual void Execute();                               // slot 2  0x80339760
    virtual void ControlMotion();                         // slot 7  0x8033C364
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x80339F8C
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x8033A154
    // slot 17 0x80344BD8
    virtual int GetMagicGuardType(CharaTask* attacker, const db::Skill* skill,
                                  const atn::Vector3& position, const atn::Vector3& direction) const;
    virtual void InitDamageSphere();                      // slot 18 0x8033ACB0
    virtual void UpdateDamageSphere();                    // slot 19 0x8033BD74
    virtual atn::Vector3 GetTargetPosition(int kind) const;  // slot 23 0x8033BFE8
    virtual int GetAttackedSpecialType(CharaTask* attacker);  // slot 24 0x80344BF4
    virtual void StartAttackedSpecialType(int type, CharaTask* attacker);  // slot 25 0x80344C1C
    virtual int IsAttackingFrame() const;                 // slot 28 0x80344AB8
    virtual atn::Vector3 GetKagenuiTargetPosition(const CharaTask* attacker) const;  // slot 52 0x80344E88
    virtual float GetKagenuiCameraAddScale() const;       // slot 53 0x80345154

    // 0x80338D14, name descriptive: reads numbers up to the first 0
    static void ReadNumbers(std::vector<int>& table, atn::Csv& csv);
    void SelectAction();                           // 0x8033A7A0, name descriptive: chooses the next action
    // 0x8033AB88, name descriptive: moves the collision capsule in front of the character
    void UpdateColliCapsule();
    void UpdateMove();                             // 0x8033C000, name descriptive: walks
    void UpdateFollow();                           // 0x8033C3D8, name descriptive: follows the target
    void UpdateLaser();                            // 0x8033C490, name descriptive
    void UpdateShockWave();                        // 0x8033D040, name descriptive
    void UpdateSwordAttack();                      // 0x8033D750, name descriptive: attack with the sword
    void UpdateBurst();                            // 0x8033DB8C, name descriptive
    void UpdatePierce();                           // 0x8033E058, name descriptive
    // 0x8033E8D4, name descriptive: a frame of the jump to mAttackWay.mTarget
    void UpdateJump(int isHorizontal, const atn::Vector3& target, float height);
    void UpdateHomingSword();                      // 0x8033EF90, name descriptive
    void UpdateBulletRain();                       // 0x8033F7FC, name descriptive
    void DrawInBullet(Bullet* bullet, const atn::Vector3& position);  // 0x803402C0, name descriptive
    void UpdateGatheringBurst();  // 0x803405C0, name descriptive: takes the bullets of the players and throws them back
    void UpdateFall();  // 0x80340E54, name descriptive: updates ACTION_MODE_FALL
    void UpdateDown();                             // 0x8034100C, name descriptive
    void UpdateEnd();                              // 0x803412AC, name descriptive: end of the battle
    void UpdateBarrier();                          // 0x80341BEC, name descriptive
    void ResetAction();                            // 0x80341E14, name descriptive: clears the state of the action
    void StartWait();                              // 0x80341EE4, name descriptive: waits for the next action
    void StartLaser();                             // 0x80342004, name descriptive: starts ACTION_MODE_LASER
    void StartShockWave();  // 0x8034228C, name descriptive: starts ACTION_MODE_SHOCK_WAVE
    void StartHomingSword();  // 0x80342674, name descriptive: starts ACTION_MODE_HOMING_SWORD
    void StartSwordAttack();  // 0x80342BC8, name descriptive: starts ACTION_MODE_SWORD_ATTACK
    void StartBurst();  // 0x80342FB4, name descriptive: starts ACTION_MODE_BURST
    void StartPierce();  // 0x8034315C, name descriptive: starts ACTION_MODE_PIERCE
    void StartBulletRain();  // 0x803435B8, name descriptive: starts ACTION_MODE_BULLET_RAIN
    void StartGatheringBurst();  // 0x80343B0C, name descriptive: starts ACTION_MODE_GATHERING_BURST
    void StartBarrier();  // 0x80344060, name descriptive: starts ACTION_MODE_BARRIER
    void UpdateShockWaveHit();  // 0x803441AC, name descriptive: the shock wave grows
    void StartMotion(int motionNo, int loop, float speed);  // 0x8034441C, name descriptive
    // 0x80344454, name descriptive: damages the gimmicks near this character
    void DamageGimmicks(int damage, float range, float angle, int isBreak);
    // 0x803446BC, name descriptive: is the position far from the middle of the room
    bool IsFarFromRoomCenter(const atn::Vector3& position) const;
    void SetLocalFlagOnce(int flag, int value);    // 0x8034472C, name descriptive: sets a local flag that is not set
    void CreateMindows();                          // 0x80344780, name descriptive: debug menu
    void UpdateHate();                             // 0x803449AC, name descriptive: hate of the players
    void ReleaseCamera();                          // 0x80344BB4, name descriptive: gives the camera back
    void StartAppearance();                        // 0x80344DF4, name descriptive

    // Inlined, the names are descriptive.
    bool IsMotionFrame(float frame) const;
    bool IsMotionFrame(float start, float end) const;
    void Turn(const atn::Vector3& target);
    void Turn(const CharaTask* target);
    void SetWay(atn::Vector3 target);
    void Fall();
    void StartDown();

    CharaTask* mTarget;                    // +0x14B0, 0x803388E8
    int mActionState;                      // +0x14B4, 0x803388F8, step of the action
    int mActionTimer;                      // +0x14B8, 0x803388FC, frames of the action or of the step
    int mBarrierState;                     // +0x14BC, 0x80338900, BARRIER_
    int mAttackWaitTimer;                  // +0x14C0, 0x80338904, frames since the last action
    PlayerTask* mYuris;                    // +0x14C4, 0x80338908
    bool mYurisChants;                     // +0x14C8, 0x8033890C: mYuris chants db::SKILL_ID_BIG_BANG
    // The skills and the tables come from the file of mParamFile; the names are the keys there (0x80338FD0).
    const db::Skill* mBurstSkill;          // +0x14CC, 0x803395F8
    const db::Skill* mLaserSkill;          // +0x14D0, 0x8033951C
    const db::Skill* mPierceSkill;         // +0x14D4, 0x80339548
    const db::Skill* mSonicSkill;          // +0x14D8, 0x80338910
    const db::Skill* mSwordSkill;          // +0x14DC, 0x803395A0
    const db::Skill* mAttackSkill;         // +0x14E0, 0x803395CC
    const db::Skill* mRainSkill[2];        // +0x14E4, indexed at 0x80339668; length up to the next known member
    std::vector<int> mRangeTable[3][3];    // +0x14EC, numbers of the next actions by mode and range (0x8033A8FC)
    int mMode;                             // +0x1558, 0x80338918, 0 to 2, by the HP left (0x80339B04)
    int mShortRangeIndex;                  // +0x155C, 0x80338920
    int mMiddleRangeIndex;                 // +0x1560, 0x80338924
    int mLongRangeIndex;                   // +0x1564, 0x80338928
    AttackWay mAttackWay;                  // +0x1568, constructed at 0x8033892C
    atn::Vector3 mCenterPosition;          // +0x1598, constructed at 0x80338934
    atn::EfpFile mBs072fEfp;               // +0x15A4, constructed at 0x8033893C
    atn::EfpFile mBs054dEfp;               // +0x15B0, constructed at 0x80338944
    atn::EfpFile mBs054aEfp;               // +0x15BC, constructed at 0x8033894C
    atn::EffFile mBs054e01Eff;             // +0x15C8, constructed at 0x80338954
    atn::Vector3 mLaserDirection;          // +0x15D4, constructed at 0x8033895C
    atn::Matrix3x4 mLaserMatrix;           // +0x15E0, constructed at 0x80338964
    atn::EfpFile mBu040aEfp;               // +0x1610, constructed at 0x8033896C
    atn::EfpFile mBu040hEfp;               // +0x161C, constructed at 0x80338974
    bool mBarrierDone;                     // +0x1628, 0x80338978
    atn::EfpFile mBs058aEfp;               // +0x162C, constructed at 0x80338980
    atn::EfpFile mBs058cEfp;               // +0x1638, constructed at 0x80338988
    bool mSonicActive;                     // +0x1644, 0x80338994
    float mSonicRadius;                    // +0x1648, 0x80338998
    atn::Vector3 mSonicPosition;           // +0x164C, constructed at 0x8033899C
    int mSonicHitId;                       // +0x1658, 0x8033D524
    int mExtraActionNext;                  // +0x165C, 0x803389A0: the skill of mExtraActionKind follows
    int mExtraActionKind;                  // +0x1660, 0x803389A8: 0 = SKILL_HOMING_SWORD, 1 = SKILL_BULLET_RAIN
    int mAttackCount;                      // +0x1664, 0x803389AC
    atn::EffFile mBs051bEff;               // +0x1668, constructed at 0x803389B0
    atn::EfpFile mBd008dEfp;               // +0x1674, constructed at 0x803389B8
    atn::EfpFile mBu047bEfp;               // +0x1680, constructed at 0x803389C0
    atn::EfpFile mBu047cEfp;               // +0x168C, constructed at 0x803389C8
    atn::EfpFile mBs079bEfp;               // +0x1698, constructed at 0x803389D0
    int mDownCount;                        // +0x16A4, debug label "DownCount"
    int mStundUpDamageCount;               // +0x16A8, debug label "StundUpDamageCount"
    int mDownHitCount;                     // +0x16AC, 0x803389EC
    bool mUnk16B0;                         // +0x16B0, 0x803389F0, only set by the constructor
    bool mGatheringBurstNext;              // +0x16B1, 0x803389F4
    bool mUnk16B2;                         // +0x16B2, 0x803389F8, never read
    bool mUnk16B3;                         // +0x16B3, 0x803389FC, never read
    bool mIsAppearing;                     // +0x16B4, 0x80338A00
    atn::LH_Binary mParamFile;             // +0x16B8, constructed at 0x80338A04
    int mBarrierHp;                        // +0x16C0, 0x80339688, left of mBarrierHpMax
    int mBarrierHpMax;                     // +0x16C4, 0x80339164, key "BarrierHp" of the file, 1/5 of the HP without it
    int mBurstHitCount;                    // +0x16C8, 0x80338A10: hits since the last burst
    int mGatheringBurstCount;              // +0x16CC, debug label "GatheringBurstCount"
    int mGatheringTime;                    // +0x16D0, 0x80338A1C
    // +0x16D4, skills of the bullets that were taken, 0x803403AC
    atn::static_vector<const db::Skill*, 32> mTakenBulletSkills;
    EnemyQuarkStand* mThird;               // +0x1758, 0x80338A24, enemy with the script id "ThirdScriptId"
    atn::MindowsScopePtr mMindows;         // +0x175C, constructed at 0x80338A2C
    int mDebugDisp;                        // +0x1760, debug label "DebugDisp"
    float mShockExpandSonicWave;           // +0x1764, debug label "ShockExpandSonicWave"
    float mSonicRadiusMax;                 // +0x1768, 0x80338A5C
    int mAttackWaitTime;                   // +0x176C, debug label "AttackWaitTime"
    int mAttakedInStick;                   // +0x1770, debug label "AttakedInStick"
    float mSwordDirectionLine;             // +0x1774, debug label "SwordDirectionLine"
    int mSwordThrowTime;                   // +0x1778, debug label "SwordThrowTime"
    float mShortRange;                     // +0x177C, debug label "ShortRange"
    float mMiddleRange;                    // +0x1780, debug label "MiddleRange"
    float mLongRange;                      // +0x1784, debug label "LongRange"
};

#endif  // ENEMYQUARKSECOND_H
