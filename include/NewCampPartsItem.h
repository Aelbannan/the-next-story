#pragma once
#ifndef NEWCAMPPARTSITEM_H
#define NEWCAMPPARTSITEM_H

#include "NewCampPartsBase.h"
#include "db/Item.h"
#include "std/vector.h"

namespace atn {
class D2A_Task;
class D3Anime;
class D3AnimeInstance;
}  // namespace atn

// sizeof 0x138. Creator 0x805169FC, constructor 0x80516A60, destructor 0x80516CA8, vtable 0x80793450.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, except those with the word of a layout,
// csv file or debug label behind them.
class NewCampPartsItem : public NewCampPartsBase {
public:
    enum {
        CATEGORY_NUM = 7,
        ROW_NUM = 10,    // lines of the list
        PART_NUM = 12,
        PART_LIST = 1,   // the board of the list
        PART_CATEGORY = 5,
    };

    enum { STATE_CATEGORY = 0, STATE_LIST = 1 };

    // Line of the list, sizeof 0x18. The names are descriptive.
    struct Entry {
        int mItemId;              // +0x00
        unsigned short mOrder;    // +0x04, from Inventory::ItemStruct::mOrder
        unsigned short mNum;      // +0x06
        int mIsKnown;             // +0x08, 0 for an unappraised weapon, Inventory::GetUnappraisedItemId
        int mIndex;               // +0x0C, index of such a weapon, otherwise -1
        const db::Item* mItem;    // +0x10
        int mItemIndex;           // +0x14
    };

    static NewCampPartsItem* SetTask(NewCampTask* parent);  // 0x805169FC

    explicit NewCampPartsItem(NewCampTask* parent);
    virtual ~NewCampPartsItem();         // slot 0, 0x80516CA8
    virtual void Execute();              // slot 2, 0x80516DFC
    virtual void Draw();                 // slot 3, 0x80516E0C
    virtual void SetMap(MapTask* map);   // slot 5, 0x80516D38
    virtual void SetupLayouts();         // slot 6, 0x80517660
    virtual void Open();                 // slot 7, 0x805179A0
    virtual void Close();                // slot 8, 0x805179F4
    virtual void ExecutePage();          // slot 9, 0x80517AD4
    virtual void EnterPage();            // slot 10, 0x80517AF8
    virtual void SetLayoutVisible(int visible);  // slot 13, 0x80517A60
    virtual void ResetFrameOn();         // slot 16, 0x8051B7CC
    virtual int IsLoading();             // slot 17, 0x80516D30

    void MakeItemList();  // 0x80517B40, name descriptive: fills the list with the items of the category and sorts it
    void SetListTexts();  // 0x8051B168, name descriptive: shows the visible lines of the list
    // 0x8051B368, name descriptive: moves the cursor to an entry
    void MoveCursorToEntry(const Entry& entry, int* cursor, int* top);
    void UpdateCategory();  // 0x8051B440, name descriptive: selects the category
    void UpdateList();   // 0x8051B548, name descriptive: selects an item

    // Inlined in NewCampPartsItem::UpdateCategory and UpdateList; the name is descriptive.
    void SetState(int state) {
        mState = state;
        switch (mState) {
            case STATE_CATEGORY:
                SetListTexts();
                break;
            case STATE_LIST:
                break;
        }
    }

    // Values of mSortType. Names descriptive.
    enum { SORT_TYPE = 0, SORT_ORDER = 1 };

    std::vector<Entry> mItems;         // +0xD4, the list
    int mCategory;                     // +0xE0
    int mListCursor;                   // +0xE4
    int mListTop;                      // +0xE8, first visible line
    int mSortType;                     // +0xEC, SORT_: by type or by time
    atn::D2A_Task* mCampSort;          // +0xF0, /data/d2anime/camp_sort.d2a
    atn::D3AnimeInstance* mItemList[10];  // +0xF4, /data/d2anime/item_list.d2a
    atn::D3Anime* mItemListBase;       // +0x11C, /data/d2anime/item_list_base.d2a
    atn::D3Anime* mTextNoItem;         // +0x120, /data/d2anime/shop_text_noitem.d2a
    atn::D3AnimeInstance* mScrollBar;  // +0x124, scroll_bar.d2a
    atn::Vector3 mPartsOffset;         // +0x128, moves the board, smoothed
    unsigned char mUnk134[0x4];        // +0x134, never used
};

#endif  // NEWCAMPPARTSITEM_H
