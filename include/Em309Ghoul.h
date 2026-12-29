#pragma once
#ifndef EM309GHOUL_H
#define EM309GHOUL_H

#include "BattleTask.h"
#include "EnemyTask.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Xsca.h"
#include "atn/MindowsScopePtr.h"
#include "GameScene.h"
#include "atn/SoundHandle.h"
#include "atn/Vector2.h"
#include "atn/Vector3.h"

class GimmickCommon;
class PlayerTask;
struct CharaParam;

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1700 (operator new before 0x805A5710). Constructor 0x802FC850, destructor 0x802FCF50, vtable 0x80787C10.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em309Ghoul : public EnemyTask {
public:
    // Values of mRollGoal. Names descriptive.
    enum { ROLL_GOAL_BASE_POINT = 0, ROLL_GOAL_CENTER = 1, ROLL_GOAL_TARGET = 2 };
    // Values of mMoveState. Names descriptive.
    enum { MOVE_STATE_STAY = 0, MOVE_STATE_TO_BASE_POINT = 1, MOVE_STATE_AT_POINT = 2 };
    // Values of mActionMode, after those of CharaTask. Names descriptive, from the functions of the modes.
    enum {
        ACTION_MODE_SHAKE = 6,            // charges, then three rows of explosions
        ACTION_MODE_ATTACK_NORMAL_2 = 7,  // SKILL_ID_GHOUL_ALL_AROUND, only from the keyboard
        ACTION_MODE_ATTACK_LONG = 8,      // a line of explosions, SKILL_ID_GHOUL_SHOCK_WAVE; never started
        ACTION_MODE_JUMP_ATTACK = 9,      // with the right hand at the first player, SKILL_ID_GHOUL_BLOW_OFF
        ACTION_MODE_DAMAGE_ROLLING = 10,
        ACTION_MODE_ATTACK_ROLLING = 11,
        ACTION_MODE_FIT = 12,             // mFitTime
        ACTION_MODE_ROLL_WAIT = 13        // waits for mRollWait after the rolling
    };

    Em309Ghoul(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em309Ghoul();                                // slot 0  0x802FCF50
    virtual bool Query();                                 // slot 1  0x802FD134
    virtual void Execute();                               // slot 2  0x802FD328
    virtual void Draw();                                  // slot 3  0x80305BB8
    virtual void UpdateCollision();                       // slot 6  0x802FF604
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x802FDDAC
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x802FE3E4
    virtual void SetDead();                               // slot 15 0x802FF550
    virtual void InitDamageSphere();                      // slot 18 0x802FE630
    virtual void UpdateDamageSphere();                    // slot 19 0x802FF2E4
    virtual atn::Vector3 GetTargetPosition(int kind) const;  // slot 23 0x802FF4B4
    virtual void ControlDead();                           // slot 57 0x803012AC, the scene of the death

    void UpdateTarget();  // 0x802FF6C4, name descriptive: chooses the target and the hate of the players
    void UpdateMove();   // 0x802FF800, name descriptive: moves in CONTROL_MODE_ACTION, PROGRAM and POINT_MOVE
    void SelectAction();  // 0x802FFFF8, name descriptive: chooses the next move or attack
    void StartNormalAttack();  // 0x80300654, name descriptive: starts ACTION_MODE_ATTACK, SKILL_ID_GHOUL_ATTACK
    void StartShake();   // 0x8030073C, name descriptive: starts ACTION_MODE_SHAKE
    void StartJumpAttack();  // 0x803009F4, name descriptive: starts ACTION_MODE_JUMP_ATTACK
    void StartDamageRolling();  // 0x80300AD8, name descriptive: starts ACTION_MODE_DAMAGE_ROLLING
    void StartAttackRolling();  // 0x80300DF4, name descriptive: starts ACTION_MODE_ATTACK_ROLLING
    void StartFit();  // 0x803010BC, name descriptive: starts ACTION_MODE_FIT
    void StartRollWait();  // 0x80301200, name descriptive: starts ACTION_MODE_ROLL_WAIT
    void UpdateShake();  // 0x80301DDC, name descriptive: ACTION_MODE_SHAKE
    void UpdateAttackLong();  // 0x803026F0, name descriptive: ACTION_MODE_ATTACK_LONG
    void UpdateJumpAttack();  // 0x80302B84, name descriptive: ACTION_MODE_JUMP_ATTACK
    void UpdateDamageRolling();  // 0x80302F94, name descriptive: ACTION_MODE_DAMAGE_ROLLING, rolls after damage
    void UpdateAttackRolling();  // 0x803041C8, name descriptive: ACTION_MODE_ATTACK_ROLLING, rolls as an attack
    void UpdateFit();  // 0x80304718, name descriptive: ACTION_MODE_FIT, waits for mFitTime, then rolls to attack
    // 0x80304B40, name descriptive: is one of the two walls between this and the first player
    bool IsWallBeforePlayer();
    void UpdateExplosionRows();  // 0x80304FC0, name descriptive: three rows of explosions
    void CreateMindows();  // 0x803057A8, name descriptive: debug menu

    unsigned char mUnk14B0[0x14];   // +0x14B0, never used
    int mWallPointIds[2][2];        // +0x14C4, 0x802FCD8C, numbers of the points of mWallEnds
    int mPointIds[6];               // +0x14D4, 0x802FCE3C, numbers 1101 to 1106; never read
    CharaTask* mTarget;             // +0x14EC, 0x802FC880
    int mActionState;               // +0x14F0, 0x802FC890
    int mActionTimer;               // +0x14F4, 0x802FC894
    int mMoveState;                 // +0x14F8, 0x802FC898: MOVE_STATE_
    float mDamageSum;               // +0x14FC, 0x802FC89C
    int mBase[3];                   // +0x1500, numbers of the points "base1=" to "base3=" (0x802FCBC4)
    const gs::WarpPoint* mBasePoints[3];     // +0x150C, their points (0x802FCC84)
    const gs::WarpPoint* mCurrentBasePoint;  // +0x1518, one of mBasePoints (0x802FD298)
    int mSameBaseCount;                 // +0x151C, 0x802FC8A0, how often the base point stayed the same; never read
    int mStayTimer;                     // +0x1520, 0x802FC8A4
    int mWallCount;                     // +0x1524, 0x802FF708: frames that a wall is before the player
    atn::EfpFile mUc027aEfp;            // +0x1528, constructed at 0x802FC8A8
    atn::EfpFile mUc027cEfp;            // +0x1534, constructed at 0x802FC8B0
    atn::EfpFile mSk030aEfp;            // +0x1540, constructed at 0x802FC8B8
    atn::EffFile mSk030bEff;            // +0x154C, constructed at 0x802FC8C0
    atn::EfpFile mSk030bEfp;            // +0x1558, constructed at 0x802FC8C8
    atn::EfpFile mBu002Efp;             // +0x1564, constructed at 0x802FC8D0
    atn::EfpFile mBu004Efp;             // +0x1570, constructed at 0x802FC8D8
    atn::EfpFile mBu003Efp;             // +0x157C, constructed at 0x802FC8E0
    atn::EffFile mMb001cEff;            // +0x1588, constructed at 0x802FC8E8
    atn::EfpFile mBd001Efp;             // +0x1594, constructed at 0x802FC8F0
    atn::EfpFile mBs068Efp;             // +0x15A0, constructed at 0x802FC8F8
    atn::SoundHandle mUnk15AC;          // +0x15AC, constructed at 0x802FC900, never used
    int mDeadEfpWait;                   // +0x15B0, 0x802FC924
    int mEffectGroup;                   // +0x15B4, 0x802FC914
    bool mExplosionRowsActive;          // +0x15B8, 0x802FC930
    int mExplosionRowsTimer;            // +0x15BC, 0x802FC934
    unsigned char mUnk15C0[0x4];        // +0x15C0, never used
    bool mUnk15C4;                      // +0x15C4, 0x802FC938, never read
    int mAttackRollingNext;             // +0x15C8, 0x80300CFC: the attack rolling follows
    atn::Vector3 mRollRotation;         // +0x15CC, 0x802FE200
    atn::Vector3 mRollMove;             // +0x15D8, 0x80303594
    int mRollHitCount;                  // +0x15E4, 0x802FC93C: hits at the wall or turns while it rolls
    unsigned char mUnk15E8[0x4];        // +0x15E8, never used
    int mUnk15EC;                       // +0x15EC, 0x802FC940, never read
    int mAttackCount;                   // +0x15F0, 0x802FC944: 1 + actions since the last ACTION_MODE_FIT
    atn::Vector3 mHitRollMove;          // +0x15F4, 0x80303CD8: mRollMove after the last hit, only for the debug drawing
    const gs::WarpPoint* mCenterPoint;  // +0x1600, point 901 (0x802FCCF8)
    const gs::WarpPoint* mPoint1104;    // +0x1604, point 1104 (0x802FCEB8)
    atn::Vector3 mCenterPosition;       // +0x1608, 0x802FCD50
    GimmickCommon* mGimmick2058;        // +0x1614, gimmick 2058 (0x802FD2C0)
    atn::Vector3 mHitPosition;          // +0x1618, 0x80303CC0
    int mRollGoal;                      // +0x1624, 0x802FC948: ROLL_GOAL_
    int mBaseIndex;                     // +0x1628, 0x802FC94C
    unsigned char mUnk162C[0xC];        // +0x162C, never used
    atn::Vector2 mWallEnds[2][2];       // +0x1638, x and z of the ends of two walls (0x802FCDF8, 0x80304C10)
    CharaTask* mPlayerBehindWall;       // +0x1658, 0x80304CC4, set by IsWallBeforePlayer, never read
    unsigned char mUnk165C[0xC];        // +0x165C, never used
    bool mNoMove;                       // +0x1668, 0x802FC950: a base point is missing, it stays
    bool mWallPointMissing;             // +0x1669, 0x802FC954, the scene lacks a point of mWallPointIds; never read
    bool mHideDebugCircle;              // +0x166A, 0x802FC958: the center point 901 is missing
    CharaParam* mNormalParam;           // +0x166C, "em_dg010Boss" (0x802FCECC)
    CharaParam* mWeakParam;             // +0x1670, "em_dg010Boss_B" (0x802FCEE0)
    atn::LH_Xsca mCameraFiles[2];       // +0x1674, array built at 0x802FC95C
    bool mDeadKind;                     // +0x1684, 0x802FE51C: which of the two deaths and cameras
    float mCameraFrame;                 // +0x1688, 0x802FE528
    atn::MindowsScopePtr mMindows;      // +0x168C, destroyed at 0x802FCF98
    int mDebugDisp;                     // +0x1690, debug label "DebugDisp"
    float mBaseRadius;                  // +0x1694, debug label "BaseRadius"
    int mWaitTime;                      // +0x1698, debug label "WaitTime"
    int mStayTime;                      // +0x169C, debug label "StayTime"
    int mChargeTime;                    // +0x16A0, debug label "ChargeTime"
    float mShakeRot;                    // +0x16A4, debug label "ShakeRot"
    float mShakeGap;                    // +0x16A8, debug label "ShakeGap"
    float mShakeLength;                 // +0x16AC, debug label "ShakeLength"
    int mAllDirCharaNum;                // +0x16B0, debug label "AllDirCharaNum"
    float mUnk16B4;                     // +0x16B4, 0x802FC9D8, only set by the constructor
    float mAttackLenge;                 // +0x16B8, debug label "AttackLenge"
    float mDamageRollingSpeed;          // +0x16BC, debug label "DamageRollingSpeed"
    float mDamageRollingRot;            // +0x16C0, debug label "DamageRollingRot"
    float mAttackRollingSpeed;          // +0x16C4, debug label "AttackRollingSpeed"
    float mAttackRollingRot;            // +0x16C8, debug label "AttackRollingRot"
    int mAttackKey;                     // +0x16CC, debug label "AttackKey"
    int mRollTime;                      // +0x16D0, debug label "RollTime"
    int mAttackTime;                    // +0x16D4, debug label "AttackTime"
    int mRollWait;                      // +0x16D8, debug label "RollWait"
    int mFitTime;                       // +0x16DC, debug label "FitTime"
    float mColliRadius;                 // +0x16E0, debug label "ColliRadius"
    int mNoHitFrame;                    // +0x16E4, debug label "NoHitFrame"
    int mHitLag;                        // +0x16E8, debug label "HitLag"
    float mHeadSpeareRadius;            // +0x16EC, debug label "headSpeareRadius"
    float mHeadSpeareOfs;               // +0x16F0, debug label "headSpeareOfs"
    float mJumpTgtOfsetY;               // +0x16F4, debug label "JumpTgtOfsetY"
    int mWallCountMax;                  // +0x16F8, 0x802FCA1C
    // +0x16FC: tail padding or an unused member
};

#endif  // EM309GHOUL_H
