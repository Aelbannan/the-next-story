#pragma once
#ifndef CHASERNPC_H
#define CHASERNPC_H

#include "CharaManager.h"
#include "atn/Matrix3x4.h"
#include "std/vector.h"

// Character that the player follows in the chase game. sizeof 0x1508 (operator new(0x1508) at
// 0x805A5C30). Constructor 0x801805A4, destructor 0x80180960, vtable 0x8077CAE8 (60 slots, none
// added). Base list: EnemyTask, not NpcTask. There is one at a time.
// The method names are descriptive.
// The names of the members are descriptive, unless a comment says something else.
class ChaserNpc : public EnemyTask {
public:
    // Values of mState. Names descriptive, from what each value does.
    enum {
        STATE_NONE = 0,    // moves like any other character
        STATE_WAIT = 1,
        STATE_WALK = 2,
        STATE_RUN = 3,
        STATE_CAUGHT = 4,  // the player has caught it
        STATE_STOP = 5
    };
    ChaserNpc(atn::Task* parent, const gs::NpcSetPoint* point);  // 0x801805A4

    virtual ~ChaserNpc();        // slot 0, 0x80180960
    virtual void Execute();  // slot 2, 0x801809F4
    virtual void Draw();         // slot 3, 0x80180ADC

    static ChaserNpc* GetInstance();  // 0x8018059C
    // inlined in CharaTask::MoveWithTurn, name descriptive
    bool IsPushable() const {
        return mState != STATE_WAIT && mState != STATE_RUN;
    }
    int GetState() const { return mState; }  // inlined in CharaTask::MoveWithTurn, name descriptive

    void SetState(int state);    // 0x8018161C
    void Start();                // 0x8018120C, STATE_WAIT
    void Move();                 // 0x80181284, STATE_RUN
    // Inlined in GameEventScript::ExecComGetChaseInfo, the name is descriptive: number of the next
    // point, 0 if there is none.
    int GetPoint() const { return mPointIndex >= 0 ? mPoints[mPointIndex] : 0; }

private:
    void UpdateState();          // 0x80180AE0, name descriptive: one frame, and the debug text
    void UpdateRun();            // 0x8018128C, name descriptive: STATE_RUN, runs away from the player
    void UpdateWalk();           // 0x801814F0, name descriptive: STATE_WALK
    void ChooseNextPoint();      // 0x80181A64, name descriptive: chooses the next point, away from the player
    void MoveOnPath();           // 0x80181D94, name descriptive: moves along the path
    bool CheckPlayer();          // 0x80182134, is the player in view
    float GetPlayerDistance() const;  // inlined at 0x80180A3C, 0x80180B68, 0x8018100C, 0x801812B8 and 0x80181534

    static ChaserNpc* sInstance;  // 0x8087F090

    int mState;                  // +0x14B0
    std::vector<int> mPoints;    // +0x14B4, numbers of the points of the route
    int mPointIndex;             // +0x14C0, index into mPoints, -1 if none
    float mSpeed;                // +0x14C4, speed; the debug text prints it after "V"
    int mRunFrame;               // +0x14C8, frames in STATE_RUN, counted down in STATE_WAIT
    int mLostFrame;              // +0x14CC, frames without a clear line to the player (ChaserNpc::UpdateRun)
    int mCatchRestFrame;         // +0x14D0, frames until the next catch is possible, counts down
    atn::Matrix3x4 mCatchMtx;    // +0x14D4, place 5 units behind the player in STATE_CAUGHT (ChaserNpc::SetState);
                                 //          not set by the constructor
};

#endif  // CHASERNPC_H
