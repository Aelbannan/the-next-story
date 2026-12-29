#pragma once
#ifndef LASTCOCOONQUADRUPED_H
#define LASTCOCOONQUADRUPED_H

#include "EnemyTask.h"
#include "atn/NaturalCubicCurve.h"
#include "atn/ColliCapsule.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/NodeChunk.h"
#include "atn/Vector3.h"

namespace gs {
struct NpcSetPoint;
}

// Four-legged form of the last cocoon. sizeof 0x18F8 (operator new in SpecialEnemyBase::CreateEnemy), constructor
// 0x8045FAB0, primary vtable 0x8078F980. Numbers behind the offsets are the values set by the constructor.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class LastCocoonQuadruped : public EnemyTask {
public:
    // Values of mMoveState. Names descriptive.
    enum {
        MOVE_STATE_NORMAL = 0,
        MOVE_STATE_JUMP = 1,
        MOVE_STATE_CHASE = 4,
        MOVE_STATE_CATCH = 5,
        MOVE_STATE_JUMP_ON_GIMMICK = 6,
        MOVE_STATE_TO_ESCAPE_POINT = 7   // dies there
    };
    // Values of mActionMode, after those of CharaTask. Names descriptive, from the functions of the modes.
    enum {
        ACTION_MODE_DEATH = 6,
        ACTION_MODE_NORMAL_ATTACK = 7,        // SKILL_ID_LAST_COCOON_QUADRUPED_ATTACK
        ACTION_MODE_ESCAPE = 8,               // vanishes and goes to mEscapePosition
        ACTION_MODE_ESCAPE_END = 9,           // appears there
        ACTION_MODE_JUMP = 10,                // jumps along a path and hits what is there
        ACTION_MODE_JUMP_BEFORE_CATCH = 11,   // jumps to mVictim
        ACTION_MODE_CATCH = 12,               // SKILL_ID_LAST_COCOON_QUADRUPED_LANDING
        ACTION_MODE_HOLD = 13,                // holds mHoldChara and drains its HP
        ACTION_MODE_HOLD_END = 14,            // lets it go
        ACTION_MODE_JUMP_ON_GIMMICK = 15,     // onto a gimmick
        ACTION_MODE_SHOOT_FROM_GIMMICK = 16,  // homing shots, SKILL_ID_LAST_COCOON_QUADRUPED_SWORD_THROW
        ACTION_MODE_DIVE_ATTACK = 17,         // from the gimmick at mDiveTarget
        ACTION_MODE_FALL = 18,                // falls from the gimmick
        ACTION_MODE_ROAR = 19
    };

    LastCocoonQuadruped(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~LastCocoonQuadruped() {}                     // slot 0, 0x80468D48
    virtual bool Query();                                 // slot 1, 0x8045FE70
    virtual void Execute();                               // slot 2, 0x80460458
    virtual void Draw();                                  // slot 3, 0x80460A90
    virtual void UpdateCollision();                       // slot 6, 0x80461520
    virtual void ControlMotion();                         // slot 7, 0x804628B4
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13, 0x80460A94
    virtual void DamagedSub(AttackInfo& info);            // slot 14, 0x80460B48
    virtual void InitDamageSphere();                      // slot 18, 0x80460F18
    virtual void UpdateDamageSphere();                    // slot 19, 0x80461398
    virtual atn::Vector3 GetTargetPosition(int kind) const;  // slot 23, 0x80460EF0
    virtual float GetConditionEffScale() const { return 3.0f; }  // slot 34, 0x80468D40
    virtual bool IsAboutToAttack();                       // slot 55, 0x80468D18

private:
    // Inlined helpers; the names are descriptive.
    void ResetAction(int action);
    void SetMotion(int motionNo, float blend, int loop);
    void StartHold();
    void StartHoldEnd();
    void StartShootFromGimmick();
    void StartDiveAttack(CharaTask* target);
    void StartFall();

    // The names are descriptive. Functions of an action are called while mActionMode has that number.
    void SelectTarget();            // 0x804617A4, name descriptive: chooses the target
    void UpdateMove();              // 0x80461838, name descriptive: moves in the normal mode
    // 0x80462038, name descriptive: turns and moves
    void TurnAndMove(float speed, const atn::Vector3& rotation, float moveSpeed, int ignoreChara);
    // 0x80462CCC, name descriptive: callback for the nodes of the model
    void NodeCallback(atn::Matrix3x4* matrix, const atn::NodeChunk& node);
    void SelectAction();            // 0x80463174, name descriptive: starts the next action
    void UpdateNormal();            // 0x804635B4, name descriptive: ACTION_MODE_NORMAL
    void UpdateDeath();             // 0x80463610, name descriptive: ACTION_MODE_DEATH, dies
    void ControlThrust();           // removed by the linker, the name is descriptive
    void UpdateNormalAttack();      // 0x804638A4, name descriptive: ACTION_MODE_NORMAL_ATTACK
    void UpdateEscape();            // 0x80463C58, name descriptive: ACTION_MODE_ESCAPE
    void UpdateEscapeEnd();         // 0x80463DCC, name descriptive: ACTION_MODE_ESCAPE_END
    void UpdateJump();              // 0x80463F20, name descriptive: ACTION_MODE_JUMP
    void UpdateJumpBeforeCatch();   // 0x80464608, name descriptive: ACTION_MODE_JUMP_BEFORE_CATCH
    void UpdateCatch();             // 0x80464CF0, name descriptive: ACTION_MODE_CATCH
    void UpdateHold();              // 0x80465294, name descriptive: ACTION_MODE_HOLD
    void UpdateHoldEnd();           // 0x804654F0, name descriptive: ACTION_MODE_HOLD_END
    void UpdateJumpOnGimmick();     // 0x804655AC, name descriptive: ACTION_MODE_JUMP_ON_GIMMICK
    void UpdateShootFromGimmick();  // 0x80465B88, name descriptive: ACTION_MODE_SHOOT_FROM_GIMMICK
    void UpdateDiveAttack();        // 0x80466370, name descriptive: ACTION_MODE_DIVE_ATTACK
    void UpdateFall();              // 0x804666D8, name descriptive: ACTION_MODE_FALL
    void UpdateRoar();              // 0x80466868, name descriptive: ACTION_MODE_ROAR
    void StartNormal();             // 0x80466974, name descriptive: starts ACTION_MODE_NORMAL
    void StartDeath();              // 0x80466A04, name descriptive: starts ACTION_MODE_DEATH
    void StartNormalAttack();       // 0x80466AE4, name descriptive: starts ACTION_MODE_NORMAL_ATTACK
    void StartEscape();             // 0x80466B8C, name descriptive: starts ACTION_MODE_ESCAPE
    void StartJump();               // 0x80466CA4, name descriptive: starts ACTION_MODE_JUMP
    void StartJumpBeforeCatch();    // 0x804672CC, name descriptive: starts ACTION_MODE_JUMP_BEFORE_CATCH
    void StartCatch();              // 0x804678F4, name descriptive: starts ACTION_MODE_CATCH
    // 0x80467C18, name descriptive: starts ACTION_MODE_JUMP_ON_GIMMICK
    void StartJumpOnGimmick(int no, atn::Vector3 position);
    void StartRoar();      // 0x80467F50, name descriptive: starts ACTION_MODE_ROAR
    // Is it attacked; counts the calls. Writes a position and a rotation around y to escape to.
    bool FindEscapePosition(int* count, atn::Vector3* position, float* rotationY);  // 0x80468038, name descriptive
    // 0x80468534, name descriptive
    void FindSidePosition(atn::Vector3* position, float* rotationY, const atn::Vector3& center, float angle,
                          float length);
    // 0x804687B0, name descriptive: point with the greatest distance to the players
    atn::Vector3 FindFarPoint(int* id, int isSecondSide, int isFirstSide);
    atn::Vector3 GetNextPoint(int id, int* nextId);   // 0x80468A08, name descriptive: point after a point
    // 0x80468B68, name descriptive: path from a point over the next one
    bool MakePath(atn::NaturalCubicCurve* path, int id, int* lastId, int toFirstPoint);

    atn::LH_Binary mParamFile;          // +0x14B0: a file of database/chara/special/
    CharaTask* mTarget;                 // +0x14B8: 0, target
    int mActionState;                   // +0x14BC: 0, state of the current action
    int mActionTimer;                   // +0x14C0: 0, counter of the current action
    int mMoveState;                     // +0x14C4: 0, what SelectAction does next: 0 attacks, 1 jumps, 4 catches
                                        // mVictim, 5 and 6 go back to 0, 7 dies
    int mEscapeCount;                   // +0x14C8: 0, number of escapes
    int mUnk14CC;                       // +0x14CC: 0, only set by the constructor
    int mUnk14D0;                       // +0x14D0, never used
    atn::Vector3 mEscapePosition;       // +0x14D4: 0, position after ACTION_MODE_ESCAPE
    atn::Vector3 mEscapeRotation;       // +0x14E0: 0, rotation after ACTION_MODE_ESCAPE
    int mRoarDone;                      // +0x14EC: 0
    int mJumpCount;                     // +0x14F0: jumps that are left
    int mJumpPointId;                   // +0x14F4: id of the point of the scene where it is
    atn::Vector3 mUnk14F8;              // +0x14F8, never used
    atn::NaturalCubicCurve mJumpCurve;  // +0x1504: path of a jump
    CharaTask* mVictim;                 // +0x1554: 0, target of ACTION_MODE_JUMP_BEFORE_CATCH and ACTION_MODE_CATCH
    int mCatchCount;                    // +0x1558: catches since the last jump on a gimmick
    atn::Vector3 mMoveGoal;             // +0x155C
    atn::Vector3 mMoveVector;           // +0x1568
    CharaTask* mHoldChara;              // +0x1574: 0, character that ACTION_MODE_HOLD holds
    atn::Matrix3x4 mHoldMatrix;         // +0x1578
    int mHoldHitCount;                  // +0x15A8: 0
    int mGimmickNo;                     // +0x15AC: number of a gimmick 1109
    atn::Vector3 mGimmickPosition;      // +0x15B0: 0
    atn::Vector3 mFrameMove;            // +0x15BC: 0, movement in a frame
    CharaTask* mDiveTarget;             // +0x15C8: 0, target of ACTION_MODE_DIVE_ATTACK
    atn::Vector3 mBodyTurn;             // +0x15CC: 0, y turns the waist and the spine
    atn::ColliCapsule mCapsules[5];     // +0x15D8
    atn::EfpFile mBs042aEfp;            // +0x1790: ef_bs042a.efp
    atn::EfpFile mBs043aEfp;            // +0x179C: ef_bs043a.efp
    atn::ColliCapsule mDeathCapsule;    // +0x17A8, collision while it dies
    int mPiyoEfpOn;                     // +0x1800: 0, is the effect of BattleTask::PlayPiyoEfp on the model
    atn::Vector3 mUnk1804;              // +0x1804, never used
    atn::Vector3 mUnk1810;              // +0x1810, never used
    int mUnk181C;                       // +0x181C, never used
    int mUnk1820;                       // +0x1820, never used
    atn::EffFile mSk043c01Eff;          // +0x1824: ef_sk043c_01.eff
    atn::EfpFile mSk043aEfp;            // +0x1830: ef_sk043a.efp
    atn::EffFile mSk043g01Eff;          // +0x183C: ef_sk043g_01.eff
    atn::EffFile mSk043g02Eff;          // +0x1848: ef_sk043g_02.eff
    int mUnk1854;                       // +0x1854, never used
    atn::Matrix3x4 mUnk1858;            // +0x1858, never used
    atn::Matrix3x4 mUnk1888;            // +0x1888, never used
    atn::Matrix3x4 mUnk18B8;            // +0x18B8, never used
    int mHitBySwordThrow;               // +0x18E8: hit by db::SKILL_ID_LAST_COCOON_QUADRUPED_SWORD_THROW
    int mCameraActive;                  // +0x18EC: 0, does the camera look at the model
    atn::MindowsScopePtr mMindows;      // +0x18F0
    int mDebugDisp;                     // +0x18F4: 0
};

#endif  // LASTCOCOONQUADRUPED_H
