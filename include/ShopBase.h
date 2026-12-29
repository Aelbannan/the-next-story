#pragma once
#ifndef SHOPBASE_H
#define SHOPBASE_H

#include <string.h>

#include "atn/Task.h"  // before Csv.h (from LoadMotionSet.h): order of the type names at 0x80761290
#include "atn/LH_Binary.h"
#include "atn/LoadMotionSet.h"
#include "atn/MindowsScopePtr.h"
#include "atn/static_vector.h"
#include "std/vector.h"

namespace atn {
class D2A_Task;
template <int VAR_MAX, int TEXT_MAX>
class D2A_TaskInstanceBase;
}  // namespace atn

namespace db {
struct Item;
}  // namespace db

// Own members end at 0x25B68. Constructor 0x8057F284, destructor 0x8057F7AC, vtable 0x807967A8.
// Shared part of the four shop menus. The method names are descriptive or numbered by slot.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, except those with the word of a layout,
// csv file or debug label behind them.
class ShopBase : public atn::Task {
public:
    // Values of GetShopType, the picture beside the name. Names descriptive, from the shops.
    enum { SHOP_ICON_BUY_SELL = 0, SHOP_ICON_COLOR = 1, SHOP_ICON_UPGRADE = 2, SHOP_ICON_IDENTIFY = 3 };
    // Values of mShopNo with SHOP_TYPE_SERVICE. Names descriptive, from the classes that OpenShop creates.
    enum {
        SERVICE_IDENTIFY = 0, SERVICE_UPGRADE = 1, SERVICE_COLOR = 2, SERVICE_UPGRADE_ROTTA = 3,
        SERVICE_UPGRADE_WOMEN_DRESS = 4, SERVICE_UPGRADE_MEN_DRESS = 5
    };
    // Values of mShopType, names descriptive from GameTask::OpenShop and GameEventScript::ExecComShop. 0 and 1
    // buy and sell and only differ in the csv file; the script does nothing for 5.
    enum {
        SHOP_TYPE_SERVICE = 2,   // the number selects ShopIdentify, ShopUpGrade or ShopColor
        SHOP_TYPE_LIBRARY = 3,   // OpenLibrary, only in the script
        SHOP_TYPE_ONLY_SELL = 4  // ShopBuySell without the line to buy, with better prices
    };

    // Values of mState that all shops share, names descriptive from UpdateOpen to UpdateSellCount.
    // 7 and 8 belong to the single shops.
    enum {
        STATE_OPEN = 0,
        STATE_CLOSE = 1,
        STATE_MESSAGE = 2,
        STATE_QUESTION = 3,
        STATE_TOP_MENU = 4,
        STATE_SELL_LIST = 5,
        STATE_SELL_COUNT = 6
    };

    // Values of mQuestion, the texts of sQuestions (ShopBase.cpp). The names are from the ids of the texts.
    enum {
        QUESTION_UPGRADE = 0,
        QUESTION_UPGRADE_CURSE = 1,
        QUESTION_FREE_UPGRADE = 2,
        QUESTION_IDENTIFY = 3,
        QUESTION_SELL = 4,
        QUESTION_TOO_MUCH_MONEY = 5
    };

    // Bought item with a mNewMarkNo, sizeof 0x8. Added by ShopBase::BuyItem, no reader is known. The
    // type name is descriptive.
    struct BoughtItem {
        int mItemId;  // +0x00, id of the item that was bought
        int mNewMarkNo;  // +0x04, ShopItem::mNewMarkNo, never read
    };

    // What the lines of the lists begin with, sizeof 0x48. A type of its own is inferred from the copies in the sort of
    // ShopUpGrade::Entry (0x8058FAD4, 0x80591508, 0x80593030); the names are descriptive.
    struct ListItem {
        ListItem() : mItemId(0), mPrice(0) { memset(mName, 0, sizeof(mName)); }

