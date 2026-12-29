#pragma once
#ifndef EM101LITTLEZESYA_H
#define EM101LITTLEZESYA_H

#include "EnemyTask.h"
#include "GameScene.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/SimpleVector.h"
#include "atn/Vector3.h"

class Em101ElderZesya;

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x15D0 (operator new before 0x805A5DF8). Constructor 0x8025C998, destructor 0x8025CDE0, vtable 0x80784958.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em101LittleZesya : public EnemyTask {
public:
    // Values of mAfterWarpAction. Names descriptive.
    enum { AFTER_WARP_SLASH = 1, AFTER_WARP_APPEAR = 2, AFTER_WARP_SHOT = 3 };
    // Values of mActionMode from 8 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_WARP_TO_GOAL = 8, ACTION_MODE_WARP_SLASH = 9, ACTION_MODE_HIGH_JUMP_ATTACK = 10,
        ACTION_MODE_WARP = 11, ACTION_MODE_APPEAR = 12, ACTION_MODE_RECOVER = 13, ACTION_MODE_LIGHT_SWORD = 14
    };

    // Action that starts after a number of frames, sizeof 0x14 (copied as a whole at 0x8025FD54).
    struct Reservation {
        // Values of mAction. Names from the functions StartWarpToGoal, StartHighJump and StartWarpToPoint.
        enum { ACTION_WARP_TO_GOAL = 0, ACTION_HIGH_JUMP = 1, ACTION_WARP_TO_POINT = 2 };
        int mAction;             // +0x00, ACTION_
        int mFrame;              // +0x04, frames left
        atn::Vector3 mPosition;  // +0x08
    };

    Em101LittleZesya(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em101LittleZesya();                    // slot 0  0x8025CDE0
    virtual bool Query();                           // slot 1  0x8025CEF8
    virtual void Execute();                         // slot 2  0x8025D648
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13 0x8025F7D0
    virtual void DamagedSub(AttackInfo& info);      // slot 14 0x8025F8C8

    // Methods, by address. The names are descriptive.
    void ReadParameter();  // 0x8025CFF4, name descriptive: reads the parameter file
    void PauseAction();  // 0x8025D6D0, name descriptive: keeps position and rotation, stops the actions
    void RestartAction();  // 0x8025D704, name descriptive: starts the actions again
    void UpdateAction();  // 0x8025D7B0, name descriptive: runs the current action
    void SelectAction();  // 0x8025D90C, name descriptive: selects the next action
    void UpdateWait();   // 0x8025DE54, name descriptive
    void UpdateAttack();  // 0x8025DE7C, name descriptive: ACTION_MODE_ATTACK
    void StartWarpToPoint();  // 0x8025E008, name descriptive: starts the warp to mWaitPoint
    void UpdateWarp();   // 0x8025E100, name descriptive: ACTION_MODE_WARP: warp, appears for the next action
    void UpdateWarpSlash();  // 0x8025E748, name descriptive: ACTION_MODE_WARP_SLASH: slash after the warp
    void UpdateAppear();  // 0x8025E834, name descriptive: ACTION_MODE_APPEAR: appears at mWaitPoint
    void UpdateRecover();  // 0x8025E930, name descriptive: ACTION_MODE_RECOVER
    void UpdateLightSword();  // 0x8025E9E4, name descriptive: ACTION_MODE_LIGHT_SWORD
    void ShootLightSwords();  // 0x8025EAE4, name descriptive: throws a light sword for every player
    // 0x8025F07C, name descriptive: starts ACTION_MODE_WARP_TO_GOAL: warp to mHighJumpAttackGoal
    void StartWarpToGoal();
    void UpdateWarpToGoal();  // 0x8025F35C, name descriptive: ACTION_MODE_WARP_TO_GOAL: warp to mHighJumpAttackGoal
    void StartHighJump();  // 0x8025F45C, name descriptive: starts ACTION_MODE_HIGH_JUMP_ATTACK
    void UpdateHighJumpAttack();  // 0x8025F754, name descriptive: ACTION_MODE_HIGH_JUMP_ATTACK
    void ReserveAction(const Reservation& reservation);  // 0x8025FE30, name descriptive: starts an action later

    // Inlined at 0x80256D04.
    // name descriptive
    bool IsWarpSlashing() const { return mActionMode == ACTION_MODE_WARP_SLASH && mActionState == 1; }

    atn::LH_Binary mParamFile;                             // +0x14B0, constructed at 0x8025C9D0
    CharaTask* mTarget;                                    // +0x14B8, target, or the leader of the players
    const gs::WarpPoint* mWaitPoint;                    // +0x14BC, "WaitPointID"
    const gs::WarpPoint* mShootPoint;                    // +0x14C0, "ShootPointID"
    atn::SimpleVector<atn::Vector3> mHighJumpAttackPoint;  // +0x14C4, "HighJumpAttackPointID"
    int mActionTimer;                                      // +0x14D0, frames since the start of the action
    unsigned char mUnk14D4[0x18];                          // +0x14D4, never used
    int mBossActPhase;                                     // +0x14EC, 0x8025CA10
    int mPrevBossActPhase;                                 // +0x14F0, mBossActPhase of the last frame
    int mActionState;                                      // +0x14F4, step of the action
    int mActionStopped;                                    // +0x14F8, 1 while the actions are stopped
    atn::Vector3 mStopPosition;                            // +0x14FC, position when they were stopped
    atn::Vector3 mStopRotation;                            // +0x1508, rotation when they were stopped
    int mUnk1514;                                          // +0x1514, 0x8025CA20, only set by the constructor
    float mInitialMoveSpeed;                               // +0x1518, copy of mMoveSpeed
    const db::Skill* mNormalAttack;                        // +0x151C, "NormalAttackID"
    const db::Skill* mHighJumpAttack;                      // +0x1520, "HighJumpAttackID"
    const db::Skill* mLightSword;                          // +0x1524, "LightSwordID"
    const db::Skill* mWarpSlash;                           // +0x1528, "WarpSlashID"
    int mUnk152C;                                          // +0x152C, 0x8025CA30, only set by the constructor
    Em101ElderZesya* mElder;                               // +0x1530, 0x8025CA34
    int mWarpWaitTime;                                     // +0x1534, frames to wait before a warp
    int mAttackWaitTime;                                   // +0x1538, frames to wait before an attack
    int mLightSwordWaitTime;                               // +0x153C, frames to wait before the light swords
    float mActionMotionFrame;                              // +0x1540, motion frame of ACTION_MODE_WARP_SLASH
    unsigned char mUnk1544[0x4];                           // +0x1544, never used
    int mAfterWarpAction;                                  // +0x1548, AFTER_WARP_, 0 for none
    atn::Vector3 mWarpPosition;                            // +0x154C, position after the warp
    float mWarpRotationY;                                  // +0x1558, rotation after the warp
    float mUnk155C;                                        // +0x155C, 0x8025CA58, only set by the constructor
    float mUnk1560;                                        // +0x1560, 0x8025CA5C, only set by the constructor
    float mUnk1564;                                        // +0x1564, 0x8025CA60, only set by the constructor
    float mRecoverRate;                                    // +0x1568, "RecoverRate"
    atn::EfpFile mBs007aEfp;                               // +0x156C, ef_bs007a
    atn::EfpFile mCm00200Efp;                              // +0x1578, cm002_00
    atn::EfpFile mSc019aEfp;                               // +0x1584, ef_sc019a
    // +0x1590, destination of ACTION_MODE_WARP_TO_GOAL and ACTION_MODE_HIGH_JUMP_ATTACK
    atn::Vector3 mHighJumpAttackGoal;
    unsigned char mUnk159C[0xC];                           // +0x159C, never used
    Reservation mReservation;                              // +0x15A8, 0x8025FD58
    int mIsReserved;                                       // +0x15BC, 1 while mReservation is waiting
    int mWaitFrame;                                        // +0x15C0, debug label "WaitFrame"
    float mAttackChanceFrame;                              // +0x15C4, debug label "AttackChanceFrame"
    atn::MindowsScopePtr mMindows;                         // +0x15C8, destroyed at 0x8025CE28
    int mDebugDisp;                                        // +0x15CC, debug label "DebugDisp"

private:
    // Inlined at every use; the names are descriptive.
    void ResetAction(int mode);
    void EndAction();
    void StartAttack();     // ACTION_MODE_ATTACK
    void StartSlash();      // ACTION_MODE_WARP_SLASH
    void StartWarp();       // ACTION_MODE_WARP
    void StartWarpSlash();  // ACTION_MODE_WARP, then ACTION_MODE_WARP_SLASH
    void StartAppear();     // ACTION_MODE_APPEAR
    void StartRecover();    // ACTION_MODE_RECOVER
    void StartShot();       // ACTION_MODE_LIGHT_SWORD
    int GetNearestPoint(const atn::Vector3& position);
    void SetJumpPoint();  // to the reserved position or the middle of the players
    void GetWarpPosition(const CharaTask* target, atn::Vector3& position, float& angle);
};

#endif  // EM101LITTLEZESYA_H
