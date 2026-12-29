#pragma once
#ifndef EVENT_NODE_H
#define EVENT_NODE_H

#include "atn/SimpleString.h"

namespace Event {

// Common base of Sequence, Cut, Channel, Section, Label and Action, sizeof 0x8 (destructor 0x80537784).
class Node {
public:
    Node() {}
    virtual ~Node() {}

    void SetName(const char* name) { mName.Set(name); }
    const char* GetName() const { return mName.c_str(); }  // weak at 0x80222A24

private:
    atn::SimpleStringBase<char, 0> mName;  // +0x04
};

}  // namespace Event

#endif  // EVENT_NODE_H