        int mItemId;        // +0x00
        int mPrice;         // +0x04
        wchar_t mName[32];  // +0x08, only filled from the .csv (ShopItem)
    };

    // Item that the shop sells, one line of its .csv. sizeof 0x64. The type name is descriptive.
    struct ShopItem : public ListItem {
        ShopItem() {
            mPriceRate = 1.0f;
            mUnk4C = 0;
            mUnk50 = 100;
            mIsKnown = 1;
            mNewMarkNo = 0;
            mCanBuy = 1;
        }

        float mPriceRate;  // +0x48, factor of the price
        int mUnk4C;      // +0x4C, only cleared
        int mUnk50;      // +0x50, 100, never read
        int mIsKnown;    // +0x54, 0: a weapon is sold unappraised (Inventory::AddItem)
        int mNum;        // +0x58, how many are sold together
        int mNewMarkNo;  // +0x5C, copied to the list of the bought items
        int mCanBuy;     // +0x60, 0: message 5 instead of the sale
    };

    // Item of the player that can be sold. sizeof 0x5C. The type name is descriptive.
    struct OwnedItem : public ListItem {
        int mIsKnown;            // +0x48, 0: an unappraised weapon (Inventory::GetUnappraisedItemId)
        int mUnappraisedIndex;   // +0x4C, index of the unappraised weapon, else -1
        int mCanSell;            // +0x50, 0: it cannot be sold (CanSell)
        const db::Item* mItem;   // +0x54
        int mItemIndex;          // +0x58, index of the item (GetItemIndex)
    };

    ShopBase(atn::Task* parent, int shopType, int shopNo, int town);
    virtual ~ShopBase();                       // slot 0, 0x8057F7AC
    // The names of the slots without a comment on them are descriptive.
    virtual void ChangeState(int state) = 0;   // slot 5
    virtual void AcceptQuestion(int question) = 0;  // slot 6: the player answered yes
    virtual void CloseMessage(int no);         // slot 7, 0x8057FDE4
    virtual void UpdateOpen();                 // slot 8, 0x8057FB6C
    virtual void UpdateClose();                // slot 9, 0x8057FC28
    virtual void UpdateMessage();              // slot 10, 0x8057FD00
    virtual void UpdateQuestion();             // slot 11, 0x8057FDE8
    virtual void ParseFile(const char* text, unsigned int size);  // slot 12, 0x80581A58, reads the .csv of the shop
    virtual int GetShopType();                 // slot 13, 0x8058057C
    virtual void RefreshList();                // slot 14, 0x80584FD4

