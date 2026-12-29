#pragma once
#ifndef SHOPIDENTIFY_H
#define SHOPIDENTIFY_H

#include "ShopBase.h"
#include "std/vector.h"

namespace atn {
class D2A_Task;
class D2A_TaskInstance;
}  // namespace atn

// Identifies items for money, sizeof 0x25C38. Vtable 0x80796994. The method names are descriptive; the names of the
// members and helpers are descriptive.
class ShopIdentify : public ShopBase {
public:
    // More values of mState, names descriptive from UpdateItemList and UpdateResult.
    enum { STATE_ITEM_LIST = 7, STATE_RESULT = 8 };

    typedef atn::D2A_TaskInstance Layout;

    enum { ROW_MAX = 10 };

    // Item that is not identified yet, one line of the list. sizeof 0x10.
    struct Entry {
        int mIndex;         // +0x00, for Inventory::GetUnappraisedItemId
        int mItemId;        // +0x04
        int mPrice;         // +0x08
        int mIsIdentified;  // +0x0C, 1 after the player has paid
    };

    // 0x80588688, name descriptive, creates ShopIdentify::instance_
    static ShopIdentify* CreateInstance(atn::Task* parent, int shopNo, int town);

    static ShopIdentify* instance_;  // 0x8087F9D8, name descriptive as in the sister classes

    ShopIdentify(atn::Task* parent, int shopNo, int town);
    virtual ~ShopIdentify();          // slot 0, 0x80588868
    virtual bool Query();             // slot 1, 0x80588908
    virtual void Execute();           // slot 2, 0x80588B1C
    virtual void Draw();              // slot 3, 0x80588BE4
    virtual void ChangeState(int state);  // slot 5, 0x80588E28: changes the state
    virtual void AcceptQuestion(int question);  // slot 6, 0x8058910C: the player answered yes
    virtual void CloseMessage(int no);  // slot 7, 0x80589274: the message was closed
    virtual int GetShopType();        // slot 13, 0x8058A3A8
    virtual void RefreshList();       // slot 14, 0x8058A394: makes the list again

private:
    void MakeList();        // inlined in ShopIdentify::Query and ChangeState
    int GetMessage(Entry* entry);              // inlined in UpdateItemList: message why it is not possible, or 0
    // 0x805892D0, name descriptive: sells an identified item, returns the next state
    int SellIdentifiedItem(int& index, int takeItem);
    void UpdateTopMenu();   // 0x80589450, name descriptive: STATE_TOP_MENU: identify, sell or leave
    void UpdateItemList();  // 0x805895B8, name descriptive: STATE_ITEM_LIST, choice of the item
    // Removes the item from the inventory and closes the gap in the indices of the list; inlined in 0x805897D8, the
    // name is descriptive.
    void RemoveUnidentified(const Entry& entry);
    void UpdateResult();    // 0x805897D8, name descriptive: STATE_RESULT, shows the identified item
    // 0x8058995C, name descriptive: STATE_MESSAGE and STATE_QUESTION, draws the page of mLastState
    void DrawLastState();
    void DrawItemList();    // 0x80589AF8, name descriptive
    void DrawDetails(Entry* entry, int showHelp);  // 0x80589DE4, name descriptive
    void DrawResult(Entry* entry);  // 0x8058A0F4, name descriptive: draws the names before and after

    atn::D2A_Task* mTopBase;        // +0x25B68, /data/d2anime/shop_identify_top_base.d2a
    atn::D2A_Task* mIdentifyContent;  // +0x25B6C, /data/d2anime/shop_identify_content.d2a
    atn::D2A_Task* mIdentifyListBase;  // +0x25B70, /data/d2anime/shop_material_list_base.d2a
    Layout* mIdentifyList[ROW_MAX];  // +0x25B74, /data/d2anime/shop_material_list.d2a
    atn::D2A_Task* mIdentify;       // +0x25B9C, /data/d2anime/shop_identify.d2a
    unsigned char mUnk25BA0[0x78];  // +0x25BA0, never used
    int mIsLoaded;                  // +0x25C18, 1 when everything is loaded
    int mMenuCursor;                // +0x25C1C
    int mListCursor;                // +0x25C20
    int mListTop;                   // +0x25C24, first visible line
    std::vector<Entry> mEntries;    // +0x25C28, the list
    unsigned char mUnk25C34[0x4];   // +0x25C34, never used
};

#endif  // SHOPIDENTIFY_H
