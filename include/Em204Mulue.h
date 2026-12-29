#pragma once
#ifndef EM204MULUE_H
#define EM204MULUE_H

#include "EnemyTask.h"
#include "GameScene.h"
#include "atn/ColliCapsule.h"
#include "atn/Color.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/Matrix3x4.h"
#include "atn/MindowsScopePtr.h"
#include "atn/SoundHandle.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1860 (operator new before 0x805A553C). Constructor 0x802A4BBC, destructor 0x802A5054, vtable 0x80785D28.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em204Mulue : public EnemyTask {
public:
    // Values of mAttackType. Names descriptive, from the functions that they start.
    enum {
        ATTACK_NONE = 0, ATTACK_BITE = 1, ATTACK_CATCH = 2, ATTACK_PRESS = 3, ATTACK_TACKLE = 4, ATTACK_BACK_TACKLE = 5,
        ATTACK_SPIN = 6, ATTACK_SPIN_ONCE = 7
    };
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_MOVE = 6, ACTION_MODE_TACKLE = 7, ACTION_MODE_BACK_TACKLE = 8, ACTION_MODE_BITE = 9,
        ACTION_MODE_CATCH = 10, ACTION_MODE_HOLD = 11, ACTION_MODE_DRAIN = 12, ACTION_MODE_THROW = 13,
        ACTION_MODE_PRESS = 14, ACTION_MODE_BEFORE_SPIN = 15, ACTION_MODE_SPIN_BACK = 16, ACTION_MODE_SPIN = 17,
        ACTION_MODE_SPIN_TACKLE = 18, ACTION_MODE_SPIN_END = 19, ACTION_MODE_CATCH_MISS = 20, ACTION_MODE_STAGGER = 21,
        ACTION_MODE_DAMAGE = 22, ACTION_MODE_DOWN = 23, ACTION_MODE_THRUST = 24, ACTION_MODE_STAND = 25,
        ACTION_MODE_TURN = 26, ACTION_MODE_DEATH = 27
    };

    Em204Mulue(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em204Mulue();                                // slot 0  0x802A5054
    virtual bool Query();                                 // slot 1  0x802A51F4
    virtual void Execute();                               // slot 2  0x802A5A1C
    virtual void Draw();                                  // slot 3  0x802A6B90
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x802A6D58
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x802A6E80
    virtual void UpdateDamageSphere();                    // slot 19 0x802A7F9C
    virtual atn::Vector3 GetTargetPosition(int kind) const;  // slot 23 0x802A807C
    virtual int GetAttackedSpecialType(CharaTask* attacker);  // slot 24 0x802A8140
    virtual void StartAttackedSpecialType(int type, CharaTask* attacker);  // slot 25 0x802A8148
    virtual void StartGuarded(int noPush);                // slot 29 0x802A7118
    virtual void ControlDead();                           // slot 57 0x802AA89C

    void UpdateMove();                     // 0x802A711C, name descriptive: moves the character
    void SelectAction();                   // 0x802A74A4, name descriptive: chooses the next kind of attack
    void UpdatePartsColli();               // 0x802A7970, name descriptive: moves the capsules to their nodes
    void UpdateTackle();                   // 0x802A820C, name descriptive: ACTION_MODE_TACKLE
    void UpdateBackTackle();               // 0x802A8718, name descriptive: ACTION_MODE_BACK_TACKLE, tackle backwards
    void UpdateCatch();                    // 0x802A8BBC, name descriptive: ACTION_MODE_CATCH, catches a player
    void UpdateDrain();                    // 0x802A91D0, name descriptive: ACTION_MODE_DRAIN, drains the caught player
    void UpdateThrow();                    // 0x802A94C8, name descriptive: ACTION_MODE_THROW, throws the caught player
    void UpdatePress();                    // 0x802A97C8, name descriptive: ACTION_MODE_PRESS
    // 0x802A9ADC, name descriptive: stings, aimed at the players or in all directions
    void ShootStings(int aimed, int skipFriends);
    void UpdateSpinTackle();               // 0x802AA1B8, name descriptive: ACTION_MODE_SPIN_TACKLE
    void UpdateSpinBack();  // 0x802AA534, name descriptive: ACTION_MODE_SPIN_BACK, spins back to mHomePosition
    void StartTackle();                    // 0x802AABD8, name descriptive: starts ACTION_MODE_TACKLE
    void StartBackTackle();                // 0x802AAF2C, name descriptive: starts ACTION_MODE_BACK_TACKLE
    void StartBite();                      // 0x802AB280, name descriptive: starts ACTION_MODE_BITE
    void StartCatch();                     // 0x802AB354, name descriptive: starts ACTION_MODE_CATCH
    void StartPress();                     // 0x802AB42C, name descriptive: starts ACTION_MODE_PRESS
    void StartBeforeSpin(int next);        // 0x802AB510, name descriptive: starts ACTION_MODE_BEFORE_SPIN
    void StartSpin();                      // 0x802AB5E8, name descriptive: starts ACTION_MODE_SPIN, spin on the spot
    void StartSpinBack(int unused);        // 0x802AB794, name descriptive: starts ACTION_MODE_SPIN_BACK
    void StartStagger();                   // 0x802AB97C, name descriptive: starts ACTION_MODE_STAGGER
    void StartTurn(int unused);            // 0x802ABC50, name descriptive: starts ACTION_MODE_TURN
    void StartDeath();                     // 0x802ABF6C, name descriptive: starts ACTION_MODE_DEATH
    void StartSelectedAction();            // 0x802AC0E0, name descriptive: starts the attack of mAttackType

    // Inlined, names descriptive.
    void SetCapsuleEnable(int enable);
    void StartMotion(int motionNo, int loop, float speed);
    void ClearEffects();
    void ResetAction();
    void ReleaseTarget();
    void UpdateRelease();
    void StartDrain();
    void StartSpinEnd();
    void StartSpinTackle();
    void StartStand();
    void StartThrust();
    void StartDamage();
    void Move();
    void Turn();
    void SelectTacklePoint();
    void NextTacklePoint();
    float GetTargetAngle(const atn::Vector3& target) const;
    const atn::Vector3& GetHomePosition() const { return mHomePosition; }

    CharaTask* mTarget;                      // +0x14B0
    CharaTask* mThrustPlayer;                // +0x14B4, the player of ACTION_MODE_THRUST
    int mActionState;                        // +0x14B8, step of the action
    int mMoveTime;                           // +0x14BC, "MoveTime"
    int mActionTimer;                        // +0x14C0, frames since the start of the action
    int mHalfHPState;                        // +0x14C4, 1, 3 after half of the maximum HP was lost
    int mCatchDamage;                        // +0x14C8, damage while a player is caught
    int mAttackCount;                        // +0x14CC, number of bites, catches and presses
    int mDamageSum;                          // +0x14D0
    int mFirstTacklePointIndex;              // +0x14D4, first index in mTacklePoint
    int mTacklePointIndex;                   // +0x14D8, index in mTacklePoint, -1 for mHomePosition
    float mSpinTackleHpRate;                 // +0x14DC, "SpinTackleHpRate"
    int mSpinTackleCount;                    // +0x14E0, number of spin tackles
    int mSpinTackleMax;                      // +0x14E4, "SpinTackleMax"
    int mSpinCountSinceTackle;               // +0x14E8, number of other spins since the last spin tackle
    int mSpinTackleInterval;                 // +0x14EC, "SpinTackleInterval"
    int mSpinTackleRound;                    // +0x14F0
    int mAttackType;                         // +0x14F4, kind of attack, 1 to 7
    int mAfterSpinAction;                    // +0x14F8, what follows ACTION_MODE_BEFORE_SPIN
    atn::EfpFile mSk015aEfp;                 // +0x14FC, ef_sk015a
    atn::EffFile mSk002bEff;                 // +0x1508, ef_sk002b
    atn::EfpFile mSk008dEfp;                 // +0x1514, ef_sk008d
    atn::EfpFile mUc011Efp;                  // +0x1520, ef_uc011
    atn::EfpFile mCm009Efp;                  // +0x152C, ef_cm009
    atn::SoundHandle mSpinSound;             // +0x1538
    atn::static_vector<const gs::WarpPoint*, 16> mTacklePoint;  // +0x153C, "TacklePoint"
    atn::static_vector<const gs::WarpPoint*, 16> mSpinPoint;    // +0x1580, "SpinPoint"
    atn::Vector3 mHomePosition;              // +0x15C4, position of the first spin point
    float mMoveDistMax;                      // +0x15D0, "MoveDistMax"
    atn::Vector3 mGoalPosition;              // +0x15D4, destination
    int mUnk15E0;                            // +0x15E0, 0x802AB95C, only cleared
    int mAfterSpinTimer;                     // +0x15E4, frames since the last spin
    float mTurnFrame;                        // +0x15E8, frames left to turn, 2 degrees each
    int mTurnPositive;                       // +0x15EC, sign of the turn
    int mCameraActive;                       // +0x15F0, does the camera watch the death
    atn::Color mDefaultShellColor;           // +0x15F4, first color of the material em204_koura
    atn::Color mShellColor;                  // +0x1604, color of the material em204_koura
    atn::Matrix3x4 mCatchMatrix;             // +0x1614, node "catchpoint" without the scale
    CharaTask* mCaughtPlayer;                // +0x1644
    int mStaggerHitCount;                    // +0x1648, starts at 1, raised when a player hits the staggered enemy
    int mStaggTime;                          // +0x164C, "StaggTime"
    int mReleaseDamage;                      // +0x1650, "ReleaseDamage"
    atn::EfpFile mSc012Efp;                  // +0x1654, ef_sc012
    int mDownTime;                           // +0x1660, "DownTime"
    const db::Skill* mTackleID;              // +0x1664, "TackleID"
    const db::Skill* mBackID;                // +0x1668, "BackID"
    const db::Skill* mBiteID;                // +0x166C, "BiteID"
    const db::Skill* mPressID;               // +0x1670, "PressID"
    const db::Skill* mWaveID;                // +0x1674, "WaveID"
    const db::Skill* mStingID;               // +0x1678, "StingID"
    const db::Skill* mSpinTackleID;          // +0x167C, "SpinTackleID"
    int mStunFlag;                           // +0x1680, "StunFlag", local flag
    int mThrustFlag;                         // +0x1684, "ThrustFlag", local flag
    int mHintFlag;                           // +0x1688, "HintFlag", local flag
    atn::ColliCapsule mLeftArmCapsule;       // +0x168C
    atn::ColliCapsule mRightArmCapsule;      // +0x16E4
    atn::ColliCapsule mLeftLegCapsule;       // +0x173C
    atn::ColliCapsule mRightLegCapsule;      // +0x1794
    atn::ColliCapsule mTailCapsule;          // +0x17EC
    atn::LH_Binary mParamFile;               // +0x1844, the text file
    atn::MindowsScopePtr mMindows;           // +0x184C, folder "em204"
    int mDebugDisp;                          // +0x1850, debug label "DebugDisp"
    int mCommentary;                         // +0x1854, "Commentary"; allows mStunFlag and mThrustFlag
    int mToStaggTime;                        // +0x1858, debug label "ToStaggTime"
    // +0x185C: tail padding or an unused member
};

#endif  // EM204MULUE_H