    int IsLoadingLayouts();                          // 0x8057F884, name descriptive: 1 while something loads
    void InitShop();                                 // 0x8057F8FC, name descriptive
    void StartClose();                               // 0x8057FB24, name descriptive
    void UpdateSellList();                           // 0x8057FF3C, name descriptive: STATE_SELL_LIST
    void UpdateSellCount();                          // 0x80580100, name descriptive: STATE_SELL_COUNT
    void UpdateLayouts();                            // 0x80580268, name descriptive
    void DrawTitle();                                // 0x80580370, name descriptive: title of the shop
    void DrawSellSelect();                           // 0x80580584, name descriptive
    void DrawSellCount();                            // 0x80580694, name descriptive
    void DrawSellItems();                            // 0x805807A8, name descriptive
    // 0x80580B54, name descriptive: changes the number with the cross and the stick
    void ChangeCount();
    void HideLayouts();                              // 0x80580DE4, name descriptive
    void DrawMarketPrice(int id);                    // 0x8058100C, name descriptive
    void DrawEquipDetails(int id);                   // 0x805811E0, name descriptive
    void SetHelpText(int id, int isKnown);           // 0x80581574, name descriptive
    void SetCountRow(int row);                       // 0x80581664, name descriptive: shows the number in this line
    void DrawCount();                                // 0x80581678, name descriptive
    // 0x80581820 and 0x80581968: show or hide a message and a question; no: number of the text
    void ShowMessage(int show, int no, const wchar_t* name);  // 0x80581820, name descriptive
    void ShowQuestion(int show, int no, int cancel);  // 0x80581968, name descriptive
    void MakeSellList();  // 0x80581FDC, name descriptive
    // 0x805846C4, name descriptive
    void SetListCursor(atn::D2A_Task* base, atn::D2A_TaskInstanceBase<32, 8>* list, int cursor, int scroll,
                       int isDecided);
    // 0x80584754, name descriptive: scroll bar
    void MoveScrollBar(atn::D2A_Task* base, int scroll, int num, int rowNum);
    void MoveCursor(int loop);                       // 0x805847F0, name descriptive: moves mCursor
    void MoveListCursorScroll(int loop);             // 0x8058480C, name descriptive: the same with scrolling
    int CheckBuy(ShopItem* item);              // 0x80584830, name descriptive: message why it cannot be bought, or 0
    int GetBuyNumMax(ShopItem* item);          // 0x805848E4, name descriptive: how many can be bought, at least 1
    void BuyItem(ShopItem* item, int num);     // 0x805849EC, name descriptive
    void SellItem(OwnedItem* item, int num);   // 0x80584D7C, name descriptive
    // 0x80584DDC, name descriptive: price at which the shop buys an item. The factors are for all, for normal items and
    // for items of the market; isKnown: 0 for an unappraised weapon.
    int GetSellPrice(const db::Item* item, int isKnown, float rate, float itemRate, float marketRate);
    // 0x80584F48, name descriptive: price of appraising a weapon, which is also its price unappraised
    int GetUnappraisedWeaponPrice(const db::Item* item, float rate);

