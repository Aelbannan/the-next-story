#pragma once
#ifndef EM308INVERTCRAB_H
#define EM308INVERTCRAB_H

#include "EnemyTask.h"
#include "GameScene.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/SoundHandle.h"
#include "atn/Vector3.h"
#include "std/vector.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x15D8 (operator new before 0x805A5918). Constructor 0x802F1524, destructor 0x802F18E0, vtable 0x80787938.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em308InvertCrab : public EnemyTask {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_WAIT = 6, ACTION_MODE_TACKLE = 7, ACTION_MODE_NEEDLE = 8, ACTION_MODE_TURN = 9,
        ACTION_MODE_APPROACH = 10, ACTION_MODE_KEEP_DISTANCE = 11, ACTION_MODE_ESCAPE = 12, ACTION_MODE_JUMP = 13,
        ACTION_MODE_RECOVER = 14, ACTION_MODE_FALL = 15, ACTION_MODE_FALL_END = 16, ACTION_MODE_DOWN = 17,
        ACTION_MODE_FINISHED = 18
    };

    Em308InvertCrab(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em308InvertCrab();                           // slot 0  0x802F18E0
    virtual bool Query();                                 // slot 1  0x802F1A2C
    virtual void Execute();                               // slot 2  0x802F2294
    virtual void Draw();                                  // slot 3  0x802F2AF4
    virtual void UpdateCollision();                       // slot 6  0x802F2AF8
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x802F2D1C
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x802F2FA4
    virtual float GetBetobetoScale() { return 8.0f; }     // slot 22 0x802F6E5C
    virtual int GetAttackedSpecialType(CharaTask* attacker);  // slot 24 0x802F3394
    virtual void StartAttackedSpecialType(int type, CharaTask* attacker);  // slot 25 0x802F339C
    virtual void StartAppear(const atn::Vector3& position, const atn::Vector3& offset);  // slot 30 0x802F31D4
    virtual float GetConditionEffScale() const { return 3.5f; }  // slot 34 0x802F6E54
    virtual void ControlDead();                           // slot 57 0x802F59D8

    // The names are descriptive.
    // 0x802F2C50, name descriptive: is it over water (attributes of the ground below)
    bool IsOverWater();
    void UpdateMove();                                // 0x802F33A0, name descriptive: moves
    void SelectAction();                              // 0x802F389C, name descriptive: selects the next action
    void UpdateNeedle();                              // 0x802F3BE8, name descriptive: shoots needles
    // 0x802F42CC, name descriptive: turns, then starts the action it turned for
    void UpdateTurn();
    void UpdateApproach();                            // 0x802F469C, name descriptive: comes near
    void UpdateKeepDistance();                        // 0x802F4A98, name descriptive: keeps the distance of a tackle
    void UpdateEscape();                              // 0x802F5370, name descriptive: flees to a base point
    void UpdateFall();                                // 0x802F566C, name descriptive
    void UpdateFinished();                            // 0x802F58A0, name descriptive: is gone after the finishing blow
    void StartTackle(CharaTask* target);              // 0x802F5BCC, name descriptive: starts to tackle
    void StartNeedle(CharaTask* target);              // 0x802F5F20, name descriptive: starts to shoot needles
    // 0x802F62A0, name descriptive: starts to turn; false if it faces the target already
    bool StartTurn(CharaTask* target, int nextMode);
    void StartDeath();                                // 0x802F66CC, name descriptive: dies
    void StartEscape(CharaTask* target);              // 0x802F693C, name descriptive: starts to flee

    // Inlined in the game; the names are descriptive.
    int GetWaitTime() const;
    void ResetAction();
    void ChangeActionMode(int mode);
    void StartWait();
    void StartApproach(CharaTask* target);
    void StartKeepDistance(CharaTask* target);
    void StartRecover();
    void StartDown();
    void UpdateJump();
    void StartJump(const atn::Vector3& position, const atn::Vector3& offset);

    int mUnk14B0;                         // +0x14B0, 0x802F155C, only set by the constructor
    char mMoveSE[0x20];                   // +0x14B4, "MoveSE" in the csv file
    atn::SoundHandle mUnk14D4;            // +0x14D4, constructed at 0x802F1560, never used
    atn::EfpFile mUc007Efp;               // +0x14D8, constructed at 0x802F1568
    int mNeedleChargeTime;                // +0x14E4, "NeedleChargeTime"
    float mNeedleDist;                    // +0x14E8, "NeedleDist"
    const db::Skill* mNeedleSkill;        // +0x14EC, "NeedleID"
    float mNeedleTheta;                   // +0x14F0, "NeedleTheta"
    char mNeedleChargeSE[0x20];           // +0x14F4, "NeedleChargeSE"
    atn::SoundHandle mNeedleChargeSound;  // +0x1514, constructed at 0x802F1588
    atn::EfpFile mSk002dEfp;              // +0x1518, constructed at 0x802F1590
    float mAttackDist;                    // +0x1524, "AttackDist"
    const db::Skill* mTackleSkill;        // +0x1528, "TackleID"
    float mGuardTheta;                    // +0x152C, "GuardTheta"
    int mAfterTurnAction;                 // +0x1530, 0x802F6548, action mode after the turn
    int mTurnProgress;                    // +0x1534, 0x802F15B0, frames of the turn
    float mTurnStartRotation;             // +0x1538, 0x802F15B4, angle before the turn
    float mTurnEndRotation;               // +0x153C, 0x802F15B8, angle after the turn
    atn::Vector3 mAppearSpeed;            // +0x1540, 0x802F332C, speed of StartAppear
    unsigned char mUnk154C[0x4];          // +0x154C, never used
    const db::Skill* mBuildUpSkill;       // +0x1550, "BuildUpSkillId"
    int mDamagedCount;                    // +0x1554, 0x802F15BC, hits since it last fled
    int mEscapeCount;                     // +0x1558, "EscapeCount"
    float mEscapeSpeed;                   // +0x155C, "EscapeSpeed"
    const gs::WarpPoint* mEscapePoint;  // +0x1560, 0x802F6A78, point that it flees to
    atn::Vector3 mEscapePosition;    // +0x1564, 0x802F6D48, position of that point
    std::vector<const gs::WarpPoint*> mBasePoints;  // +0x1570, "BasePoints"
    // Bits of mEnableActions, names from the words of the csv file (0x807485E5 and the following).
    enum { ENABLE_NORMAL_ATTACK = 2, ENABLE_NEEDLE = 4, ENABLE_RECOVER = 8 };
    int mEnableActions;              // +0x157C, 0x802F15CC, bit flags: 2 "NormalAttack", 4 "Needle", 8 "Recover"
    CharaTask* mTarget;              // +0x1580, 0x802F15D0
    CharaTask* mLastActionTarget;    // +0x1584, 0x802F15D4
    CharaTask* mTurnTarget;          // +0x1588, 0x802F654C
    int mUnk158C;                    // +0x158C, 0x802F15D8, only set by the constructor
    int mActionState;                // +0x1590, 0x802F15DC, step of the action
    int mWasDown;                    // +0x1594, 0x802F15E0
    int mDownTimer;                  // +0x1598, 0x802F15E4
    int mTackleTimer;                // +0x159C, 0x802F15E8
    int mNeedleTimer;                // +0x15A0, 0x802F15EC, frames until the next needles
    int mNeedleChargeFrame;          // +0x15A4, 0x802F3D58
    int mMoveOption;                 // +0x15A8, 0x802F1854: last argument of MoveToWarpPoint and MoveToChara
    atn::EfpFile mUc001Efp;          // +0x15AC, constructed at 0x802F15F0
    atn::EffFile mSp00801Eff;        // +0x15B8, constructed at 0x802F15F8
    atn::LH_Binary mParamFile;       // +0x15C4, constructed at 0x802F1604
    atn::MindowsScopePtr mMindows;   // +0x15CC, destroyed at 0x802F1928
    int mDebugDisp;                  // +0x15D0, debug label "DebugDisp"
    // +0x15D4: tail padding or an unused member
};

#endif  // EM308INVERTCRAB_H
