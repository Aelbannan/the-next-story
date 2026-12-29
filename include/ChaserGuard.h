#pragma once
#ifndef CHASERGUARD_H
#define CHASERGUARD_H

#include "CharaManager.h"
#include "atn/Vector3.h"
#include "std/vector.h"

// Guard of the chase game (table record 0x35, see ChaseManager). sizeof 0x1520 (operator new(0x1520)
// at 0x805A5BFC). Constructor 0x8017CB9C, destructor 0x8017D000, vtable 0x8077C970 (60 slots, none
// added). Base list: EnemyTask.
// The method names are descriptive.
// The names of the members are descriptive, unless a comment says something else.
class ChaserGuard : public EnemyTask {
public:
    // Named after the texts of the debug display in ChaserGuard::UpdateState.
    enum State { STATE_START, STATE_CHASE, STATE_DETECT, STATE_CAUGHT, STATE_LOST, STATE_SEARCH, STATE_CLEAR };

    ChaserGuard(atn::Task* parent, const gs::NpcSetPoint* point);  // 0x8017CB9C

    virtual ~ChaserGuard();      // slot 0, 0x8017D000
    virtual void Execute();  // slot 2, 0x8017D0B0
    virtual void Draw();         // slot 3, 0x8017D138

    // 0x8017D13C, name descriptive: called by Execute: runs the state and draws the debug display
    void UpdateState();
    void UpdateChase();          // 0x8017E650, name descriptive: STATE_CHASE
    void UpdateCaught();         // 0x8017E9D8, name descriptive: STATE_CAUGHT
    void UpdateLost();           // 0x8017F118, name descriptive: STATE_LOST
    void UpdateSearch();         // 0x8017F348, name descriptive: STATE_SEARCH
    void SetState(State state);  // 0x8017F4A0
    bool CheckPlayer();          // 0x8017FBEC, true while a player is seen; keeps his position
    void MoveOnPath();           // 0x8017FED0, name descriptive: moves along the path, the speed depends on the state
    bool IsHearing() const;      // inlined at 0x8017DE50, 0x8017E088 and 0x80180138: is the player near enough
    void TurnHead();             // inlined at 0x8017F234, 0x8017F2B4 and 0x8017F408

    State GetState() const { return mState; }  // inlined in ChaseManager::Execute

    State mState;                    // +0x14B0; ChaseManager counts the guards from STATE_CHASE to STATE_LOST
    PlayerTask* mTarget;             // +0x14B4, result of ChaseManager::GetTargetPlayer (0x8017E650)
    atn::Vector3 mLastSeenPosition;  // +0x14B8, where the player was last seen
    atn::Vector3 mLastSeenOffset;    // +0x14C4, mPosition - mLastSeenPosition at that time; not set by the constructor
    int mSeeFrame;                   // +0x14D0, frames the player was seen in a row (ChaserGuard::UpdateLost)
    int mLoseFrame;                  // +0x14D4, frames the player was not seen in a row (ChaserGuard::UpdateLost)
    int mSlowTime;                   // +0x14D8, frames of slower running after it lost the player
    atn::Vector3 mStartPosition;  // +0x14DC, from the scene record
    float mStartRotation;          // +0x14E8, from the scene record
    std::vector<int> mPoints;      // +0x14EC, one-based numbers of the points of the patrol (GameScene::GetMovePointNo)
    unsigned int mPointIndex;      // +0x14F8, index into mPoints, wraps around (ChaserGuard::UpdateSearch)
    int mIsReturning;              // +0x14FC, 1 on the way back, 0 at the next point
    float mHeadTurnSide;           // +0x1500, 1 or -1, side to which the head turns
    int mIsSeeing;                 // +0x1504, 1 while the player is seen (ChaserGuard::UpdateChase)
    int mChaseFrame;               // +0x1508, frames in STATE_CHASE
    ChaserGuard* mFoundGuard;      // +0x150C, guard that found the player before; not set by the constructor
    atn::Vector3 mGatherPosition;  // +0x1510, place beside the guard who found the player
};

#endif  // CHASERGUARD_H
