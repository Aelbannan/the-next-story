#pragma once
#ifndef EVENT_POSTSEQUENCE_H
#define EVENT_POSTSEQUENCE_H

#include "MemoryTag.h"
#include "atn/Task.h"

namespace Event {

// Runs after the sequences and hands their camera on. sizeof 0x48, created by Event::Manager (0x8047CF7C) with the
// constructor inlined, primary vtable 0x807900F8.
class PostSequence : public atn::Task {
public:
    explicit PostSequence(atn::Task* parent) : atn::Task(parent) {}
    virtual bool Query() { return true; }  // slot 1, 0x8048FFC4
    virtual void Execute();                 // slot 2, 0x80487C3C
    virtual void Draw() {}                  // slot 3, 0x8048FFC0, empty
    virtual ~PostSequence() { instance_ = 0; }   // slot 0, 0x8048FF60

    static void Create(atn::Task* parent) {  // inlined in the constructor of Event::Manager
        if (instance_ == 0) {
            instance_ = new (MEMORY_TAG_3, "", "", 0) PostSequence(parent);
        }
    }

    static PostSequence* instance_;  // 0x8087F548
};

}  // namespace Event

#endif  // EVENT_POSTSEQUENCE_H
