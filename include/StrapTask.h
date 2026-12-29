#pragma once
#ifndef STRAPTASK_H
#define STRAPTASK_H

#include "atn/Task.h"
#include "atn/Texture.h"

// Shows the two pictures about the wrist strap before the title, sizeof 0xB8 (0x805A620C). The class name is in the
// RTTI at 0x807975E0, the names of the members are descriptive.
class StrapTask : public atn::Task {
public:
    static StrapTask* SetTask(atn::Task* parent);  // 0x805A620C

    explicit StrapTask(atn::Task* parent);  // 0x805A6270
    virtual ~StrapTask();                   // 0x805A6370
    virtual bool Query();                   // 0x805A6404
    virtual void Execute();                 // 0x805A646C
    virtual void Draw();                    // 0x805A6614

private:
    enum State {
        STATE_SHOW = 0,
        STATE_FADE_IN = 1,
        STATE_FADE_OUT = 2,
        STATE_MESSAGE = 3,     // a text instead of the pictures if the screen has more than 500 lines
        STATE_MESSAGE_END = 4  // the game returns to the Wii Menu
    };

    enum { PAGE_MAX = 2 };

    // Inlined in the constructor and the destructor: 1 if the Nunchuk is required.
    void SetFreestyleRequired(int isRequired);

    int mState;                      // +0x48
    int mStateTime;                  // +0x4C, frames
    int mShowTime;                   // +0x50, frames in STATE_SHOW
    atn::Texture mPages[PAGE_MAX];  // +0x54
};

#endif  // STRAPTASK_H
