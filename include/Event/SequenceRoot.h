#pragma once
#ifndef EVENT_SEQUENCEROOT_H
#define EVENT_SEQUENCEROOT_H

#include "MemoryTag.h"
#include "atn/Task.h"

namespace Event {

// Parent of the tasks of the running sequences. sizeof 0x48, created by Event::Manager (0x8047CF7C) with the
// constructor inlined, primary vtable 0x80790130.
class SequenceRoot : public atn::Task {
public:
    explicit SequenceRoot(atn::Task* parent) : atn::Task(parent) {}
    virtual bool Query() { return true; }  // slot 1, 0x80490034
    virtual void Execute() {}               // slot 2, 0x80490030, empty
    virtual void Draw() {}                  // slot 3, 0x8049002C, empty
    virtual ~SequenceRoot() { instance_ = 0; }   // slot 0, 0x8048FFCC

    static void Create(atn::Task* parent) {  // inlined in the constructor of Event::Manager
        if (instance_ == 0) {
            instance_ = new (MEMORY_TAG_3, "", "", 0) SequenceRoot(parent);
        }
    }

    static SequenceRoot* instance_;  // 0x8087F544
};

}  // namespace Event

#endif  // EVENT_SEQUENCEROOT_H
