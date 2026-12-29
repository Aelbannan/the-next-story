#pragma once
#ifndef LASTCOCOONIMAGO_H
#define LASTCOCOONIMAGO_H

#include "EnemyTask.h"
#include "GameScene.h"
#include "GimmickCommon.h"
#include "atn/ColliCapsule.h"
#include "atn/ColliSphere.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/LH_Xsca.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"

namespace gs {
struct NpcSetPoint;
}

// Winged form of the last cocoon. sizeof 0x1990 (operator new in SpecialEnemyBase::CreateEnemy), constructor
// 0x80458270, primary vtable 0x8078F7F0. Numbers behind the offsets are the values set by the constructor.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class LastCocoonImago : public EnemyTask {
public:
    // Values of mActionMode, after those of CharaTask. Names descriptive, from the functions of the modes.
    enum {
        ACTION_MODE_APPEAR = 6,
        ACTION_MODE_STUN = 7,             // after SKILL_ID_SHADOW_STITCH, for mStunTimer frames
        ACTION_MODE_DAMAGE = 8,           // pushed back by a strong hit
        ACTION_MODE_SWING = 9,            // near target, SKILL_ID_LAST_COCOON_IMAGO_SWING
        ACTION_MODE_JUMP_ATTACK = 10,     // SKILL_ID_LAST_COCOON_IMAGO_TACKLE
        ACTION_MODE_THROW = 11,
        ACTION_MODE_THRUST_DAMAGE = 12,   // a character thrusts its sword into it (SKILL_ID_THRUST_LAST_COCOON)
        ACTION_MODE_BEFORE_THROW = 13,    // never started
        ACTION_MODE_DOWN = 14,            // lies under the gimmick 28060
        ACTION_MODE_FALL_INTO_HOLE = 15
    };

    LastCocoonImago(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~LastCocoonImago() {}                               // slot 0, 0x8045F9A0
    virtual bool Query();                                       // slot 1, 0x80458590
    virtual void Execute();                                     // slot 2, 0x8045883C
    virtual void UpdateCollision();                             // slot 6, 0x8045B594
    virtual void ControlMotion();                               // slot 7, 0x8045B40C
    virtual void SetEnableExtraColli(int enable);               // slot 12, 0x8045D1EC
    virtual void Damaged(AttackInfo& info, int unused);         // slot 13, 0x80459358
    virtual void DamagedSub(AttackInfo& info);                  // slot 14, 0x804596E8
    virtual void InitDamageSphere();                            // slot 18, 0x80459FD0
    virtual void UpdateDamageSphere();                          // slot 19, 0x8045A8F0
    virtual atn::Vector3 GetTargetPosition(int kind) const;     // slot 23, 0x80459EBC
    virtual void StartAppear(const atn::Vector3& position, const atn::Vector3& offset);  // slot 30, 0x8045C83C
    virtual float GetConditionEffScale() const { return 5.0f; }  // slot 34, 0x8045F998
    virtual bool HasWeakPoint(wchar_t* name) const;             // slot 44, 0x80459F24
    virtual bool EnableCharaInfo(atn::ColliBase* colli) const;  // slot 45, 0x80459FB8
    // The two in this order: weak functions are written in reverse order at the end of the file.
    virtual float GetMeteorCameraAddScale() const { return 2.2f; }  // slot 51, 0x8045F990
    // slot 48, 0x8045F914
    virtual atn::Vector3 GetTacViewPosition() const { return mModel.GetNodeMatrix("neck")->GetTranslation(); }
    // slot 49, 0x8045F6E0
    virtual void GetMeteorShootPositions(atn::Vector3* positions, const atn::Vector3& shootDirection) const;
    virtual atn::Vector3 GetKagenuiTargetPosition(const CharaTask* attacker) const;  // slot 52, 0x8045F884
    virtual float GetKagenuiCameraAddScale() const { return 0.7f; }  // slot 53, 0x8045F90C
    virtual bool IsAboutToAttack();                             // slot 55, 0x8045F6A0
    virtual void ControlDead();                                 // slot 57, 0x8045D224

    // Two numbers of a damage sphere, nothing shows what they mean. The name is descriptive.
    struct SphereState {
        int mUnk00;  // +0x00, last number of the row of the sphere in the table at 0x80754C24; never read
        int mUnk04;  // +0x04, 15 after a hit on the head (0x80459E18); never read
    };

    // 0x8045ABB4, name descriptive: turns and moves
    void TurnAndMove(const atn::Vector3& rotation, float power, float speed);
    // 0x8045B82C, name descriptive: moves to the target
    void MoveToTarget();
    // 0x8045BFFC, name descriptive: starts the next action
    void SelectAction();
    // 0x8045CB24, name descriptive: colours of the materials
    void UpdateMaterialColor();
    // 0x8045D3A4, name descriptive: ACTION_MODE_THRUST_DAMAGE
    void UpdateThrustDamage();
    // 0x8045DF34, name descriptive: ACTION_MODE_DOWN
    void UpdateDown();
    // 0x8045E548, name descriptive: ACTION_MODE_STUN
    void UpdateStun();
    // 0x8045E780, name descriptive: ACTION_MODE_JUMP_ATTACK
    void UpdateJumpAttack();
    // 0x8045EB60, name descriptive: starts ACTION_MODE_DEAD, the end
    void StartEnd();
    // 0x8045ECC4, name descriptive: starts ACTION_MODE_THRUST_DAMAGE
    void StartThrustDamage();
    // 0x8045EDEC, name descriptive: shows the mark of a damage sphere while the player aims
    void ShowTargetMark(int index);
    void BreakTouchedGimmicks();  // 0x8045F4CC, name descriptive: breaks the gimmicks that the body touches

    // Inlined at every use; the names are descriptive.
    void ResetAction(int action);
    void EndAction();
    void SetMotion(int motionNo, int loop, int force, float blendSpeed);
    void SetAttribute(int attribute);
    void InitSphereState();
    void StartStun(atn::Vector3 direction);
    void StartDamage(atn::Vector3 direction);
    void StartSwing(atn::Vector3 direction);
    void StartJumpAttack(atn::Vector3 direction);
    void StartThrow();
    void StartDown();
    void StartFallIntoHole();
    void Appear(const atn::Vector3& position, const atn::Vector3& offset);  // ACTION_MODE_APPEAR
    void ControlAppear();
    void ControlSwing();
    void ControlThrow();
    void ControlBeforeThrow();
    void ControlFallIntoHole();
    void ControlLockOn();

    atn::LH_Binary mParamFile;             // +0x14B0: a file of database/chara/special/
    CharaTask* mTarget;                    // +0x14B8: 0, copy of the target of the AI
    int mActionState;                      // +0x14BC: 0, state of the current action
    int mActionTimer;                      // +0x14C0: 0, counter of the current action
    int mUnk14C4;                          // +0x14C4: 0, only set by the constructor
    int mIsWalking;                        // +0x14C8: is it walking (LastCocoonImago::TurnAndMove)
    int mUnk14CC;                          // +0x14CC, never used
    int mAttackCount;                      // +0x14D0: 5, number of attacks since the last throw
    atn::Vector3 mTurnDirection;           // +0x14D4: direction of ACTION_MODE_SWING and ACTION_MODE_JUMP_ATTACK
    atn::Vector3 mMoveRotation;            // +0x14E0: rotation in ACTION_MODE_STUN and ACTION_MODE_DAMAGE
    int mStunTimer;                        // +0x14EC: timer of ACTION_MODE_STUN
    atn::EfpFile mSk023aEfp;               // +0x14F0: ef_sk023a.efp
    CharaTask* mThrowTarget;               // +0x14FC
    atn::ColliCapsule mCapsules[11];       // +0x1500
    int mTargetSphereIndex;                // +0x18C8: 1, index of the damage sphere that is the target (0x80459EBC)
    int mMarkType;                         // +0x18CC: 1, which damage spheres have a mark (0x8045912C)
    int mMarkAimed;                        // +0x18D0: 0, has the player aimed at the mark
    SphereState mSphereStates[3];          // +0x18D4
    int mIsSecondPhase;                    // +0x18EC: 0, 1 when the local flag 206 is 2
    int mUseJumpAttack;                    // +0x18F0: 0, may it start the jump attack; nothing sets it
    const gs::WarpPoint* mPoint2;       // +0x18F4: point 2 of the scene
    GimmickCommon* mGimmick28060;          // +0x18F8: 0, gimmick 28060, 100
    atn::ColliSphere mGimmickSphere;       // +0x18FC: the only collision that EnableCharaInfo refuses
    atn::Vector3 mGimmickPosition;         // +0x1948: position of mGimmick28060
    float mGimmickRadius;                  // +0x1954: 30, radius of mGimmickSphere
    int mGimmickHitCount;                  // +0x1958: 0, hits on mGimmick28060
    int mGimmickFallTimer;                 // +0x195C: 0, frames since mGimmick28060 has fallen
    GimmickCommon* mGimmick28120;          // +0x1960: 0, gimmick 28120, 1
    atn::LH_Xsca mCamera;                  // +0x1964: camera/battle/cm000_em206_00.xsca
    atn::EfpFile mUc030Efp;                // +0x196C: ef_uc030.efp
    int mGlowTimer;                        // +0x1978: 0, counter of UpdateMaterialColor
    bool mFallenIntoHole;                  // +0x197C: 0, has it fallen into the hole of mGimmick28120
    atn::MindowsScopePtr mMindows;         // +0x1980
    int mDebugDisp;                        // +0x1984: 0
    float mUnk1988;                        // +0x1988: 40, only set by the constructor
};

#endif  // LASTCOCOONIMAGO_H
