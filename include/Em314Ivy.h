#pragma once
#ifndef EM314IVY_H
#define EM314IVY_H

#include "GameScene.h"
#include "SpecialEnemyBase.h"
#include "atn/Matrix3x4.h"
#include "atn/SimpleVector.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x15C0 (operator new before 0x805A58B0). Constructor 0x80310330, destructor 0x80310458, vtable 0x807883D0.
// A plant that hides in the ground, appears at one of the connected points of the scene and catches a character.
// The members named after a text are filled from that entry of the parameter file by Em314Ivy::ReadParameter.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em314Ivy : public SpecialEnemyBase {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that update them and the words of the csv
    // file in the comments.
    enum {
        ACTION_MODE_IDLE = 6,
        ACTION_MODE_APPEAR = 7,
        ACTION_MODE_HIDE = 8,
        ACTION_MODE_WAIT = 9,
        ACTION_MODE_HIDDEN = 10,  // HideWaitFrame
        ACTION_MODE_CATCH = 11,   // CatchDistance
        ACTION_MODE_HOLD = 12,    // HoldDamageInterval
        ACTION_MODE_RELEASE = 13  // ReleaseForce
    };
    Em314Ivy(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em314Ivy();                                  // slot 0  0x80310458
    virtual bool Query();                                 // slot 1  0x803104D4
    virtual void Execute();                               // slot 2  0x80310EF8
    virtual void Draw();                                  // slot 3  0x80311090
    virtual void SetMindows(atn::MindowsFolder* folder);  // slot 10 0x8031348C
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x803111AC
    virtual bool CanFight();                              // slot 60 0x803130DC
    virtual void StartIdle();                             // slot 61 0x8031131C
    virtual void SetActionMode(int mode);                 // slot 62 0x80311364
    virtual void UpdateActionMode();                      // slot 63 0x80311BB8
    virtual void UpdateAction();                          // slot 64 0x803123D0
    virtual int PreDamaged(AttackInfo& info);            // slot 65 0x80311130

    void ReadParameter(const char* data, unsigned int size);  // 0x80310C64, name descriptive: reads the parameter file
    // 0x80312EF8, name descriptive: finds the nearest or a provoking player while it waits or is hidden
    void FindTargetPlayer();
    void CatchChara(CharaTask* chara);              // 0x8031319C, name descriptive: catches a character
    void StoreDamageSpheres();                      // inlined in two functions, the name is descriptive
    void RestoreDamageSpheres();                    // inlined in Em314Ivy::UpdateActionMode, the name is descriptive
    void UpdateColliCapsule(const char* nodeName);  // inlined in Em314Ivy::Execute, the name is descriptive
    int GetReleaseMode() const;                     // inlined in three functions, the name is descriptive
    void ThrowCaughtChara();                        // 0x803132D0, name descriptive: throws the caught character away

    atn::Vector3 mSetPointRotation;  // +0x14D4, rotation of the set point (0x80310378)
    float mTargetSquareDistance;     // +0x14E0, square of the distance to the target (0x80312734)
    CharaTask* mCaughtChara;         // +0x14E4, caught character (0x803131AC)
    atn::Matrix3x4* mCatchPointMatrix;  // +0x14E8, node "catch_point" that holds it (0x803131F4)
    int mSkillId;                  // +0x14EC, "SkillId"
    int mHideWaitFrame;            // +0x14F0, "HideWaitFrame"
    int mReleaseWaitFrame;         // +0x14F4, "ReleaseWaitFrame"
    int mHoldDamageInterval;       // +0x14F8, "HoldDamageInterval"
    float mReleaseForce;           // +0x14FC, "ReleaseForce"
    float mAppearDistance;         // +0x1500, "AppearDistance"
    float mHideDistance;           // +0x1504, "HideDistance"
    float mCatchDistance;          // +0x1508, "CatchDistance"
    int mActionWaitFrame;          // +0x150C, frames to wait before it appears or catches (0x80312558)
    // +0x1510, damage spheres put aside while it hides (0x80311570)
    atn::SimpleVector<DamageSphere> mHiddenDamageSpheres;
    atn::static_vector<const gs::MovePoint*, 32> mAppearPoints;  // +0x151C, points where it can appear (0x80310634)
    int mRandomPosition;           // +0x15A0, "RandomPosition"
    int mIsHit;                    // +0x15A4, it was hit (0x80311214)
    int mResetInBattle;            // +0x15A8, hidden before the battle; reset when it starts
    int mStrong;                   // +0x15AC, "Strong"
    EventFlag mCatchNotifyFlag;    // +0x15B0, "CatchNotifyFlag"
    int mDebugDisp;                // +0x15B8, debug label "DebugDisp"
    // +0x15BC: tail padding or an unused member
};

#endif  // EM314IVY_H
