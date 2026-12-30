#pragma once
#ifndef PLAYERTASK_H
#define PLAYERTASK_H

#include "BattleCharaTask.h"

// A character of the party. sizeof 0x14B0 (operator new(0x14B0) at 0x8054A430 and 0x8054A468).
// Constructor 0x8054A530, destructor 0x8054A5C8, vtable 0x80794970 (60 slots; the table that
// follows at 0x80794A60 is the jump table of PopupTask::AddPopup). Base list 0x8078A008: BattleCharaTask.
// The link is the only member; everything else a player needs is in the base classes.
//
// SetTask and GetNext are RSO names, the other method names are descriptive.
class PlayerTask : public BattleCharaTask {
public:
    PlayerTask(atn::Task* parent, int type, int charaId);  // 0x8054A530
    virtual ~PlayerTask();                                 // slot 0, 0x8054A5C8
    virtual void Execute();                                // inherited in the game; for CoopPlayers
    // Added after the slots of BattleCharaTask. EnemyTask adds a slot of its own at the same place
    // (0x80180594); GameScene::CountLookTargets adds up the results of one list, 0x8036DDD4 tests for zero.
    virtual int IsLookTarget() { return 0; }               // slot 59, 0x8036545C, name descriptive

    // Creates a FriendArganan or a PlayerTask, depending on the table record of charaId.
    static PlayerTask* SetTask(atn::Task* parent, int type, int charaId);  // 0x8054A3E0

    void LinkTail(PlayerTask* task);  // 0x8054A644
    void Unlink(PlayerTask* task);    // 0x8054A660
    PlayerTask* GetNext() { return mNext; }
    void SetNext(PlayerTask* next) { mNext = next; }
    PlayerTask* GetPrev();            // 0x8054A690, the last player for the first one

private:
    PlayerTask* mNext;  // +0x14AC
};

#endif  // PLAYERTASK_H
