#pragma once
#ifndef SHOPUPGRADE_H
#define SHOPUPGRADE_H

#include "CharaTask.h"
#include "Inventory.h"
#include "ShopBase.h"
#include "atn/static_vector.h"
#include "db/EquipParam.h"
#include "db/Item.h"
#include "std/vector.h"
#include <string.h>

namespace atn {
class D2A_Task;
class D2A_TaskInstance;
}  // namespace atn

// Upgrades weapons and armor, sizeof 0x26118. Vtable 0x80796A44. The method names are descriptive; the names of the
// members and helpers are descriptive.
class ShopUpGrade : public ShopBase {
public:
    // Values of mSortType. Names descriptive.
    enum { SORT_VALUE = 0, SORT_NAME = 1 };
    // Values of mKind. Names descriptive, from the armor that each shop takes.
    enum {
        KIND_NORMAL = 0,
        KIND_ROTTA = 1,        // shop_rotta_top_base.d2a
        KIND_WOMEN_DRESS = 2,
        KIND_MEN_DRESS = 3
    };
    // More values of mState, names descriptive from UpdateItemList and UpdateLoading.
    enum { STATE_ITEM_LIST = 7, STATE_LOADING = 8 };

    typedef atn::D2A_TaskInstance Layout;

    // Tabs of the list.
    enum Category { CATEGORY_WEAPON = 0, CATEGORY_ARMOR = 1, CATEGORY_CURSED_WEAPON = 2, CATEGORY_MAX = 3 };
    enum { ROW_MAX = 10, SKILL_MAX = 2, MATERIAL_MAX = 3, PARAM_MAX = 3 };

    // One line of the list, sizeof 0x58.
    struct Entry : public ListItem {
        int mCanUpgrade;  // +0x48, 0: there is no next level
        int mIsKnown;     // +0x4C, 0: the values are shown as question marks
        int mPlayerType;  // +0x50, member that wears it, -1 for the bag
        int mSlot;        // +0x54, weapon or armor slot of the member, -1 for the bag
    };

    // Equipment that loads after an upgrade, sizeof 0xC.
    struct Loading {
        enum { TYPE_ARMOR = 0, TYPE_WEAPON = 1 };  // values of mType, names descriptive
        int mType;                      // +0x00, 0: mProtector, 1: the weapons of mChara
        Protector* mProtector;          // +0x04
        CharaTask* mChara;              // +0x08
    };

    // 0x8058ABF8, name descriptive, creates ShopUpGrade::instance_
    static ShopUpGrade* CreateInstance(atn::Task* parent, int shopNo, int town, int kind);

    static ShopUpGrade* instance_;  // 0x8087F9E0, name descriptive as in the sister classes

    ShopUpGrade(atn::Task* parent, int shopNo, int town, int kind);
    virtual ~ShopUpGrade();           // slot 0, 0x8058B408
    virtual bool Query();             // slot 1, 0x8058B4A8
    virtual void Execute();           // slot 2, 0x8058B868
    virtual void Draw();              // slot 3, 0x8058B930
    virtual void ChangeState(int state);  // slot 5, 0x8058BBB4: changes the state
    virtual void AcceptQuestion(int question);  // slot 6, 0x8058BE7C: the player answered yes
    virtual int GetShopType();        // slot 13, 0x80598870
    virtual void RefreshList();       // slot 14, 0x805987C8: makes the list again

private:
    void UpdateTopMenu();    // 0x8058C750, name descriptive: STATE_TOP_MENU, choice of the category
    void UpdateItemList();   // 0x8058CA48, name descriptive: STATE_ITEM_LIST, choice of the item
    void UpdateLoading();    // 0x8058CF64, name descriptive: STATE_LOADING, loads the new equipment
    void DrawItemPage();     // 0x8058D170, name descriptive: draws STATE_ITEM_LIST
    void DrawUpgradePage();  // 0x8058D45C, name descriptive: draws STATE_LOADING, the effect of the upgrade
    // 0x8058D6DC, name descriptive: STATE_MESSAGE and STATE_QUESTION, draws the page of mLastState
    void DrawLastState();
    int CheckUpGrade(Entry* entry);  // 0x8058D7FC, name descriptive: message why it is not possible, or 0
    // Makes an extra item of the item and adds it; inlined in 0x8058D998, the name is descriptive.
    void AddExtraItem(const db::Item* item, int& newId);
    int UpGradeItem(Entry* entry, int addItem);  // 0x8058D998, name descriptive: pays, returns the id of the new item
    void MakeList();  // 0x8058DB14, name descriptive: makes the list
    void AddArmor(const int& playerType, const PlayerEquipInfo* equipment, unsigned int slot);  // inlined
    void AddEntry(int id, int playerType, int slot, int isKnown);  // 0x805969D8, name descriptive
    // 0x8059709C, name descriptive: moves the cursor to an entry
    void SetCursorToItem(int id, int playerType, int category);
    // 0x80597168, name descriptive: finds it after sorting
    void SetCursorToEntry(const Entry& entry, int& cursor, int& scroll);
    void DrawItemList(int showItems);  // 0x8059726C, name descriptive
    void DrawDetails(Entry* entry);  // 0x80597558, name descriptive
    // 0x80598534, name descriptive
    void SetItemTexts(Layout* layout, const db::Item* item, int price, int needNum, int num, int isKnown);

