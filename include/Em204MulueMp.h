#pragma once
#ifndef EM204MULUEMP_H
#define EM204MULUEMP_H

#include "GameScene.h"
#include "SpecialEnemyBase.h"
#include "atn/ColliCapsule.h"
#include "atn/Color.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/SoundHandle.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1860 (operator new before 0x805A55A4). Constructor 0x802B23E8, destructor 0x802B73FC, vtable 0x80786204.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em204MulueMp : public SpecialEnemyBase {
public:
    // Values of mAttackType. Names descriptive, from the functions that they start.
    enum { ATTACK_NONE = 0, ATTACK_BITE = 1, ATTACK_PRESS = 2, ATTACK_SPIN = 3, ATTACK_SPIN_ONCE = 4 };
    // Values of mColorType. Names descriptive.
    enum { COLOR_NORMAL = 0, COLOR_RED = 1, COLOR_BLUE = 2 };
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_MOVE = 6, ACTION_MODE_BITE = 7, ACTION_MODE_PRESS = 8, ACTION_MODE_BEFORE_SPIN = 9,
        ACTION_MODE_SPIN = 10, ACTION_MODE_SPIN_STING = 11, ACTION_MODE_ICE_SPIN = 12, ACTION_MODE_SPIN_TACKLE = 13,
        ACTION_MODE_SPIN_TACKLE_SHOOT = 14, ACTION_MODE_SPIN_END = 15, ACTION_MODE_TURN = 16, ACTION_MODE_DEATH = 17
    };

    // Written by slot 66 and read by slot 67, sizeof 0x10. The name is descriptive.
    struct MulueSyncState : public SyncState {
        short mColorType;        // +0x08, mColorType
        short mCapsuleActive;    // +0x0A, mCapsuleActive
        short mSecondHalfMusic;  // +0x0C, mSecondHalfMusic
    };

    Em204MulueMp(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em204MulueMp() {}                            // slot 0  0x802B73FC
    virtual bool Query();                                 // slot 1  0x802B28BC
    virtual void Execute();                               // slot 2  0x802B2F64
    virtual void Draw();                                  // slot 3  0x802B3248
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x802B3498
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x802B3534
    virtual void UpdateDamageSphere();                    // slot 19 0x802B5134
    virtual atn::Vector3 GetTargetPosition(int kind) const;  // slot 23 0x802B5214
    virtual void ControlDead();                           // slot 57 0x802B6758
    virtual void StartIdle();                             // slot 61 0x802B3684
    virtual void SetActionMode(int mode);                 // slot 62 0x802B43C0
    virtual void UpdateActionMode();                      // slot 63 0x802B3764
    virtual void UpdateAction();                          // slot 64 0x802B43C4
    virtual void GetSyncState(SyncState* state);          // slot 66 0x802B7230
    virtual void SetSyncState(const SyncState* state);    // slot 67 0x802B725C
    virtual const char* GetSyncLayout() const { return "w2 h3 b2"; }

    void UpdateMove();                       // 0x802B43C8, name descriptive: moves the character
    void SelectAction();                     // 0x802B475C, name descriptive: chooses the next kind of attack
    void UpdatePartsColli();                 // 0x802B4B08, name descriptive: moves the capsules to their nodes
    void UpdatePress();                      // 0x802B52D8, name descriptive: ACTION_MODE_PRESS
    void ShootStings(int fire, int unused);  // 0x802B55B0, name descriptive: stings at every player
    void UpdateIceSpin();                    // 0x802B596C, name descriptive: ACTION_MODE_ICE_SPIN, spin with ice
    void UpdateSpinTackle();                 // 0x802B5DA4, name descriptive: ACTION_MODE_SPIN_TACKLE
    // 0x802B6104, name descriptive: ACTION_MODE_SPIN_TACKLE_SHOOT, spin tackle and then ice or fire
    void UpdateSpinTackleShoot();
    void StartBite();                        // 0x802B6928, name descriptive: starts ACTION_MODE_BITE
    void StartPress();                       // 0x802B69C0, name descriptive: starts ACTION_MODE_PRESS
    void StartBeforeSpin(int next);          // 0x802B6A5C, name descriptive: starts ACTION_MODE_BEFORE_SPIN
    void StartSpin(int arg);                 // 0x802B6AF8, name descriptive: starts ACTION_MODE_SPIN
    void StartTurn();                        // 0x802B6C64, name descriptive: starts ACTION_MODE_TURN
    void StartSelectedAction();              // 0x802B6F80, name descriptive: starts the attack of mAttackType

    // Inlined, names descriptive.
    void SetCapsuleEnable(int enable);
    void StartMotion(int motionNo, int loop, float speed);
    void ClearEffects();
    void ResetAction();
    void StartDead();
    void StartColorSpin(int mode, int color);
    void ReturnHome();
    void StartSpinEnd();
    void SelectTacklePoint();
    const atn::Vector3& GetHomePosition() const { return mHomePosition; }
    void UpdateSpin();
    float GetTargetAngle(const atn::Vector3& target) const;
    void Move();
    void NextTacklePoint();

    CharaTask* mTarget;                      // +0x14D4
    unsigned char mUnk14D8[0x4];             // +0x14D8, never used
    int mActionState;                        // +0x14DC, step of the action
    int mActionTimer;                        // +0x14E0, frames since the start of the action
    int mHalfHPState;                        // +0x14E4, 1, 3 after half of the maximum HP was lost
    int mAttackCount;                        // +0x14E8, number of bites and presses
    int mDamageSum;                          // +0x14EC
    int mFirstTacklePointIndex;              // +0x14F0, first index in mTacklePoint
    int mTacklePointIndex;                   // +0x14F4, index in mTacklePoint, -1 for mHomePosition
    float mSpinTackleHpRate;                 // +0x14F8, "SpinTackleHpRate"
    int mSameSpinCount;                      // +0x14FC, number of spins of the same kind
    int mSpinTackleMax;                      // +0x1500, "SpinTackleMax"
    int mSpinCount;                          // +0x1504, number of spins
    int mSpinTackleInterval;                 // +0x1508, "SpinTackleInterval"
    int mSpinTackleRound;                    // +0x150C
    int mAttackType;                         // +0x1510, kind of attack, 1 to 4
    int mAfterSpinAction;                    // +0x1514, what follows ACTION_MODE_BEFORE_SPIN
    int mColorType;                          // +0x1518, COLOR_
    int mCapsuleActive;                      // +0x151C, are the capsules active
    int mMoveTime;                           // +0x1520, "MoveTime"
    atn::EffFile mSk002bEff;                 // +0x1524, ef_sk002b
    atn::EfpFile mSk008dEfp;                 // +0x1530, ef_sk008d
    atn::EfpFile mUc011Efp;                  // +0x153C, ef_uc011
    atn::SoundHandle mSpinSound;             // +0x1548
    atn::static_vector<const gs::WarpPoint*, 16> mTacklePoint;  // +0x154C, "TacklePoint"
    atn::static_vector<const gs::WarpPoint*, 16> mSpinPoint;    // +0x1590, "SpinPoint"
    atn::Vector3 mHomePosition;              // +0x15D4, position of the first spin point
    float mMoveDistMax;                      // +0x15E0, "MoveDistMax"
    atn::Vector3 mGoalPosition;              // +0x15E4, destination
    int mUnk15F0;                            // +0x15F0, argument of StartSpin, never read
    int mUnk15F4;                            // +0x15F4, 0x802B6C38, only cleared
    int mAfterSpinTimer;                     // +0x15F8, frames since the last spin
    float mTurnFrame;                        // +0x15FC, frames left to turn, 2 degrees each
    int mTurnPositive;                       // +0x1600, sign of the turn
    int mUnk1604;                            // +0x1604, 0x802B24B4, only set by the constructor
    int mSecondHalfMusic;                    // +0x1608, is the music of the second half playing
    atn::Color mColor[6];                    // +0x160C, colors of the materials
    const db::Skill* mTackleID;              // +0x166C, "TackleID"
    const db::Skill* mBackID;                // +0x1670, "BackID"
    const db::Skill* mBiteID;                // +0x1674, "BiteID"
    const db::Skill* mPressID;               // +0x1678, "PressID"
    const db::Skill* mWaveID;                // +0x167C, "WaveID"
    const db::Skill* mStingID;               // +0x1680, "StingID"
    const db::Skill* mSpinTackleID;          // +0x1684, "SpinTackleID"
    const db::Skill* mSpinIceID;             // +0x1688, "SpinIceID"
    const db::Skill* mSpinIceWeakID;         // +0x168C, "SpinIceWeakID"
    const db::Skill* mSpinFrareID;           // +0x1690, "SpinFrareID"
    const db::Skill* mSpinFrareWeakID;       // +0x1694, "SpinFrareWeakID"
    atn::ColliCapsule mLeftArmCapsule;       // +0x1698
    atn::ColliCapsule mRightArmCapsule;      // +0x16F0
    atn::ColliCapsule mLeftLegCapsule;       // +0x1748
    atn::ColliCapsule mRightLegCapsule;      // +0x17A0
    atn::ColliCapsule mTailCapsule;          // +0x17F8
    atn::LH_Binary mParamFile;               // +0x1850, the text file
    atn::MindowsScopePtr mMindows;           // +0x1858, folder "em204"
    int mDebugDisp;                          // +0x185C, debug label "DebugDisp"
};

#endif  // EM204MULUEMP_H
