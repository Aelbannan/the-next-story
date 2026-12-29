#pragma once
#ifndef GIMMICKSTATECOMMAND_H
#define GIMMICKSTATECOMMAND_H

#include "atn/SoundHandle.h"
#include "atn/Task.h"
#include "atn/static_vector.h"

namespace gmk {
struct SeTable;
}  // namespace gmk

class GimmickCommon;

// Child task that runs the commands attached to a gimmick's state. sizeof 0x160 (allocation in
// GimmickStateCommand::SetTask, which inlines the constructor). Vtable 0x8078CB48, destructor 0x803F1474.
// The names of the members are descriptive, unless a comment says something else.
class GimmickStateCommand : public atn::Task {
public:
    // Inlined in GimmickStateCommand::SetTask.
    explicit GimmickStateCommand(GimmickCommon* gimmick);
    virtual ~GimmickStateCommand();  // 0x803F1474
    virtual void Execute();          // 0x803F1508

    static GimmickStateCommand* SetTask(GimmickCommon* gimmick);      // 0x803F1310, name descriptive, creates the task
    void StopSounds(int atOnce);                                      // 0x803F1A38, name descriptive

    // A sound that belongs to the state, sizeof 0x10. Constructor 0x803F13D4, destructor 0x803F1418.
    struct Command {
        Command() : mSeTable(0), mFrame(0), mPlayed(0) {}

        const gmk::SeTable* mSeTable;  // +0x00
        int mFrame;                    // +0x04, frames since the state began
        int mPlayed;                   // +0x08
        atn::SoundHandle mSound;       // +0x0C, only of a loop
    };

    GimmickCommon* mGimmick;  // +0x48
    int mState;               // +0x4C, last state of the gimmick
    int mEnabled;             // +0x50, 1; 0 stops everything
    int mSeEnabled;           // +0x54, 1; 0 starts no new sounds
    int mForceFrame;          // +0x58, set to 1 when the state of the gimmick is forced
    atn::static_vector<Command, 16> mCommands;  // +0x5C
};

#endif  // GIMMICKSTATECOMMAND_H
