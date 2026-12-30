#pragma once
#ifndef EM206COCOONMP_H
#define EM206COCOONMP_H

#include "SpecialEnemyBase.h"
#include "atn/ColliCapsule.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1938 (operator new before 0x805A609C). Constructor 0x802BA92C, destructor 0x802C0B68, vtable 0x80786568.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em206CocoonMp : public SpecialEnemyBase {
public:
    // Values of mActionMode, after those of CharaTask. Names descriptive, from the functions of the modes.
    enum {
        ACTION_MODE_DAMAGE = 6,       // CH_DMA00
        ACTION_MODE_DAMAGE_2 = 7,     // the same motion, nothing updates it
        ACTION_MODE_SWING = 8,        // near target, SKILL_ID_MP_COCOON_SWING
        ACTION_MODE_JUMP_ATTACK = 9,  // SKILL_ID_MP_COCOON_TACKLE
        ACTION_MODE_THROW = 10,       // throws a sword
        ACTION_MODE_CALL = 11,        // calls enemies
        ACTION_MODE_ROLL = 12,        // rolls at the target
        ACTION_MODE_DASH = 13,
        ACTION_MODE_TURN = 14,
        ACTION_MODE_DOWN = 15,        // lies on the ground
        ACTION_MODE_JUMP = 16,        // jumps to another place
        ACTION_MODE_ROLL_END = 17,    // after ACTION_MODE_ROLL
        ACTION_MODE_RAGE = 18         // before the attacks get stronger
    };

    Em206CocoonMp(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em206CocoonMp() {}                           // slot 0  0x802C0B68
    virtual bool Query();                                 // slot 1  0x802BABCC
    virtual void Execute();                               // slot 2  0x802BADB0
    virtual void UpdateCollision();                       // slot 6  0x802BCE84
    virtual void ControlMotion();                         // slot 7  0x802BCD3C
    virtual void SetEnableExtraColli(int enable);         // slot 12 0x802BDF68
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x802BAFAC
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x802BB104
    virtual void InitDamageSphere();                      // slot 18 0x802BBCDC
    virtual void UpdateDamageSphere();                    // slot 19 0x802BC240
    virtual atn::Vector3 GetTargetPosition(int kind) const;  // slot 23 0x802BB368
    virtual float GetConditionEffScale() const { return 5.0f; }  // slot 34 0x802C0B60
    virtual bool IsAboutToAttack();                       // slot 55 0x802C0B20
    virtual void ControlDead();                           // slot 57 0x802BDFF8
    virtual void StartIdle();                             // slot 61 0x802BB3B8
    virtual void SetActionMode(int mode);                 // slot 62 0x802BB410
    virtual void UpdateActionMode();                      // slot 63 0x802BB92C
    virtual void UpdateAction();                          // slot 64 0x802BBCD8
    virtual void GetSyncState(SyncState* state);          // slot 66 0x802C07BC
    virtual void SetSyncState(const SyncState* state);    // slot 67 0x802C07F8
    virtual const char* GetSyncLayout() const { return "w2 h2 b2 h1"; }

    // Written by GetSyncState and read by SetSyncState, sizeof 0x10. The name is descriptive.
    struct CocoonSyncState : public SyncState {
        short mTargetSphere1;  // +0x08, mTargetSphere1
        short mCallWait;       // +0x0A, mCallWait
        char mIsRolled;        // +0x0C, mIsRolled
        char mIsRaging;        // +0x0D, mIsRaging
        short mCallToggle;     // +0x0E, mCallToggle
    };

    // 0x802BC4EC, name descriptive: turns and moves
    void TurnAndMove(float power, const atn::Vector3& rotation, float speed);
    // 0x802BD118, name descriptive: moves to the target
    void MoveToTarget();
    // 0x802BD480, name descriptive: starts the next action
    void SelectAction();
    // 0x802BDA04, name descriptive: colours of the materials
    void UpdateMaterialColor();
    void UpdateApproach();  // 0x802BDFA0, name descriptive
    // One function for each value of mActionMode.
    void UpdateDamage();   // 0x802BE0FC, name descriptive: ACTION_MODE_DAMAGE
    void UpdateSwing();    // 0x802BE180, name descriptive: ACTION_MODE_SWING
    void UpdateJumpAttack();  // 0x802BE2A0, name descriptive: ACTION_MODE_JUMP_ATTACK
    void UpdateThrow();     // 0x802BE7EC, name descriptive: ACTION_MODE_THROW
    void UpdateCall();      // 0x802BE9C8, name descriptive: ACTION_MODE_CALL
    void UpdateRoll();      // 0x802BEAEC, name descriptive: ACTION_MODE_ROLL
    void UpdateDash();  // 0x802BEE44, name descriptive: ACTION_MODE_DASH
    void UpdateTurn();  // 0x802BF5C0, name descriptive: ACTION_MODE_TURN, turns to the target
    void UpdateDown();      // 0x802C0058, name descriptive: ACTION_MODE_DOWN
    void UpdateJump();      // 0x802C0458, name descriptive: ACTION_MODE_JUMP
    void UpdateRollEnd();   // 0x802C06B4, name descriptive: ACTION_MODE_ROLL_END
    void UpdateRage();      // 0x802C0738, name descriptive: ACTION_MODE_RAGE

    // Inlined at every use; the names are descriptive.
    void ResetAction(int action);
    void EndAction();
    void StartDead();
    void StartDamage();
    void StartDamage2();
    void StartSwing(atn::Vector3 direction);
    void StartJumpAttack(atn::Vector3 direction);
    void StartThrow();
    void StartCall();
    void StartRage();
    void ApplyRage();
    void StartRoll();
    void StartDash();
    void StartTurn();
    void StartJump();
    void StartDown();
    void StartRollEnd();

    atn::LH_Binary mParamFile;        // +0x14D4, constructed at 0x802BA964
    int mActionState;                 // +0x14DC, 0x802BA96C
    int mActionTimer;                 // +0x14E0, 0x802BA974
    int mUnk14E4;                     // +0x14E4, 0x802BA978, only set by the constructor
    int mIsWalking;                   // +0x14E8, 0x802BC56C
    int mGlowTimer;                   // +0x14EC, 0x802BA97C
    int mIsRolled;                    // +0x14F0, 0x802BA980: from StartRoll to StartRollEnd
    int mRollTimer;                   // +0x14F4, 0x802BA984: frames since the last StartRoll
    atn::Vector3 mDashDirection;      // +0x14F8, constructed at 0x802BA988
    int mDashTimer;                   // +0x1504, 0x802BEB78: frames of the dash or the turn after it
    atn::Vector3 mMoveStart;          // +0x1508, constructed at 0x802BA990
    atn::Vector3 mMoveEnd;            // +0x1514, constructed at 0x802BA998
    int mCallToggle;                  // +0x1520, 0x802BA9A0: changes with each call
    int mPrevCallToggle;              // +0x1524, 0x802BA9A8
    int mAttackCount;                 // +0x1528, 0x802BA9AC
    atn::Vector3 mAttackDirection;    // +0x152C, constructed at 0x802BA9B0
    atn::ColliCapsule mCapsules[11];  // +0x1538, array built at 0x802BA9D0
    int mTargetSphere1;               // +0x1900, 0x802BA9E0: GetTargetPosition gives the damage sphere 1; only comes
                                      // from the network
    int mCallWait;                    // +0x1904, 0x802BA9E8
    int mIsRaging;                    // +0x1908, 0x802BA9EC
    float mRageColorRate;             // +0x190C, 0x802BA9F0
    int mRageWait;                    // +0x1910, 0x802BA9F4: frames until StartRage without damage
    int mDeathStarted;                // +0x1914, 0x802BA9F8
    int mHateTimer;                   // +0x1918, 0x802BA9FC: 120 frames of the dash until the next change of the hate
    atn::EfpFile mUc015Efp;           // +0x191C, constructed at 0x802BAA00
    atn::MindowsScopePtr mMindows;    // +0x1928, constructed at 0x802BAA08
    int mDebugDisp;                   // +0x192C, debug label "DebugDisp"
    float mUnk1930;                   // +0x1930, 0x802BAA28, only set by the constructor
    // +0x1934: tail padding or an unused member
};

#endif  // EM206COCOONMP_H
