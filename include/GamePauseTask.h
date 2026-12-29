#pragma once
#ifndef GAMEPAUSETASK_H
#define GAMEPAUSETASK_H

#include "MemoryTag.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Task.h"
#include "boost/function.h"

class GameCamera;
class GameTask;
class PlayerTask;

// sizeof 0x78. Destructor 0x80376A0C, constructor inlined in that of GameTask (0x803658B8), vtable 0x8078A394.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, unless a comment says something else.
class GamePauseTask : public atn::Task {
public:
    // Both are inlined at 0x80365E54.
    GamePauseTask(atn::Task* parent, GameTask* game, GameCamera& camera)
        : atn::Task(parent), mGameTask(game), mCamera(&camera), mPlayer(0), mPauseFrame(0), mWaitFrame(0) {}
    static GamePauseTask* SetTask(atn::Task* parent, GameTask* game, GameCamera& camera) {
        if (parent != 0) {
            return new (MEMORY_TAG_1, "", "", 0) GamePauseTask(parent, game, camera);
        }
        return 0;
    }
    // The destructor (slot 0, 0x80376A0C) is not declared; the game emits it behind the last function of GameTask.cpp.
    virtual void Execute();  // slot 2, 0x80376804

    GameTask* mGameTask;          // +0x48, 0x80365E68
    GameCamera* mCamera;          // +0x4C, 0x80365E6C
    PlayerTask* mPlayer;                  // +0x50, 0x80365E70
    int mPauseFrame;              // +0x54, 0x80365E74: frames that the pause lasts
    int mWaitFrame;               // +0x58, 0x80365E78: frames until the pause starts
    boost::function<void(int)> mCallback;  // +0x5C, called with mPauseFrame (0x803769C4)
    atn::MindowsScopePtr mMindows;  // +0x70, destroyed at 0x80376A54
    unsigned char mUnk74[0x4];      // +0x74, never used
};

#endif  // GAMEPAUSETASK_H
