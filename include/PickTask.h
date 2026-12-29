#pragma once
#ifndef PICKTASK_H
#define PICKTASK_H

#include "atn/Task.h"

// Keeps two flags for every pair of characters. sizeof 0x5150 (allocation in PickTask::SetTask). Vtable 0x807948E8.
// Child of BattleTask; the indices are those of BattleTask::GetCharaIndex.
class PickTask : public atn::Task {
public:
    // Bits of mFlags. Names descriptive.
    enum {
        FLAG_SEES = 1,    // in front of it and not behind a wall
        FLAG_IS_NEAR = 2  // within PickData::mWarnRadius
    };
    enum { CHARA_MAX = 72 };

    PickTask(atn::Task* parent);
    virtual ~PickTask();         // slot 0 0x80548DE8
    virtual bool Query();        // slot 1 0x80548E48
    virtual void Execute();  // slot 2 0x80548E74

    static PickTask* SetTask(atn::Task* parent);  // 0x80548D58, creates it only once

    static PickTask* instance_;  // 0x8087F898, name inferred from the other tasks

private:
    // Inlined at every read of the flags in Execute, the name is descriptive.
    int GetFlags(int i, int j) const { return mFlags[i][j]; }

    unsigned char mUnk48[4];            // +0x48, never used
    int mFlags[CHARA_MAX][CHARA_MAX];   // +0x4C
};

#endif  // PICKTASK_H
