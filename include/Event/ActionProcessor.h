#pragma once
#ifndef EVENT_ACTIONPROCESSOR_H
#define EVENT_ACTIONPROCESSOR_H

#include "Event/Action.h"
#include "atn/SingletonNoStatic.h"

namespace Event {

// Code of one type of Action. The class name is in the RTTI (0x80779E28); both functions are pure.
class ActionProcessor {
public:
    // The calls that Notify receives. The names are descriptive.
    enum Mode {
        MODE_START = 0,
        MODE_FADE_IN_END = 1,  // no action uses it
        MODE_FADE_OUT = 2,
        MODE_END = 3,
        MODE_STOP = 4,
        MODE_SKIP = 5,
        MODE_IMPORT = 6,  // converts the positions of the action once; the game never sends it
    };

    // Result of Update: the sequence stops and only this action goes on, until it gives another result. All others
    // make no difference. The name is descriptive.
    enum { RESULT_WAIT = 3 };

    ~ActionProcessor() {}  // not virtual, but 0x8054F384 tests the pointer again before it frees an object

    virtual int Update(Action* action) = 0;            // every frame of the action
    virtual int Notify(Action* action, int mode) = 0;
};

void CreateProcessors();  // 0x8054E578, name descriptive: creates one object of every class
void DeleteProcessors();  // 0x8054F384, name descriptive: deletes them

}  // namespace Event

#endif  // EVENT_ACTIONPROCESSOR_H
