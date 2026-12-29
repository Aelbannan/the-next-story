#pragma once
#ifndef GMK_ITEMSLOT_H
#define GMK_ITEMSLOT_H

#include "atn/Vector3.h"
#include "atn/static_string.h"

namespace atn {
class Task;
class D2A_TaskInstance;
}  // namespace atn

namespace db {
struct Item;
}

namespace gmk {

struct ItemSlotAnime;

// Item slot shown over a treasure or an item, sizeof 0xF4. The class name is in LastWorld_tools.rso (gmk::ItemSlot,
// next to gmk::ItemSlotAnime); it is this class by its contents. Used by gmk::DropItem (0x80409438), gmk::TreasureBox,
// gmk::RandomItem and gmk::WindyItem. The constructor and the destructor give the animation back to the
// ItemSlotAnimeBuffer.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class ItemSlot {
public:
    ItemSlot();      // 0x8044D710
    ~ItemSlot();     // 0x8044D884

    // Creates the ItemSlotAnimeBuffer if there is none and takes an animation from it.
    void Create(atn::Task* parent);  // 0x8044D9BC, name descriptive
    int IsLoading();  // 0x8044E1BC, name descriptive: is the animation loading
    // Shows an item at the position. num: number of the item; tableId: treasure table of the items that roll by.
    void SetItem(const atn::Vector3& position, int slotTime, int slotTime2, const db::Item* item, int num, int showName,
                 int tableId);  // 0x8044E418, name descriptive
    int HasItem();      // 0x8044E610, name descriptive: is there an item to give
    void StartSlot();   // 0x8044E644, name descriptive
    void StartSlotL();  // the second part of the slot
    void StopSlot(int skip);  // 0x8044EA34, name descriptive: stops the slot at the item
    int IsFinished() const;  // 0x8044EEC0, name descriptive: has it finished
    void ShowItem();     // 0x8044F14C, name descriptive: shows the item without the slot
    void ShowTakenItem();  // 0x8044F2D4, name descriptive: shows the item that was taken
    // Values of mState, names descriptive from the functions that set them.
    enum {
        STATE_LOAD = 0,
        STATE_WAIT = 1,
        STATE_SET = 2,             // the item is known
        STATE_ROLL = 3,            // StartSlot
        STATE_ROLL_L = 4,          // StartSlotL
        STATE_STOP = 5,
        STATE_SHOW_ITEM = 6,
        STATE_SHOW_TAKEN_ITEM = 7
    };

    void Update();       // 0x8044F434, name descriptive: called every frame
    // 0x8044F96C, name descriptive: passes the position, the texts and the colours on to the layouts
    void SetLayouts();
    void MakeTexts();    // 0x80450590, name descriptive: makes the texts
    void GiveItem();     // 0x80450778, name descriptive: gives the item to the player
    int GetItemId() const;    // 0x80450A5C, name descriptive: id of the item, 0 without one
    int IsRareDrop() const;   // 0x80450A78, name descriptive: is the item rare
    static void FreezeLayouts();  // 0x80450B28, name descriptive: freezes all layouts
    static void MeltLayouts();  // 0x80450B44, name descriptive: melts them again
    // 0x80450B60, name descriptive: is it one of the numbers that stand for a random item
    static int IsRandomItemId(int id);
    // Is there more than one item in the treasure table that can be drawn?
    static int HasSeveralItems(int tableId, int itemId, int fromTreasureBox);  // 0x80450B84, name descriptive
    int GetRandomItemText(wchar_t* text);  // 0x804515A8, name descriptive: text of a random item for the slot

    // inlined at 0x8043A38C; the name is descriptive
    bool IsRolling() const {
        return STATE_ROLL <= mState && mState < STATE_STOP;
    }
    // inlined at 0x8043A38C; the name is descriptive
    bool IsRollingOrPop() const {
        return IsRolling() || mState == STATE_SHOW_TAKEN_ITEM;
    }
    // inlined at 0x804354C4; the name is descriptive
    bool IsStopped() const {
        return mState == STATE_STOP || mState == STATE_SHOW_ITEM;
    }
    // Inlined in ItemSlot::SetLayouts; the name is descriptive.
    bool IsWaiting() const { return mState == STATE_WAIT || mState == STATE_SET; }
    int GetShowRareWaiting() const { return mShowRareWaiting; }  // inlined at 0x8040A3A8; the name is descriptive

    ItemSlotAnime* mAnime;                     // +0x00
    int mState;                                // +0x04, STATE_ value
    atn::Vector3 mPosition;                    // +0x08
    float mScale;                              // +0x14, 1, scale
    int mSlotTime;                             // +0x18, frames until StartSlotL
    int mSlotTime2;                            // +0x1C, frames until StopSlot
    const db::Item* mItem;                     // +0x20
    int mNum;                                  // +0x24, number of the item
    int mTableId;                              // +0x28, treasure table, 0: any items
    atn::static_string<32, wchar_t> mText[3];  // +0x2C, texts of the slot, the second one is that of the item
    unsigned int mHasSlot : 1;                 // +0xEC, 1: with the slot
    unsigned int mShowName : 1;                // 1: show the name of the item
    unsigned int mUnkEC_20 : 1;                // 1, 0 for DropItem: the rare layout only in the first 30 frames
    unsigned int mAutoShowItem : 1;            // 1
    unsigned int mEnableRare : 1;              // 1
    unsigned int mShowRareWaiting : 1;         // 0
    unsigned int mHideRare : 1;                // 0
    unsigned int mSameKindOnly : 1;            // 0
    unsigned int mUnkED : 24;                  // +0xED, never used
    int mIsItemPop;                            // +0xF0, 1 after ShowTakenItem

private:
    // Inlined in all of the functions that need the layouts; the names are descriptive.
    void TakeAnime();
    void ReleaseAnime();
    atn::D2A_TaskInstance* GetSlotOk() const;
    atn::D2A_TaskInstance* GetItemPop() const;
    int IsRare() const;
    void EndItemPop();
    void MakeText(wchar_t* text) const;
};

}  // namespace gmk

#endif  // GMK_ITEMSLOT_H