    // Inlined in ShopUpGrade::AcceptQuestion.
    void ChangeProtector(int playerType, const EquipParam* armor, int number);
    void ChangeWeapon(int playerType, int slot, const ArmsParam* weapon);

    int mKind;                          // +0x25B68, kind of shop, 0 to 3
    atn::D2A_Task* mTopBase;            // +0x25B6C, shop_upgrade_top_base.d2a or one of two others
    atn::D2A_Task* mUpgradeContent;     // +0x25B70, shop_upgrade_content.d2a
    atn::D2A_Task* mUpgradeNoitem;      // +0x25B74, shop_material_noitem.d2a
    atn::D2A_Task* mUpgradeListBase;    // +0x25B78, shop_material_list_base.d2a
    Layout* mUpgradeList[ROW_MAX];      // +0x25B7C, shop_color_list.d2a
    Layout* mUpgradedItem;              // +0x25BA4, shop_color_list.d2a, the item after the upgrade
    Layout* mUpgradeSkillList[SKILL_MAX];  // +0x25BA8, shop_upgrade_skill_list.d2a
    Layout* mSkillBlue[SKILL_MAX];      // +0x25BB0, shop_upgrade_skill_blue.d2a
    Layout* mColorListNoitem;           // +0x25BB8, shop_color_list_noitem.d2a
    Layout* mMaterials[MATERIAL_MAX];   // +0x25BBC, shop_color_list.d2a
    Layout* mWeaponStatusUp[PARAM_MAX];  // +0x25BC8, weapon_status_up_loop.d2a
    Layout* mWeaponStatusDown[PARAM_MAX];  // +0x25BD4, weapon_status_down_loop.d2a
    atn::D2A_Task* mUpgradeEffects[2];  // +0x25BE0, shown after an upgrade: none and ui_upgrade00.d2a
    atn::D2A_Task* mCursorUpgrade;      // +0x25BE8, camp_cursor_upgrade.d2a
    atn::D2A_Task* mCampSort;           // +0x25BEC, camp_sort.d2a
    db::Item mNewItem;                  // +0x25BF0, item made by an upgrade that has no record
    ArmsParam mNewWeapon;               // +0x25D28, values of the weapon after the upgrade
    EquipParam mNewArmor;               // +0x25E58, values of the armor after the upgrade
    EquipParam mUnk25F64;               // +0x25F64, never used
    int mIsLoaded;                      // +0x26070, 1 when everything is loaded
    int mMenuCursor;                    // +0x26074
    int mMenuLine;                      // +0x26078, chosen line of the menu
    int mUnk2607C;                      // +0x2607C, only set by the constructor
    int mUpgradeEffectIndex;            // +0x26080, index in mUpgradeEffects, -1 if there is none
    int mSortType;                      // +0x26084, SORT_
    int mTab;                           // +0x26088, Category
    int mListCursors[CATEGORY_MAX];     // +0x2608C
    int mListTops[CATEGORY_MAX];        // +0x26098, first visible line
    std::vector<Entry> mEntries;        // +0x260A4, the list
    atn::static_vector<Loading, 7> mLoadings;  // +0x260B0, equipment that is loading
    int mNewItemId;                     // +0x26108, id of the new item, -1 if there is none
    int mNewPlayerType;                 // +0x2610C, its Entry::mPlayerType
    int mOldItemId;                     // +0x26110, id of the item before
    unsigned char mUnk26114[0x4];       // +0x26114, never used
};

#endif  // SHOPUPGRADE_H
