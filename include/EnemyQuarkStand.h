#pragma once
#ifndef ENEMYQUARKSTAND_H
#define ENEMYQUARKSTAND_H

#include "EnemyTask.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/LH_Xsca.h"
#include "atn/Matrix3x4.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"
#include "std/vector.h"

namespace gs {
struct NpcSetPoint;
}

namespace atn {
class Csv;
class D2A_Task;
}  // namespace atn

// sizeof 0x1CF0 (operator new before 0x805A5F30). Constructor 0x80345384, destructor 0x80354398, vtable 0x80789550.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class EnemyQuarkStand : public EnemyTask {
public:
    // Numbers of the skills. Names from the legend of the skill table in db_enemy_quark_stand.csv; those of 10 and 12
    // are descriptive.
    enum {
        SKILL_SINGLE_ATTACK = 1,        // 「通常攻撃」
        SKILL_DOUBLE_ATTACK = 2,        // 「連続攻撃」
        SKILL_TACKLE = 3,               // 「タックル」
        SKILL_BULLET_RAIN = 4,          // 「死の雨」
        SKILL_LASER = 5,                // 「レーザー」
        SKILL_HOMING = 6,               // 「ホーミング」
        SKILL_JUMP_AWAY = 7,            // 「距離を取る」
        SKILL_JUMP_NEAR = 8,            // 「距離を詰める」
        SKILL_THUNDER = 9,              // 「サンダー」
        SKILL_SHOCK_WAVE = 10,
        SKILL_JUMP_TO_STUCK_CHARA = 12
    };
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_LASER = 6, ACTION_MODE_SHOCK_WAVE = 7, ACTION_MODE_HOMING = 8, ACTION_MODE_SINGLE_ATTACK = 9,
        ACTION_MODE_DOUBLE_ATTACK = 10, ACTION_MODE_TACKLE = 11, ACTION_MODE_STICK_ATTACK = 12,
        ACTION_MODE_PAIR_MOTION = 13, ACTION_MODE_FALL = 14, ACTION_MODE_DOWN = 15, ACTION_MODE_BATTLE_END = 16,
        ACTION_MODE_BULLET_RAIN = 18, ACTION_MODE_JUMP = 19, ACTION_MODE_THUNDER_ATTACK = 20
    };
    // sizeof 0x60, constructor 0x8034585C.
    struct Unk14C8 {
        Unk14C8()
            : mUnk00(0), mUnk04(0), mUnk0C(), mUnk30(0), mUnk34(0), mUnk38(0), mUnk3C(0.0f), mUnk40(0), mUnk44(0.0f),
              mUnk48() {}

        int mUnk00;                 // +0x00, only set by the constructor
        int mUnk04;                 // +0x04, only set by the constructor
        int mUnk08;                 // +0x08, not initialised, never used
        int mUnk0C[8];              // +0x0C, only set by the constructor
        int mUnk2C;                 // +0x2C, not initialised, never used
        int mUnk30;                 // +0x30, only set by the constructor
        int mUnk34;                 // +0x34, only set by the constructor
        int mUnk38;                 // +0x38, only set by the constructor
        float mUnk3C;               // +0x3C, only set by the constructor
        int mUnk40;                 // +0x40, only set by the constructor
        float mUnk44;               // +0x44, only set by the constructor
        int mUnk48[6];              // +0x48, only set by the constructor
    };

    // Way of an attack that moves, sizeof 0x30, constructor 0x803458CC. All names are descriptive.
    struct AttackWay {
        atn::Vector3 mTarget;     // +0x00
        atn::Vector3 mRotation;   // +0x0C, rotation towards mTarget
        atn::Vector3 mDirection;  // +0x18, unit vector towards mTarget
        atn::Vector3 mStart;      // +0x24
    };

    // sizeof 0x18, constructor 0x803458C0.
    struct Unk1718 {
        Unk1718() : mUnk14(false) {}

        int mUnk00[5];  // +0x00, never used
        bool mUnk14;    // +0x14, only set by the constructor
    };

    // An explosion of the laser, sizeof 0x10. The name is descriptive.
    struct LaserExplosion {
        LaserExplosion() {}  // 0x803458DC

        float mTimer;               // +0x00
        atn::Vector3 mPosition;     // +0x04, passed to BattleTask::Explode at 0x80352588
    };

    // A thunder that falls down, sizeof 0x14. The name is descriptive.
    struct Thunder {
        Thunder() {}

        atn::Vector3 mPosition;  // +0x00
        float mTimer;            // +0x0C
        unsigned char mEffectStarted;  // +0x10
        unsigned char mEffectGroup;    // +0x11
    };

    EnemyQuarkStand(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~EnemyQuarkStand();                           // slot 0  0x80354398
    virtual bool Query();                                 // slot 1  0x80345BA8
    virtual void Execute();                               // slot 2  0x80346384
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x80346990
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x80346A34
    virtual void InitDamageSphere();                      // slot 18 0x80347218
    virtual void UpdateDamageSphere();                    // slot 19 0x803482DC
    virtual atn::Vector3 GetTargetPosition(int kind) const;  // slot 23 0x80348550
    virtual int IsAttackingFrame() const;                 // slot 28 0x80353DE8
    virtual void PlayModelEfp();                          // slot 36 0x80353F50
    virtual void StopModelEfp(unsigned int stop);         // slot 37 0x803540BC
    virtual bool GetWallSlashTarget(atn::Vector3& target) const;  // slot 42 0x80352EC8
    // slot 43 0x80352F88
    virtual boost::function<void(), std::allocator<void> > GetSpecialWallSlashFunc(CharaTask* chara);
    virtual atn::Vector3 GetMeteorCameraTargetPosition(float rotationY) const;  // slot 50 0x80354194
    virtual float GetMeteorCameraAddScale() const;        // slot 51 0x80354390
    virtual atn::Vector3 GetKagenuiTargetPosition(const CharaTask* attacker) const;  // slot 52 0x80354270
    virtual float GetKagenuiCameraAddScale() const;       // slot 53 0x80354388
    virtual float GetKagenuiTargetRotate(const atn::Vector3& direction) const;  // slot 54 0x80354378

    static void ReadNumbers(std::vector<int>& table, atn::Csv& csv);  // 0x803458EC, name descriptive
    void SelectAction();  // 0x80346D8C, name descriptive
    void StartAction(int action);  // 0x8034701C, name descriptive
    void UpdateColliCapsule();  // 0x803470F0, name descriptive
    void WalkToTarget();  // 0x80348568, name descriptive
    void SetLaserPosition(const atn::Vector3& position);  // 0x803489F4, name descriptive
    void UpdateLaser();  // 0x80348FF4, name descriptive
    void UpdateShockWave();  // 0x803494AC, name descriptive
    void UpdateHomingBullets();  // 0x80349BA0, name descriptive
    void UpdateSingleAttack();  // 0x8034A194, name descriptive
    void UpdateDoubleAttack();  // 0x8034A644, name descriptive
    void UpdateTackle();  // 0x8034AE48, name descriptive
    void UpdateStickAttack();  // 0x8034B8CC, name descriptive
    void MoveAttackWay(int isHorizontal);  // 0x8034C060, name descriptive
    void UpdateBulletRain();  // 0x8034C714, name descriptive
    void UpdateJump();   // 0x8034CF48, name descriptive
    void AddThunders();  // 0x8034D450, name descriptive
    void UpdateThunderAttack();  // 0x8034DA0C, name descriptive
    void UpdatePairMotion();  // 0x8034DE90, name descriptive
    void UpdateFall();   // 0x8034E898, name descriptive
    void UpdateDown();   // 0x8034EA50, name descriptive
    void UpdateBattleEnd();  // 0x8034ECE8, name descriptive
    void ResetAction();  // 0x8034F384, name descriptive
    void StartWait();    // 0x8034F41C, name descriptive
    void StartLaser();   // 0x8034F53C, name descriptive
    void StartShockWave();  // 0x8034F788, name descriptive
    void StartHomingBullets();  // 0x8034FB50, name descriptive
    void StartSingleAttack();  // 0x80350070, name descriptive
    void StartDoubleAttack();  // 0x80350464, name descriptive
    void StartTackle();  // 0x8035083C, name descriptive
    void StartStickAttack();  // 0x80350BF0, name descriptive
    void StartBulletRain();  // 0x80350F64, name descriptive
    void StartJumpToTarget(int isShort);  // 0x80351480, name descriptive
    void StartThunderAttack();  // 0x803519C4, name descriptive
    void StartPairMotion(CharaTask* chara, int kind);  // 0x80351AB8, name descriptive
    void StartBattleEnd();  // 0x803520D8, name descriptive
    void UpdateShockWaveHit();  // 0x8035223C, name descriptive
    void StartMotion(int motionNo, int loop, float speed);  // 0x803524AC, name descriptive
    void UpdateLaserExplosions();  // 0x803524E4, name descriptive
    void UpdateThunders();  // 0x803526A8, name descriptive
    void TurnToTargetAngle(float rate);  // 0x80352938, name descriptive
    void DamageGimmicks(int damage, float range, float angle, int isBreak);  // 0x80352C3C, name descriptive
    void HideDirectionUi();  // 0x80352EA4, name descriptive
    void CreateMindows();  // 0x80353370, name descriptive
    void UpdateStickChara();  // 0x8035359C, name descriptive
    void ReleaseCamera();  // 0x80353EE4, name descriptive
    void ReleaseStickChara();  // 0x80353F0C, name descriptive
    void StartAppearance();  // 0x80354110, name descriptive

    // Inlined, the names are descriptive.
    bool IsMotionFrame(float frame) const;
    float GetCenterDistance(const atn::Vector3& position) const;  // in SelectAction and UpdateStickChara
    void Fall();
    void SetWay(atn::Vector3 target);

    CharaTask* mTarget;                        // +0x14B0, 0x803453BC
    int mActionState;                          // +0x14B4, 0x803453C0
    int mActionTimer;                          // +0x14B8, 0x803453C4
    int mIsDefeated;                           // +0x14BC, 0x803453C8: 1 after its last hit point, no more damage
    int mAttackWaitTimer;                      // +0x14C0, 0x803453CC
    CharaTask* mManamia;                       // +0x14C4, 0x803453D0
    Unk14C8 mUnk14C8;                          // +0x14C8, constructed at 0x803453D4, never used
    // The skills and the tables come from the file of mParamFile; the names are the keys there (0x80345BA8).
    const db::Skill* mBurstSkill;                             // +0x1528, 0x803462B4
    const db::Skill* mLaserSkill;                             // +0x152C, 0x8034612C
    const db::Skill* mLaserExplodeSkill;                      // +0x1530, 0x80346158
    const db::Skill* mTackleSkill[2];                         // +0x1534, 0x80346184 and 0x80346198
    const db::Skill* mSonicSkill;                             // +0x153C, 0x803453E0
    const db::Skill* mHomingSkill;                            // +0x1540, 0x803461F0
    const db::Skill* mAttackSkill[2];                         // +0x1544, 0x8034621C and 0x80346230
    const db::Skill* mStickSkill;                             // +0x154C, 0x8034625C
    const db::Skill* mHoneSlashSkill;                         // +0x1550, 0x803453F0
    const db::Skill* mRainSkill[2];                           // +0x1554, indexed at 0x80346318; length up to the next
                                                              // known member
    const db::Skill* mThunderSkill;                           // +0x155C, 0x803462E0
    std::vector<int> mRangeTable[3][3];                       // +0x1560, numbers of the next actions by mode and range
                                                              // (0x80346EC0)
    int mMode;                                                // +0x15CC, 0 to 2, by the HP left (0x803465A4)
    int mShortRangeIndex;                                     // +0x15D0, 0x80345408
    int mMiddleRangeIndex;                                    // +0x15D4, 0x8034540C
    int mLongRangeIndex;                                      // +0x15D8, 0x80345410
    AttackWay mAttackWay;                                     // +0x15DC, constructed at 0x80345414
    atn::Vector3 mCenterPosition;                             // +0x160C, constructed at 0x8034541C
    atn::EfpFile mBd008bEfp;                                  // +0x1618, constructed at 0x80345424
    atn::EfpFile mBs072fEfp;                                  // +0x1624, constructed at 0x8034542C
    atn::EfpFile mBs070dEfp;                                  // +0x1630, constructed at 0x80345434
    atn::EfpFile mBs070aEfp;                                  // +0x163C, constructed at 0x8034543C
    atn::EffFile mBs070e01Eff;                                // +0x1648, constructed at 0x80345444
    atn::Vector3 mLaserDirection;                             // +0x1654, constructed at 0x8034544C
    atn::Matrix3x4 mLaserMatrix;                              // +0x1660, constructed at 0x80345454
    atn::EfpFile mBd009aEfp;                                  // +0x1690, constructed at 0x8034545C
    atn::EfpFile mBd009bEfp;                                  // +0x169C, constructed at 0x80345464
    atn::EfpFile mBs078cEfp;                                  // +0x16A8, constructed at 0x8034546C
    atn::EfpFile mBs080aEfp;                                  // +0x16B4, constructed at 0x80345474
    atn::EfpFile mBs058aEfp;                                  // +0x16C0, constructed at 0x8034547C
    atn::EfpFile mBs058cEfp;                                  // +0x16CC, constructed at 0x80345484
    bool mSonicActive;                                        // +0x16D8, 0x80345490
    float mSonicRadius;                                       // +0x16DC, 0x80345494
    atn::Vector3 mSonicPosition;                              // +0x16E0, constructed at 0x80345498
    int mSonicHitId;                                          // +0x16EC, 0x80349974
    CharaTask* mPairChara;                                    // +0x16F0, 0x80351AF8
    int mPairKind;                                            // +0x16F4, 0x80351AFC
    atn::Vector3 mPairRotation;                               // +0x16F8, constructed at 0x803454A0
    atn::LH_Xsca mCameraFile0;                                // +0x1704, constructed at 0x803454A8
    atn::LH_Xsca mCameraFile1;                                // +0x170C, constructed at 0x803454B0
    bool mPairCameraActive;                                   // +0x1714, 0x8034E6F0
    Unk1718 mUnk1718[8];                                      // +0x1718, constructed at 0x803454C0, never used
    atn::EffFile mBs051bEff;                                  // +0x17D8, constructed at 0x803454D4
    CharaTask* mStickChara;                                   // +0x17E4, 0x803454E4
    int mStickAttackedCount;                                  // +0x17E8, 0x803454EC
    bool mIsStickReleased;                                    // +0x17EC, 0x80350CE8
    int mStickDirection;                                      // +0x17F0, 0x803454F0
    atn::D2A_Task* mUiDirectionL;                             // +0x17F4, 0x8034577C
    atn::D2A_Task* mUiDirectionR;                             // +0x17F8, 0x80345798
    int mDownCount;                                           // +0x17FC, debug label "DownCount"
    int mStundUpDamageCount;                                  // +0x1800, debug label "StundUpDamageCount"
    int mDownHitCount;                                        // +0x1804, 0x803454FC
    bool mLeaderWasHigh;                                      // +0x1808, 0x80345500: the
                                                              // leader was at a height of 25 or more
    bool mIsAppearing;                                        // +0x1809, 0x80345504
    bool mWasJump;                                            // +0x180A, 0x80345508: the last
                                                              // action was the jump to the target
    bool mHasCamera;                                          // +0x180B, 0x8034550C
    atn::LH_Binary mParamFile;                                // +0x180C, constructed at 0x80345510
    int mDamagedCount;                                        // +0x1814, 0x80345518, hits before its defeat, never read
    int mGatheringBurstCount;                                 // +0x1818, debug label "GatheringBurstCount"
    atn::static_vector<LaserExplosion, 32> mLaserExplosions;  // +0x181C, count and items, constructed at 0x80345514
    int mLaserExplodeHitId;                                   // +0x1A20, 0x80349190
    int mLaserExplodeCount;                                   // +0x1A24, 0x80349180
    atn::static_vector<Thunder, 32> mThunders;                // +0x1A28, count and items, 0x8034D634
    atn::EfpFile mBs049eEfp;                                  // +0x1CAC, constructed at 0x80345534
    int mThunderExplodeCount;                                 // +0x1CB8, 0x80345538
    int mThunderNo;                                           // +0x1CBC, 0x80345540
    atn::MindowsScopePtr mMindows;                            // +0x1CC0, constructed at 0x80345544
    int mDebugDisp;                                           // +0x1CC4, debug label "DebugDisp"
    float mShockExpandSonicWave;                              // +0x1CC8, debug label "ShockExpandSonicWave"
    float mSonicRadiusMax;                                    // +0x1CCC, 0x80345574
    int mAttackWaitTime;                                      // +0x1CD0, debug label "AttackWaitTime"
    int mAttakedInStick;                                      // +0x1CD4, debug label "AttakedInStick"
    float mSwordDirectionLine;                                // +0x1CD8, debug label "SwordDirectionLine"
    int mSwordThrowTime;                                      // +0x1CDC, debug label "SwordThrowTime"
    float mShortRange;                                        // +0x1CE0, debug label "ShortRange"
    float mMiddleRange;                                       // +0x1CE4, debug label "MiddleRange"
    float mLongRange;                                         // +0x1CE8, debug label "LongRange"
    // +0x1CEC: tail padding or an unused member
};

#endif  // ENEMYQUARKSTAND_H
