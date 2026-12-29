#pragma once
#ifndef EM316LASERSPHERE_H
#define EM316LASERSPHERE_H

#include "EnemyTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/Matrix3x4.h"
#include "atn/MindowsScopePtr.h"
#include "atn/ModelBase.h"
#include "atn/Vector3.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1CA0 (operator new before 0x805A5CC0). Constructor 0x803161F8, destructor 0x8031AF88, vtable 0x80788760.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em316LaserSphere : public EnemyTask {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_APPEAR = 6, ACTION_MODE_MOVE = 7, ACTION_MODE_CHARGE = 8, ACTION_MODE_LASER = 9,
        ACTION_MODE_TURN_AROUND = 10, ACTION_MODE_STAGGER_END = 11, ACTION_MODE_STAGGER = 12
    };

    Em316LaserSphere(atn::Task* parent, const gs::NpcSetPoint* point);

    // The destructor (slot 0, 0x8031AF88) is not declared: it stands behind vector<unsigned long>::insert, where
    // the compiler puts one that it makes itself; one written in the class would come before it.
    virtual bool Query();                                 // slot 1  0x803165EC
    virtual void Execute();                               // slot 2  0x80316A68
    virtual void Draw();                                  // slot 3  0x80317040
    virtual void Damaged(AttackInfo& info, int unused);   // slot 13 0x80317110
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x80317188
    virtual void StartAppear(const atn::Vector3& position, const atn::Vector3& offset);  // slot 30 0x80317360
    virtual bool IsAboutToAttack();                       // slot 55 0x8031ACAC
    virtual void ControlDead();                           // slot 57 0x80319090

    // The names are descriptive.
    void CountPlayerSpheres();  // 0x803176D0, name descriptive: numbers and counts the spheres of every owner player
    void SelectTarget();  // 0x80317EA0, name descriptive
    void SelectAction();  // 0x80317EF8, name descriptive: decides the next action
    void UpdateColliCapsule();  // 0x80318594, name descriptive: updates the collision capsule
    atn::Vector3 GetSpinePosition(CharaTask* chara);  // 0x80318648, name descriptive: position of the node "spine1"
    void TurnToTarget();                         // 0x80318720, name descriptive
    // 0x80318A30, name descriptive: first player that attacks the sphere; it moves away from him
    PlayerTask* FindAttackingPlayer();
    bool IsAttackedByPlayer(PlayerTask* player);  // 0x80318AA4, name descriptive: does this player attack the sphere
    void fn_80318F98();  // 0x80318F98, empty; called before SelectAction
    void UpdateStaggerEnd();  // 0x80318F9C, name descriptive: ACTION_MODE_STAGGER_END
    void UpdateFirstMove();  // 0x803191FC, name descriptive: ACTION_MODE_APPEAR: moves to its first position
    // 0x80319384, name descriptive: ACTION_MODE_MOVE and ACTION_MODE_STAGGER: moves from mMoveStart to mMoveEnd
    void UpdateMoveBetween();
    void UpdateCharge();  // 0x80319578, name descriptive: ACTION_MODE_CHARGE
    void UpdateLaser();  // 0x8031958C, name descriptive: ACTION_MODE_LASER
    // 0x803199A4, name descriptive: ACTION_MODE_TURN_AROUND: turns around the target; never runs
    void UpdateTurnAround();
    void StartDefaultMode();  // 0x80319C10, name descriptive: back to ACTION_MODE_NORMAL
    void StartLaser();   // 0x80319C90, name descriptive: starts ACTION_MODE_LASER
    void StartDeath();   // 0x8031A484, name descriptive: ACTION_MODE_DEAD, after the death
    // 0x8031A670, name descriptive: starts ACTION_MODE_MOVE to a place beside the target, away from player
    void StartMoveAside(PlayerTask* player);
    void ClearCounter();
    void Appear(const atn::Vector3& position, const atn::Vector3& offset);  // ACTION_MODE_APPEAR
    void StartMove();                                           // ACTION_MODE_MOVE
    void StartCharge();                                         // ACTION_MODE_CHARGE, before the laser
    void StartStagger();                                        // ACTION_MODE_STAGGER, after some skills
    bool Move();  // inlined in Em316LaserSphere::UpdateMoveBetween
    void SetLaserWait();
    int GetTurnSide(CharaTask* chara);
    atn::Vector3 GetMovePosition(CharaTask* chara);
    // The leader while he attracts the hate, otherwise the owner of the sphere.
    PlayerTask* GetOwnerPlayer() const {
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        return player->GetAttractHate() ? player : mTargetPlayer;
    }

    static float mTurnAngle;     // 0x8087F3F0, 70 degrees
    static int mIsCountUpdated;  // 0x8087F3F4, cleared by Draw

    atn::LH_Binary mParamFile;            // +0x14B0, constructed at 0x80316234
    CharaTask* mTargetChara;              // +0x14B8, 0x8031624C
    int mUnk14BC;                         // +0x14BC, 0x80316258, only cleared
    int mActionTimer;                     // +0x14C0, 0x8031625C
    int mUnk14C4;                         // +0x14C4, 0x80316260, never read
    int mOwnerSphereNo;                   // +0x14C8, 0x80316264, number among the spheres of its player, never read
    int mOwnerSphereNum;                  // +0x14CC, 0x80316268, how many spheres that player has; never read
    int mTarget;                          // +0x14D0, 0x8031626C
    PlayerTask* mTargetPlayer;            // +0x14D4, 0x80316270
    atn::Vector3 mUnk14D8;                // +0x14D8, constructed at 0x80316274, never read
    atn::Vector3 mAppearPosition;         // +0x14E4, constructed at 0x80316288
    float mAppearMoveRate;                // +0x14F0, debug label "AppearMoveRate"
    atn::Vector3 mUnk14F4;                // +0x14F4, constructed at 0x803162A4, only set by the constructor
    float mMoveLengthBase;                // +0x1500, 0x803162B0
    atn::Vector3 mMoveStart;              // +0x1504, constructed at 0x803162B4
    atn::Vector3 mMoveEnd;                // +0x1510, constructed at 0x803162BC
    float mMoveRate;                      // +0x151C, 0x803172E8
    int mMoveTimer;                       // +0x1520, 0x803162C0: frames since the last move
    CharaTask* mTurnTarget;               // +0x1524, 0x803162C8
    atn::Vector3 mTurnStartDirection;     // +0x1528, constructed at 0x803162CC
    float mCurrentTurnAngle;              // +0x1534, 0x80319AC8
    float mGoalTurnAngle;                 // +0x1538, 0x8031AB38
    int mUnk153C;                         // +0x153C, 0x803162D8, only set by the constructor
    atn::Vector3 mFallMove;               // +0x1540, constructed at 0x803162E4
    float mFallAcceleration;              // +0x154C, 0x8031A61C
    atn::EfpFile mUc066Efp;               // +0x1550, constructed at 0x803162EC
    atn::Vector3 mLaserDirection;         // +0x155C, constructed at 0x80316300
    atn::Vector3 mLaserStartPosition;     // +0x1568, 0x80316314, own position at the start of the laser; never read
    int mAttackWaitTimer;                 // +0x1574, 0x8031631C
    int mUnk1578;                         // +0x1578, 0x80316324, only cleared
    const db::Skill* mLaser;              // +0x157C, 0x803168B0
    const db::Skill* mTackle;             // +0x1580, 0x803168DC
    atn::EffFile mSk043c01Eff;            // +0x1584, constructed at 0x80316328
    atn::EfpFile mSk043aEfp;              // +0x1590, constructed at 0x80316330
    atn::EffFile mSk043g01Eff;            // +0x159C, constructed at 0x80316338
    atn::EffFile mSk043g02Eff;            // +0x15A8, constructed at 0x80316340
    CharaTask* mLaserTarget;              // +0x15B4, 0x80316344
    atn::Matrix3x4 mLaserMatrix;          // +0x15B8, constructed at 0x8031634C
    atn::Matrix3x4 mLaserBaseMatrix;      // +0x15E8, constructed at 0x80316354
    atn::Matrix3x4 mLaserHitMatrix;       // +0x1618, constructed at 0x8031635C
    atn::ModelBase mAfterimageModels[3];  // +0x1648, constructed at 0x8031637C with 9 as the attributes (0x803165E4)
    int mLaserWait;                       // +0x1C84, debug label "LaserWait"
    int mMoveWait;                        // +0x1C88, debug label "MoveWait"
    atn::MindowsScopePtr mMindows;        // +0x1C8C, constructed at 0x80316390
    int mDebugDisp;                       // +0x1C90, debug label "DebugDisp"
    int mDebugLog;                        // +0x1C94, debug label "DebugLog"
    int mUnk1C98;                         // +0x1C98, 0x803163B0, only set by the constructor
    int mUnk1C9C;                         // +0x1C9C, 0x803163B4, only set by the constructor
};

#endif  // EM316LASERSPHERE_H
