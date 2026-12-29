#ifndef BOOTTASK_H
#define BOOTTASK_H

#include "atn/Task.h"

class BootTask : public atn::Task {
public:
    static atn::Task* Create(atn::Task* const parent);  // type in the RTTI string at 0x807600C8

    explicit BootTask(atn::Task* parent) : atn::Task(parent), mState(0) {}
    virtual ~BootTask() {}
    virtual bool Query();
    virtual void Execute();

private:
    int mState;     // +0x48
    int mUnk4C;     // +0x4C, sizeof(BootTask) == 0x50, never used
};

#endif  // BOOTTASK_H
