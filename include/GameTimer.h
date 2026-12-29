#pragma once
#ifndef GAMETIMER_H
#define GAMETIMER_H

#include "atn/Task.h"

// Event timer, sizeof 0x58. Creator 0x803CE4B0 with the constructor inlined in it, destructor 0x803CE550,
// vtable 0x8078BE08.
// The names of the members are descriptive, unless a comment says something else.
class GameTimer : public atn::Task {
public:
    // Values of mState. Names descriptive.
    enum { STATE_STOPPED = 0, STATE_RUNNING = 1, STATE_PAUSED = 2 };
    explicit GameTimer(atn::Task* parent) : atn::Task(parent), mState(STATE_STOPPED), mTime(0), mEndTime(0),
        mCountDown(1) {}
    virtual ~GameTimer();        // slot 0, 0x803CE550
    virtual bool Query();        // slot 1, 0x803CE5B0
    virtual void Execute();  // slot 2, 0x803CE5DC
    virtual void Draw();         // slot 3, 0x803CE684

    // 0x803CE4B0. Named like the creators in LastWorld_tools.rso.
    static GameTimer* SetTask(atn::Task* parent);

    void Start(int time, int countDown);        // 0x803CE688, name descriptive: starts the timer
    void SetPause(int pause);                   // 0x803CE6BC, name descriptive: pauses or resumes it
    void Stop();                                // 0x803CE6FC, name descriptive
    void AddTime(int time);                     // 0x803CE708, name descriptive
    void SubTime(int time);                     // 0x803CE738, name descriptive: subtracts time
    void Load();                                // 0x803CE768, name descriptive: reads the state back from GameTask
    void Save();                                // 0x803CE7E0, name descriptive: keeps the state in GameTask

    static GameTimer* instance_;  // 0x8087F488, name as in the other task singletons

    int mState;      // +0x48, STATE_
    int mTime;       // +0x4C, current time
    int mEndTime;    // +0x50, time at which it stops
    int mCountDown;  // +0x54, counts down if set
};

#endif  // GAMETIMER_H