    atn::Task* mParentTask;                        // +0x48
    int mShopType;                                 // +0x4C, shop type, the second constructor argument
    int mShopNo;                                   // +0x50, 0x8057F2D4: print format "shop_%02d_%02d.csv"
    int mTown;                                     // +0x54, 0x8057F2D8: print format "ui_shop_town%02d_op"
    atn::LH_Binary mShopFile;                      // +0x58, constructed at 0x8057F2DC: file shop_%02d_%02d.csv
    int mShopTitle;                                // +0x60, 0x8057F300
    int mShopName;                                 // +0x64, 0x8057F30C
    atn::D2A_TaskInstanceBase<32, 8>* mScrollBar;  // +0x68, scroll_bar.d2a
    int mIsScrollBarShown;                         // +0x6C, 0x8057F310: mScrollBar is shown
    atn::D2A_Task* mShopLogo;                      // +0x70, /data/d2anime/shop_logo.d2a
    atn::D2A_Task* mCampInfo;                      // +0x74, /data/d2anime/camp_info.d2a
    int mIsMessageOpen;                            // +0x78, 0x8057F314: mCampInfo is open
    int mMessage;                                  // +0x7C, 0x8057F318: number of the message, -1 for none
    atn::D2A_Task* mCampInfo2;                     // +0x80, /data/d2anime/camp_info2.d2a
    int mIsQuestionOpen;                           // +0x84, 0x8057F31C: mCampInfo2 is open
    int mQuestion;                                 // +0x88, number of the question, -1 for none
    int mQuestionCursor;                           // +0x8C, 0x8057F320
    atn::D2A_Task* mMaterialContent2;              // +0x90, /data/d2anime/shop_material_content2.d2a
    atn::D2A_Task* mMaterialContent3;              // +0x94, /data/d2anime/shop_material_content3.d2a
    // +0x98, loop to 2 at 0x8057F558: file shop_upgrade_skill_list.d2a
    atn::D2A_TaskInstanceBase<32, 8>* mSkillList[2];
    unsigned char mUnkA0[0x8];                     // +0xA0, never used
    atn::D2A_Task* mMaterialListBase;              // +0xA8, /data/d2anime/shop_material_list_base.d2a
    // +0xAC, loop to 10 at 0x8057F5B4: file shop_material_list.d2a
    atn::D2A_TaskInstanceBase<32, 8>* mMaterialList[10];
    atn::D2A_Task* mMaterialContent;                 // +0xD4, /data/d2anime/shop_material_content.d2a
    atn::D2A_Task* mMaterialNoitem;                  // +0xD8, /data/d2anime/shop_material_noitem.d2a
    int mSellCursor;                                 // +0xDC, 0x8057F324: cursor in mSellItems
    int mSellTop;                                    // +0xE0, 0x8057F328: first visible line of mSellItems
    int mState;                                      // +0xE4, 0x8057F32C
    int mLastState;                                  // +0xE8, 0x8058BBD0, the state before
    int mOpenStep;                                   // +0xEC, 0x8057F330: step of UpdateOpen
    int mUnkF0;                                      // +0xF0, 0x8057F334, only cleared
    int mCloseStep;                                  // +0xF4, step of UpdateClose
    atn::static_vector<ShopItem, 128> mShopItems;    // +0xF8, count and elements of 0x64 bytes:
                                                     // the items that the shop sells
    atn::static_vector<OwnedItem, 1536> mSellItems;  // +0x32FC, count and elements of 0x5C bytes: the items that the
                                                     // player can sell
    int mCategory;                                   // +0x25B00, 0x8057F44C: category of the list
    int mCursor;                                     // +0x25B04, 0x8057F3C0: cursor of the list
    int mItemNum;                                    // +0x25B08, 0x8057F3D0: number of lines of the list
    int mTop;                                        // +0x25B0C, 0x8057F3D8: first visible line
    int mRowNum;                                     // +0x25B10, 0x8057F3DC: number of visible lines
    int mIsCountShown;                               // +0x25B14, 0x8057F3E0: mMaterialCount is shown
    int mCountRow;                                   // +0x25B18, 0x8057F3E4: line of mMaterialCount
    int mCountFrame;                                 // +0x25B1C, 0x8057F3E8: frames of mMaterialCount
    int mCountDirection;                             // +0x25B20, 0x8057F3EC: direction of the last change of mCount
    int mCount;                                      // +0x25B24, 0x8057F3F0: chosen number
    int mCountMax;                                   // +0x25B28, 0x8057F3F4: largest number
    atn::D2A_Task* mMaterialCount;                   // +0x25B2C, /data/d2anime/shop_material_count.d2a
    std::vector<BoughtItem> mBoughtItems;            // +0x25B30, destroyed at 0x8057F838: what the player has bought
    int mIsTownOpened;                               // +0x25B3C, 0x8057F404: the shop
                                                     // has opened the pictures of the town
    int mIsActive;                                   // +0x25B40, 0x8057F408: 0 once the player leaves the shop
    atn::MotionSetRefHolder mPreload;                // +0x25B44, set by 0x80470364, released by 0x80470528
    atn::MindowsScopePtr mMindowsFolder;             // +0x25B48, destroyed at 0x8057F7F4: folder of the debug menu
    int mGameChapter;                                // +0x25B4C, debug label "gameChapter"
    int mDisableAppraise;                            // +0x25B50, debug label "disableAppraise"
    int mDisableChapter;                             // +0x25B54, debug label "disableChapter"
    int mDisableGlobalFlag;                          // +0x25B58, debug label "disableGlobalFlag"
    int mUnk25B5C;                                   // +0x25B5C, 0x8057F424, only set by the constructor
    int mUnk25B60;                                   // +0x25B60, 0x8057F428, only set by the constructor
    int mUnk25B64;                                   // +0x25B64, 0x8057F42C, only set by the constructor
};

// Hide a layout and set it back to the first frame. Whether they are static members is unknown.
void HideLayout(atn::D2A_Task* task);  // 0x80580D84, name descriptive
void HideLayout(atn::D2A_TaskInstanceBase<32, 8>* layout);  // 0x80580DB4, name descriptive

#endif  // SHOPBASE_H
