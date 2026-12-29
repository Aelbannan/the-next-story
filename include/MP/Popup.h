#pragma once
#ifndef MP_POPUP_H
#define MP_POPUP_H

#include "atn/D2A_Task.h"
#include "atn/TaskGroup.h"

namespace gmk {
class DropItem;
}

namespace MP {
class Popup;
}

namespace MP {

// sizeof 0x90. Creator 0x805012C8 with the constructor inlined in it, destructor 0x80501434, vtable 0x80792A70.
// Shows at up to four dropped weapons in front of the player how their attack differs from that of the own weapon.
// The names of the members are descriptive, unless a comment says something else.
class Popup : public atn::Task {
public:
    static Popup* GetInstance() { return instance_; }        // 0x804D640C, weak
    // sizeof 0xC. The type name is descriptive.
    struct Entry {
        Entry() : mItem(0), mSquareDistance(1e16f), mDirectionDot(0.0f) {}

        gmk::DropItem* mItem;   // +0x00, 0x80501370
        float mSquareDistance;  // +0x04, 0x8050134C: square of the distance to the player
        float mDirectionDot;    // +0x08, 0x80501350: above 0 in front of the player
    };

    explicit Popup(atn::Task* parent);
    virtual ~Popup();            // slot 0, 0x80501434
    virtual bool Query();        // slot 1, 0x80501494
    virtual void Execute();  // slot 2, 0x8050158C

    // 0x805012C8. Named like the creators in LastWorld_tools.rso.
    static Popup* SetTask(atn::Task* parent);

    static Popup* instance_;  // 0x8087F840, name descriptive as in the sister classes

    atn::D2A_TaskGroup<atn::D2A_Task*, 4> mLayouts;  // +0x48, capacity checked at 0x8050139C
    Entry mEntries[4];                               // +0x5C, elements of 0xC bytes
    unsigned char mUnk8C[0x4];                       // +0x8C, never used
};

}  // namespace MP

#endif  // MP_POPUP_H
