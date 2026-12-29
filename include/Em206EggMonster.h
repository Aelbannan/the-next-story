#pragma once
#ifndef EM206EGGMONSTER_H
#define EM206EGGMONSTER_H

#include "EnemyTask.h"
#include "atn/ColliCapsule.h"
#include "atn/ColliSphere.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/Matrix3x4.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector2.h"
#include "atn/Vector3.h"

struct CharaParam;

// sizeof 0x1718 (operator new before 0x805A5674). Constructor 0x802C0C38, destructor 0x802C7AA8, vtable 0x807866F0.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em206EggMonster : public EnemyTask {
public:
    // Values of mPhase. Names descriptive.
    enum {
        PHASE_WALK = 0,
        PHASE_RUN = 1,     // after a hit on the weak point
        PHASE_GO_AWAY = 2
    };
    // Values of mActionMode from 1 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_WALK = 1, ACTION_MODE_SWING = 2, ACTION_MODE_THROW = 3, ACTION_MODE_JUMP = 4, ACTION_MODE_CALL = 5,
        ACTION_MODE_DAMAGE = 6, ACTION_MODE_WEAK_POINT = 7, ACTION_MODE_HALF_HP = 8, ACTION_MODE_DEATH = 9,
        ACTION_MODE_RUN = 10, ACTION_MODE_END_NEAR_TARGET = 11
    };

    Em206EggMonster(atn::Task* parent, int charaId);

    virtual ~Em206EggMonster() {}                         // slot 0  0x802C7AA8
    virtual bool Query();                                 // slot 1  0x802C0F28
    virtual void Execute();                               // slot 2  0x802C1208
    virtual void ControlMotion();                         // slot 7  0x802C2B68
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x802C25C4
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x802C2944
    virtual void InitDamageSphere();                      // slot 18 0x802C5068
    virtual void UpdateDamageSphere();                    // slot 19 0x802C5D4C
    virtual atn::Vector3 GetTargetPosition(int kind) const;  // slot 23 0x802C3DF8
    virtual float GetConditionEffScale() const { return 4.0f; }  // slot 34 0x802C7AA0
    virtual bool HasWeakPoint(wchar_t* name) const;       // slot 44 0x802C2AE8
    virtual bool IsAboutToAttack();                       // slot 55 0x802C7A60
    virtual void ControlDead();                           // slot 57 0x802C46BC
    virtual int IsLookTarget();                           // slot 59 0x802C64DC

    void UpdateMaterialColor();                               // 0x802C1FEC, name descriptive: colours of the materials
    void UpdateMove();                                        // 0x802C2BCC, name descriptive: moves and turns
    void StartNextAction();                                   // 0x802C3154, name descriptive
    // 0x802C38E4, name descriptive: chooses the next action, -1 for none
    int SelectAction();
    void UpdateWalk();  // 0x802C3EDC, name descriptive
    void UpdateSwing();  // 0x802C42D4, name descriptive: updates ACTION_MODE_SWING
    void UpdateJump();  // 0x802C4480, name descriptive: updates ACTION_MODE_JUMP
    void ControlEndNearTarget();                              // inlined in Execute, descriptive name
    void UpdateThrow();                                       // inlined in Execute, descriptive name
    void ThrowSword(CharaTask* target, atn::Vector3 position);  // inlined in Execute, descriptive name
    // 0x802C4858, name descriptive: starts to throw at mTarget
    void StartThrow();
    void StartDeath();                                        // 0x802C4B70, name descriptive: starts to die
    // 0x802C4E80, name descriptive: damages gimmicks in front of it
    void DamageGimmicks(int damage, float distance, float angle);
    void UpdateWeakPointLockOn();                             // 0x802C5F5C, name descriptive: lock-on of the weak point
    // 0x802C653C, name descriptive: sends the next group of enemies
    void CallEnemies();
    // 0x802C6878, name descriptive: brings an enemy back at a position
    void ReviveEnemy(CharaTask* chara, atn::Vector3& position);
    // 0x802C69BC, name descriptive: is it between the two lines
    bool IsBetweenLines();
    void UpdateSword();                                       // 0x802C6DF4, name descriptive: moves the thrown sword

    // Inlined at every call; the names of the next functions are descriptive.
    void UpdateParts();
    void StartWalk();
    void StartSwing();
    void StartJump();
    void SetGoal();
    void StartRun();
    void StartCall();
    void EndAction();
    void StartWeakPoint();

    atn::Vector3 mGoalPosition;       // +0x14B0, 0x802C35B4: never set
    atn::Vector2 mAreaCenter;         // +0x14BC, centre of its area in x and z (0x802C2F10)
    atn::Vector3 mSwordTargetPosition;  // +0x14C4, 0x802C13F8
    int mSwordActive;                 // +0x14D0, 0x802C0C70
    int mSwordStuck;                  // +0x14D4, 0x802C0C74: the sword hit something
    int mSwordTimer;                  // +0x14D8, 0x802C0C78
    atn::Vector3 mSwordMove;          // +0x14DC, 0x802C14F8
    atn::Vector3 mSwordHitPosition;   // +0x14E8, 0x802C7838
    atn::Matrix3x4 mSwordMatrix;      // +0x14F4, copied at 0x802C1894
    CharaTask* mSwordTarget;          // +0x1524, 0x802C0C7C
    CharaTask* mThrowTarget;          // +0x1528, 0x802C495C
    unsigned char mUnk152C[0x40];     // +0x152C, never used
    atn::EffFile mBs046b01Eff;        // +0x156C, constructed at 0x802C0C80
    atn::EfpFile mSk023aEfp;          // +0x1578, constructed at 0x802C0C88
    CharaTask* mTarget;               // +0x1584, 0x802C0C94
    CharaTask* mPrevTarget;           // +0x1588, previous mTarget (0x802C12B0)
    int mUnk158C;                     // +0x158C, 0x802C0CA4, never read
    int mActionTimer;                 // +0x1590, 0x802C0CA8
    int mPhase;                       // +0x1594, 0x802C0CAC: PHASE_
    unsigned char mUnk1598[0xC];      // +0x1598, never used
    float mGoalDistance;              // +0x15A4, 0x802C35FC, never read
    float mGoalAngle;                 // +0x15A8, 0x802C37E8
    unsigned char mUnk15AC[0x4];      // +0x15AC, never used
    int mWeakPointBroken;             // +0x15B0, 0x802C0EBC
    int mCanAttack;                   // +0x15B4, 0x802C0EC0: 0 after a swing, a throw or a jump until it walks again
    int mMustCall;                    // +0x15B8, 0x802C0EC4
    int mCallWait;                    // +0x15BC, 0x802C0EC8
    int mCallCount;                   // +0x15C0, 0x802C0ECC
    int mAttackCount;                 // +0x15C4, 0x802C0ED0
    int mEnemyGroupIndex;             // +0x15C8, 0x802C0CB0
    int mCameraTurnTime;              // +0x15CC, 0x802C0CB4: frames that the camera looks at the weak point
    atn::Vector2 mLine1Start;         // +0x15D0, x and z of the first point of a line (Em206EggMonster::IsBetweenLines)
    atn::Vector2 mLine1End;           // +0x15D8, second point of it
    atn::Vector2 mLine2Start;         // +0x15E0, first point of a second line
    atn::Vector2 mLine2End;           // +0x15E8, second point of it
    int mQueryStep;                   // +0x15F0, 0x802C0CB8
    int mFastGlow;                    // +0x15F4, 0x802C0CBC: set together with mWeakPointBroken
    int mWeakPointHitCount;           // +0x15F8, 0x802C0CC0
    int mGlowTimer;                   // +0x15FC, 0x802C0CC4
    atn::ColliSphere mNeckSphere;     // +0x1600, constructed at 0x802C0CC8
    atn::ColliCapsule mTailCapsule;   // +0x164C, constructed at 0x802C0CE4
    atn::EfpFile mUc015Efp;           // +0x16A4, constructed at 0x802C0CF8
    atn::EfpFile mSk016aEfp;          // +0x16B0, constructed at 0x802C0D00
    int mRunEffectActive;             // +0x16BC, 0x802C0E24, 1 while the effect of PHASE_RUN plays; never read
    float mUnk16C0;                   // +0x16C0, 0x802C0E28, never read
    atn::Matrix3x4 mEffectMatrix;     // +0x16C4, identity, matrix of the effect mUi010bEff (0x802C27D0)
    atn::EffFile mUi010bEff;          // +0x16F4, constructed at 0x802C0D08
    int mIsPoweredUp;                 // +0x1700, 0x802C0D20: stronger skills,
                                      // after 10 attacks until the weak point is hit
    CharaParam* mNormalParam;         // +0x1704, copy of mParam (0x802C0EEC)
    CharaParam* mWeakParam;           // +0x1708, "em_dg004Boss_B", used while the weak point is hit (0x802C2660)
    atn::MindowsScopePtr mMindows;    // +0x170C, destroyed at 0x802C7AF0
    int mDebugDisp;                   // +0x1710, debug label "DebugDisp"
    // +0x1714: tail padding or an unused member
};

#endif  // EM206EGGMONSTER_H
