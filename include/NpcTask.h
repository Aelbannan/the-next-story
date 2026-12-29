#pragma once
#ifndef NPCTASK_H
#define NPCTASK_H

#include "CharaTask.h"

// sizeof 0x1438 (operator new(0x1438) at 0x80547C64). The constructor is inlined into 0x80547C2C,
// destructor 0x80547D20, vtable 0x80794788 (55 slots, none added). Base list 0x80794864: CharaTask,
// not BattleCharaTask. The method names other than GetNext are descriptive.
// The names of the members are descriptive, unless a comment says something else.
class NpcTask : public CharaTask {
public:
    NpcTask(atn::Task* parent, int charaId);  // passes 1 as the type of CharaTask
    virtual ~NpcTask();                       // slot 0, 0x80547D20
    virtual bool Query();                     // slot 1, 0x80547D9C
    virtual void Execute();                   // slot 2, 0x80547DC4
    virtual void Draw();                      // slot 3, 0x80547DF8

    static NpcTask* SetTask(atn::Task* parent, int charaId);  // 0x80547C2C

    void LinkTail(NpcTask* task);     // 0x80547DFC
    void Unlink(NpcTask* task);       // 0x80547E18
    NpcTask* GetNext() { return mNext; }
    NpcTask* GetPrev();               // 0x80547E48, the last NPC for the first one

private:
    NpcTask* mNext;  // +0x1424

public:
    // Written and read from outside the class.
    int mIsTpc;        // +0x1428, 1 for the five NPCs that 0x80547984 creates and in 0x803C0634; 0x80014A5C tests it
    int mCrowdTypeNo;  // +0x142C, initially -1; index of the table row the NPC was made from (CrowdManager::AddNpc)

private:
    int mUnk1430[2];  // +0x1430, never used
};

#endif  // NPCTASK_H
