#pragma once
#ifndef CROSSBOWMENUTASK_H
#define CROSSBOWMENUTASK_H

#include "atn/Color.h"
#include "atn/Task.h"
#include "atn/static_vector.h"

namespace atn {
class D2A_Task;
}  // namespace atn

namespace db {
struct Item;
}  // namespace db

// sizeof 0x168. Creator 0x801E9398 with the constructor inlined in it, destructor 0x801E9464, vtable 0x8078298C.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, unless a comment says something else.
class CrossbowMenuTask : public atn::Task {
public:
    // Values of mAnimeKind. Names descriptive, from the parts of the layout that they play.
    enum { ANIME_NONE = 0, ANIME_OPEN = 1, ANIME_PREV = 2, ANIME_NEXT = 3 };
    // sizeof 0x14, icon index and color returned by GetArrowIcon. The name is descriptive.
    struct ArrowIcon {
        int mIndex;         // +0x00
        atn::Color mColor;  // +0x04
    };

    explicit CrossbowMenuTask(atn::Task* parent);
    virtual ~CrossbowMenuTask();  // slot 0, 0x801E9464
    virtual bool Query();         // slot 1, 0x801E94D4
    virtual void Execute();       // slot 2, 0x801E97E8
    virtual void Draw();          // slot 3, 0x801E996C

    // 0x801E9398. Named like the creators in LastWorld_tools.rso.
    static CrossbowMenuTask* SetTask(atn::Task* parent);

    // Set by SetTask, cleared by the destructor.
    static CrossbowMenuTask* instance_;  // 0x8087F120, name descriptive as in the sister classes

    void MakeItemList();                        // 0x801E9544, name descriptive: rebuilds mItemIds
    void ResetCursor();                         // 0x801E97DC, name descriptive: resets selection to 0
    void SetArrowSlot(int index, int slot);     // 0x801E9B84, name descriptive: updates one arrow slot in the layout
    void Open();                                // 0x801E9EA4, name descriptive: restarts open animation and marks dirty
    void MoveSelection(int step, int animate);  // 0x801E9ECC, name descriptive: selects another entry
    int GetSelectedSkillId() const;             // 0x801EA01C, name descriptive
    void UseSelectedArrow();                    // 0x801EA0B4, name descriptive: consumes one of the selected arrow
    // 0x801EA11C, name descriptive: icon index and color for an arrow item
    ArrowIcon GetArrowIcon(const db::Item* item);

    atn::D2A_Task* mLayout;      // +0x48, /data/d2anime/ui_bowgun_select.d2a
    atn::static_vector<int, 64> mItemIds;  // +0x4C, one per entry, 0: none (CrossbowMenuTask::UseSelectedArrow)
    int mCursor;                 // +0x150, index of the selected entry (CrossbowMenuTask::UseSelectedArrow)
    int mIsDirty;                // +0x154, 0x801E9420: the items are read again
    int mDefaultItemId;          // +0x158, 0x801E9424: item of the normal arrow, from GLOBAL_FLAG_DEFAULT_ARROW
    int mAnimeKind;              // +0x15C, 0x801E9428: ANIME_, motion of the layout
    int mIsSingle;               // +0x160, 0x801E942C: there is only one kind of arrow
    unsigned char mUnk164[0x4];  // +0x164, never used
};

#endif  // CROSSBOWMENUTASK_H
