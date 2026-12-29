#pragma once
#ifndef EM308PARMCRAB_H
#define EM308PARMCRAB_H

#include "EnemyTask.h"
#include "GameScene.h"
#include "atn/Color.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/SoundHandle.h"
#include "atn/Vector3.h"
#include "std/vector.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1620 (operator new before 0x805A58E4). Constructor 0x802F6E64, destructor 0x802F726C, vtable 0x80787AA8.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em308ParmCrab : public EnemyTask {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_WAIT = 6, ACTION_MODE_TACKLE = 7, ACTION_MODE_NEEDLE = 8, ACTION_MODE_TURN = 9,
        ACTION_MODE_APPROACH = 10, ACTION_MODE_KEEP_DISTANCE = 11, ACTION_MODE_ESCAPE = 12, ACTION_MODE_JUMP = 13,
        ACTION_MODE_FREEZE = 14
    };

    Em308ParmCrab(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em308ParmCrab();                             // slot 0  0x802F726C
    virtual bool Query();                                 // slot 1  0x802F73FC
    virtual void Execute();                               // slot 2  0x802F7E0C
    virtual void Draw();                                  // slot 3  0x802F83E4
    virtual void UpdateCollision();                       // slot 6  0x802F8678
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x802F87E0
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x802F8A60
    virtual float GetBetobetoScale() { return 8.0f; }     // slot 22 0x802FC848
    virtual void StartAppear(const atn::Vector3& position, const atn::Vector3& offset);  // slot 30 0x802F8CA4
    virtual float GetConditionEffScale() const { return 3.5f; }  // slot 34 0x802FC840
    virtual void ControlDead();                           // slot 57 0x802FB39C

    // The names are descriptive.
    void UpdateMove();                                   // 0x802F8EBC, name descriptive: moves
    void SelectAction();                                 // 0x802F93F0, name descriptive: selects the next action
    void UpdateNeedle();                                 // 0x802F97B8, name descriptive: shoots needles
    // 0x802F9F3C, name descriptive: turns, then starts the action it turned for
    void UpdateTurn();
    void UpdateApproach();                               // 0x802FA2F4, name descriptive: comes near
    void UpdateKeepDistance();                           // 0x802FA764, name descriptive: keeps the distance of a tackle
    void UpdateEscape();                                 // 0x802FB0C4, name descriptive: flees to a base point
    void StartTackle(CharaTask* target);                 // 0x802FB6AC, name descriptive: starts to tackle
    void StartNeedle(CharaTask* target);                 // 0x802FBA30, name descriptive: starts to shoot needles
    // 0x802FBE00, name descriptive: starts to turn; false if it faces the target already
    bool StartTurn(CharaTask* target, int nextMode);
    void StartDeath();                                   // 0x802FC188, name descriptive: dies
    void StartEscape(CharaTask* target);                 // 0x802FC2E0, name descriptive: starts to flee

    // Inlined in the game; the names are descriptive.
    int GetWaitTime() const;
    void ResetAction();
    void ChangeActionMode(int mode);
    void StartWait();
    void StartApproach(CharaTask* target);
    void StartKeepDistance(CharaTask* target);
    void UpdateJump();
    void StartFreeze();
    void StartJump(const atn::Vector3& position, const atn::Vector3& offset);

    int mActionTimer;                     // +0x14B0, 0x802F6E9C
    int mUnk14B4;                         // +0x14B4, 0x802F6EA0, only set by the constructor
    char mMoveSE[0x20];                   // +0x14B8, "MoveSE" in the csv file
    atn::SoundHandle mUnk14D8;            // +0x14D8, constructed at 0x802F6EA4, never used
    atn::EfpFile mUc007Efp;               // +0x14DC, constructed at 0x802F6EAC
    int mNeedleChargeTime;                // +0x14E8, "NeedleChargeTime"
    int mNeedleChargeTime2;               // +0x14EC, "NeedleChargeTime2"
    float mNeedleDist;                    // +0x14F0, "NeedleDist"
    const db::Skill* mNeedleSkill;        // +0x14F4, "NeedleID"
    float mNeedleTheta;                   // +0x14F8, "NeedleTheta"
    char mNeedleChargeSE[0x20];           // +0x14FC, "NeedleChargeSE"
    atn::SoundHandle mNeedleChargeSound;  // +0x151C, constructed at 0x802F6ED4
    atn::EfpFile mSk002dEfp;              // +0x1520, constructed at 0x802F6EDC
    float mAttackDist;                    // +0x152C, "AttackDist"
    const db::Skill* mTackleSkill;        // +0x1530, "TackleID"
    float mGuardTheta;                    // +0x1534, "GuardTheta"
    int mIsGuardReversed;                 // +0x1538, 0x802F6F18: guards at its back while the needle is out
    int mAfterTurnAction;                 // +0x153C, 0x802FC0AC, action mode after the turn
    int mTurnProgress;                    // +0x1540, 0x802F6F1C, frames of the turn
    float mTurnStartRotation;             // +0x1544, 0x802F6F20, angle before the turn
    float mTurnEndRotation;               // +0x1548, 0x802F6F24, angle after the turn
    atn::Vector3 mAppearSpeed;            // +0x154C, 0x802F8E54, speed of StartAppear
    std::vector<const gs::WarpPoint*> mUnk1558;  // +0x1558, destroyed at 0x802F7364, never used
    const gs::WarpPoint* mFleePoint;  // +0x1564, 0x802F81D0: point that it flees to; never set
    unsigned char mUnk1568[0xC];     // +0x1568, never used
    int mBuildUpTime;                // +0x1574, "BuildUpTime"
    const db::Skill* mBuildUpSkill;  // +0x1578, "BuildUpSkillId"
    int mRecoverInterval;            // +0x157C, "RecoverInterval"
    int mUnk1580;                    // +0x1580, 0x802F6F3C, never read
    float mRecoverRate;              // +0x1584, "RecoverRate"
    float mRecoverStartRate;         // +0x1588, "RecoverStartRate"
    float mRecoverEndRate;           // +0x158C, "RecoverEndRate"
    int mDamagedCount;               // +0x1590, 0x802F6F4C, hits since it last fled, never read
    float mEscapeHpRate;             // +0x1594, "EscapeHpRate"
    float mEscapeSpeed;              // +0x1598, "EscapeSpeed"
    const gs::WarpPoint* mEscapePoint;// +0x159C, 0x802FC428, point that it flees to
    atn::Vector3 mEscapePosition;    // +0x15A0, 0x802FC70C, position of that point
    std::vector<const gs::WarpPoint*> mBasePoints;// +0x15AC, "BasePoints"
    // Bits of mEnableActions, names from the words of the csv file (0x8074880E and the following).
    enum { ENABLE_MOVE = 1, ENABLE_NORMAL_ATTACK = 2, ENABLE_NEEDLE = 4, ENABLE_RECOVER = 8, ENABLE_RECOVER_MOVE = 16 };
    int mEnableActions;              // +0x15B8, 0x802F6F60, bit flags: 1 "Move", 2 "NormalAttack", 4 "Needle",
                                     // 8 "Recover", 0x10 "RecoverMove"
    CharaTask* mTarget;              // +0x15BC, 0x802F6F64
    unsigned char mUnk15C0[0x4];     // +0x15C0, never used
    CharaTask* mTurnTarget;          // +0x15C4, 0x802FC0B0
    int mUnk15C8;                    // +0x15C8, 0x802F6F68, only set by the constructor
    int mActionState;                // +0x15CC, 0x802F6F6C, step of the action
    int mTimer;                      // +0x15D0, 0x802F6F70
    int mNeedleTimer;                // +0x15D4, 0x802F6F74, frames until the next needles
    int mNeedleChargeFrame;          // +0x15D8, 0x802F9948
    int mAppearJumpTime;             // +0x15DC, 0x802F6F78
    float mEffectCharaScale;         // +0x15E0, "EffectCharaScale"
    atn::Color mBodyColor;           // +0x15E4, 0x802F6F80, color of the materials set by Draw
    atn::EfpFile mUc001Efp;          // +0x15F4, constructed at 0x802F6F90
    atn::EfpFile mSc00301bEfp;       // +0x1600, constructed at 0x802F6F98
    atn::LH_Binary mParamFile;       // +0x160C, constructed at 0x802F6FA4
    atn::MindowsScopePtr mMindows;   // +0x1614, destroyed at 0x802F72B4
    int mDebugDisp;                  // +0x1618, debug label "DebugDisp"
    // +0x161C: tail padding or an unused member
};

#endif  // EM308PARMCRAB_H
