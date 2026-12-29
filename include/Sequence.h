#pragma once
#ifndef SEQUENCE_H
#define SEQUENCE_H

#include "atn/SequenceHolder.h"
#include "atn/Task.h"

// Makes the SequenceControl and the lists of sequences for it, sizeof 0x14 (0x805728C0). The names of the class, of
// instance_ and of SetNextSequence are in LastWorld_tools.rso, the others are descriptive.
class Sequence {
public:
    static void Create(atn::Task* parent);  // 0x805728C0

    // inlined at 0x803712F0, name in LastWorld_tools.rso, assigned by elimination
    static Sequence* Order() { return instance_; }
    void SetNextSequence(const char* name);  // 0x80572B70: the sequence to start when the current one ends

    static Sequence* instance_;  // 0x8087F9AC

private:
    explicit Sequence(atn::Task* parent);
    // Inlined in the constructor. Defined in the class: the functions of boost for this creator, their guard and
    // vtable stand in front of everything else of the file. The const is in the RTTI string at 0x807600C8, the first
    // mention of the type. The name is descriptive.
    void AddSequence(const char* name, atn::Task* (*creator)(atn::Task* const)) {
        mHolder->Add(atn::SequenceHolder::SequenceUnit(name, creator));
    }
    void AddSequences();       // 0x80572BA4
    void AddDebugSequences();  // 0x8057491C

    atn::Task* mParent;                 // +0x00
    atn::SequenceHolder* mHolder;       // +0x04: given to the SequenceControl
    atn::SequenceHolder* mDebugHolder;  // +0x08: every stage
    atn::SequenceHolder* mUnk0C;        // +0x0C: stays empty here
    atn::SequenceHolder* mUnk10;        // +0x10: stays empty here
};

#endif  // SEQUENCE_H
