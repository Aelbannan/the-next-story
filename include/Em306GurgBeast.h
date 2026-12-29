#pragma once
#ifndef EM306GURGBEAST_H
#define EM306GURGBEAST_H

#include "GameScene.h"
#include "SpecialEnemyBase.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1568 (operator new before 0x805A546C). Constructor 0x802EE604, destructor 0x802EE7B8, vtable 0x8078778C.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em306GurgBeast : public SpecialEnemyBase {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them. The enum has a
    // name: Em306GurgBeast::UpdateActionMode selects between RUSH_TARGET and RUSH_HOME with a branch; plain
    // numbers would be folded.
    enum ActionMode {
        ACTION_MODE_IDLE = 6,
        ACTION_MODE_WAIT = 7,
        ACTION_MODE_READY_TARGET = 8,  // turns to mRushTarget
        ACTION_MODE_READY_HOME = 9,    // turns to mHomePoint
        ACTION_MODE_RUSH_TARGET = 10,
        ACTION_MODE_RUSH_HOME = 11,
        ACTION_MODE_TURN_AROUND = 12,  // slides on and turns around after the rush
        ACTION_MODE_STOP = 13,         // stands still after the rush
        ACTION_MODE_NO_RIDER = 14,
        ACTION_MODE_GET_ON = 15,       // the player gets on
        ACTION_MODE_RIDDEN = 16,       // ControlByPad
        ACTION_MODE_THROW_OFF = 17     // throws its rider off
    };

    Em306GurgBeast(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em306GurgBeast();                            // slot 0  0x802EE7B8
    virtual bool Query();                                 // slot 1  0x802EE838
    virtual void Execute();                               // slot 2  0x802EEBA8
    virtual void Draw();                                  // slot 3  0x802EEFE0
    virtual void SetMindows(atn::MindowsFolder* folder);  // slot 10 0x802F1490
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x802EF0FC
    virtual void StartIdle();                             // slot 61 0x802EF124
    virtual void SetActionMode(int mode);                 // slot 62 0x802EF16C
    virtual void UpdateActionMode();                      // slot 63 0x802EF5FC
    virtual void UpdateAction();                          // slot 64 0x802F0328
    virtual int PreDamaged(AttackInfo& info);            // slot 65 0x802EF01C

    // 0x802EE9A8, name descriptive: reads the file of the enemy
    void ReadParameter(const char* data, unsigned int size);
    // Moves the beast while the player rides it: the wanted rotation and how far the stick is moved, 0 to 1.
    void MoveRidden(const atn::Vector3& targetRotation, float power);  // 0x802F09D4, name descriptive
    void SelectRiddenMotion();            // 0x802F0F60, name descriptive: chooses the motion of the ridden beast
    void PlaceRider();                    // 0x802F1120, name descriptive: places the riding player on the seat
    void GetOn(CharaTask* player);        // 0x802F1240, name descriptive: the player gets on
    // 0x802F1320, name descriptive: the player gets off; if release is set, the beast waits for the next ride
    void GetOff(int release);

    void ControlByPad();                            // inlined in UpdateActionMode; the name is descriptive
    void SelectHomePoint();                         // inlined in UpdateActionMode; the name is descriptive
    void UpdateColliCapsule();                      // inlined in Execute; the name is descriptive

    CharaTask* mRushTarget;         // +0x14D4, 0x802EE658, target of the rush (0x802EF7B8)
    atn::Vector3 mRushDirection;    // +0x14D8, 0x802EF264
    int mRide;                      // +0x14E4, 0x802EE6C0
    CharaTask* mRider;              // +0x14E8, 0x802EE6BC, enemy that rides the beast
    int mSkillId;                   // +0x14EC, 0x802EE668, "SkillId" in the file
    int mWaitFrame;                 // +0x14F0, 0x802EE66C, "WaitFrame" in the file
    atn::static_vector<const gs::WarpPoint*, 8> mHomePoints;  // +0x14F4, 0x802EE670, "HomePoint" in the file
    const gs::WarpPoint* mHomePoint;        // +0x1518, 0x802EE674, home point the beast goes back to
    atn::MindowsScopePtr mMindows;  // +0x151C, destroyed at 0x802EE7FC
    int mUnk1520;                   // +0x1520, 0x802EE67C, possibly the folder returned by CreateFolder; only set by
                                    // the constructor
    int mRidePlayer;                // +0x1524, 0x802EE680
    int mReride;                    // +0x1528, 0x802EE684
    CharaTask* mRidingPlayer;       // +0x152C, 0x802EE6C4, player that rides the beast
    atn::Matrix3x4* mSeatMatrix;    // +0x1530, 0x802EE688, matrix of the node "seatpoint"
    int mUnk1534;                   // +0x1534, 0x802EE68C, only set by the constructor
    int mUnk1538;                   // +0x1538, 0x802EE690, only set by the constructor
    int mUnk153C;                   // +0x153C, cleared when the inertia is below 0.4; nothing sets it
    int mAttackHitId;               // +0x1540, 0x802EE698
    int mAttackHitIdTimer;          // +0x1544, 0x802EE69C
    int mHitsRider;                 // +0x1548, 0x802EE6A0: the rider is hit instead of the beast
    int mIsFast;                    // +0x154C, 0x802EE6A4: the button for more speed is held
    int mNoRiderTime;               // +0x1550, 0x802EE6A8: frames until it is an enemy again when nobody rides it
    int mPlayerHitRest;             // +0x1554, 0x802EE6AC: hits that the riding player can take at full speed
    int mRiderHitRest;  // +0x1558, 0x802EE6B0: hits that mRider can take; at 0 ACTION_MODE_THROW_OFF follows
    int mNoTargetTime;              // +0x155C, 0x802EE6B4: frames until the ride ends without a target
    float mMoveLength;              // +0x1560, 0x802EE6B8
    // +0x1564: tail padding or an unused member
};

#endif  // EM306GURGBEAST_H
