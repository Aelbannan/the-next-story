#pragma once
#ifndef EM310GARGOYLE_H
#define EM310GARGOYLE_H

#include "EnemyTask.h"
#include "atn/EfpFile.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1610 (operator new before 0x805A5778). Constructor 0x8030A144, destructor 0x8030A5D8, vtable 0x807880D0.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em310Gargoyle : public EnemyTask {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum { ACTION_MODE_WAIT = 6, ACTION_MODE_FLY_ROUND = 7, ACTION_MODE_DIVE_ATTACK = 8 };
    // Values of one battle against it, sizeof 0x78; one entry of the table at 0x80787F68. The type name is descriptive.
    // The flags are local flags of GameTask, the points are those of
    // GameScene::mMovePointList (route) and mWarpPointList.
    struct BattleParam {
        // Two points of GameScene::mWarpPointList, sizeof 0x08.
        struct DivePoints {
            int mStart;  // +0x00
            int mEnd;    // +0x04
        };

        int mSetPointNo;                  // +0x00, number of the gs::NpcSetPoint
        int mAppearFlag;                  // +0x04, flag: it is there (0x8030A878)
        int mRiderCountFlag;              // +0x08, flag: 1 with two riders, 2 with one (0x8030A9CC)
        int mUnk0C;                       // +0x0C, never used
        int mRidersDownFlag;              // +0x10, flag: the riders are down (0x8030C980)
        int mStartPointId;                // +0x14, id of the first route point, "sp" in the user data
        int mEndPointId;                  // +0x18, id of the last route point, "ep" in the user data
        int mUnk1C;                       // +0x1C, never used
        int mDropPoint;                   // +0x20, point where the riders get down (0x8030C780)
        int mShootPoint;                  // +0x24, point where it starts to shoot (0x8030C5D8)
        DivePoints mDivePoints[4];        // +0x28
        atn::Vector3 mDiveDirections[4];  // +0x48, not in the table; the constructor stores the direction of each pair
    };

    Em310Gargoyle(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em310Gargoyle();                       // slot 0  0x8030A5D8
    virtual bool Query();                           // slot 1  0x8030A6A0
    virtual void Execute();                         // slot 2  0x8030A848
    virtual void Draw();                            // slot 3  0x8030AF10
    virtual void UpdateCollision();                 // slot 6  0x8030D348
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13 0x8030B41C
    virtual void DamagedSub(AttackInfo& info);      // slot 14 0x8030B5B0
    virtual void InitDamageSphere();                // slot 18 0x8030D5C8
    virtual void UpdateDamageSphere();              // slot 19 0x8030D9F0

    // 0x8030B74C, name descriptive: moves along the curve through four points
    void MoveOnCurve(const atn::Vector3* points, float rate);
    void FlyOnRoute();                                         // 0x8030B92C, name descriptive: flies along the route
    // 0x8030C1A4, name descriptive: lets a rider jump down
    void DropRider(CharaTask* rider, const atn::Vector3& direction);
    // 0x8030C490, name descriptive: ACTION_MODE_FLY_ROUND: flies its round
    void UpdateFlyRound();
    // 0x8030CBC0, name descriptive: ACTION_MODE_DIVE_ATTACK: dives through one of the point pairs
    void UpdateDiveAttack();
    // 0x8030CF84, name descriptive: starts ACTION_MODE_FLY_ROUND, from the first point if start is set
    void StartFlyRound(int start);
    void StartDiveAttack();  // 0x8030D0D8, name descriptive: starts ACTION_MODE_DIVE_ATTACK

    int mDiveState;                    // +0x14B0, 0x8030A190
    int mFrame;                        // +0x14B4, 0x8030A194, frames since the start, never read
    int mUnk14B8;                      // +0x14B8, 0x8030A198, never read
    unsigned char mUnk14BC[0x4];       // +0x14BC, never used
    int mBattleIndex;                  // +0x14C0, index in the table of BattleParam, 0x8030A244
    float mFlySpeed;                   // +0x14C4, speed, 0x8030A19C
    int mUnk14C8;                      // +0x14C8, 0x8030A1A0, only set by the constructor
    float mUnk14CC;                    // +0x14CC, 0x8030A1A4, only set by the constructor
    int mShootTimer;                   // +0x14D0, 0x8030A1A8
    int mShotCount;                    // +0x14D4, 0x8030A1AC
    unsigned char mUnk14D8[0x4];       // +0x14D8, never used
    int mUnk14DC;                      // +0x14DC, 0x8030A1B0, only set by the constructor
    int mReloadTimer;                  // +0x14E0, 0x8030A1B4
    bool mShooting;                    // +0x14E4, 0x8030A1B8
    int mDivePointIndex;               // +0x14E8, index of the point pair, 0x8030C5C8
    int mUnk14EC;                      // +0x14EC, 0x8030A1BC, only cleared
    bool mUnk14F0;                     // +0x14F0, 0x8030A1C0, never read
    bool mIsShotDown;                  // +0x14F1, 0x8030A1C4
    int mRide[3];                      // +0x14F4, "ride1" to "ride3" of the user data, 0x8030A40C
    CharaTask* mRiders[3];             // +0x1500, the riders with these numbers, 0x8030A404
    bool mRidersDropped;               // +0x150C, 0x8030A598
    bool mRemoveRiders;                // +0x150D, 0x8030A1C8
    BattleParam mBattleParam;          // +0x1510, 0x8030A24C
    int mRoutePoint;                   // +0x1588, route point that it flies to, 0x8030A1CC
    int mPrevRoutePoint;               // +0x158C, route point that it comes from, 0x8030A1D0
    float mRouteRate;                  // +0x1590, part of the way between two points, 0x8030AE40
    atn::Vector3 mDiveCurvePoints[5];  // +0x1594, points of the dive, 0x8030ACB0
    float mTilt;                       // +0x15D0, added to the tilt in the curves, always 0, 0x8030A1D4
    atn::EfpFile mUc037Efp;            // +0x15D4, constructed at 0x8030A1D8
    int mDamageCalcMode;               // +0x15E0, debug label "DamageCalcMode"
    atn::Vector3 mPrevNeckPosition;    // +0x15E4, 0x8030AE90
    bool mShootStarted;                // +0x15F0, 0x8030A1E8
    bool mUnk15F1;                     // +0x15F1, 0x8030A1EC, only set by the constructor
    atn::EfpFile mCm008Efp;            // +0x15F4, constructed at 0x8030A1F0
    atn::MindowsScopePtr mMindows;     // +0x1600, destroyed at 0x8030A620
    int mDebugDisp;                    // +0x1604, debug label "DebugDisp"
    float mBulletRotX;                 // +0x1608, debug label "BulletRotX"
    float mBulletRotY;                 // +0x160C, debug label "BulletRotY"
};

#endif  // EM310GARGOYLE_H
