#pragma once
#ifndef SHOPBUYSELL_H
#define SHOPBUYSELL_H

#include "ShopBase.h"

namespace atn {
class D2A_Task;
class D2A_TaskInstance;
}  // namespace atn

// sizeof 0x25C98. Creator 0x80584FE8, constructor 0x80585084, destructor 0x8058530C, vtable 0x80796864.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, except those with the word of a layout,
// csv file or debug label behind them.
class ShopBuySell : public ShopBase {
public:
    // More values of mState, names descriptive from UpdateBuyList and UpdateBuyCount.
    enum { STATE_BUY_LIST = 7, STATE_BUY_COUNT = 8 };

    typedef atn::D2A_TaskInstance Layout;

    enum { MEMBER_MAX = 7, PARAM_MAX = 3 };

    // 0x80584FE8, name descriptive, creates ShopBuySell::instance_
    static ShopBuySell* CreateInstance(atn::Task* parent, int shopType, int shopNo, int town);

    static ShopBuySell* instance_;  // 0x8087F9C8, name descriptive as in the sister classes

    ShopBuySell(atn::Task* parent, int shopType, int shopNo, int town);
    virtual ~ShopBuySell();           // slot 0, 0x8058530C
    virtual bool Query();             // slot 1, 0x8058537C
    virtual void Execute();           // slot 2, 0x805855CC
    virtual void Draw();              // slot 3, 0x80585694
    virtual void ChangeState(int state);  // slot 5, 0x80585994
    virtual void AcceptQuestion(int question);  // slot 6, 0x80585C70
    virtual int GetShopType();        // slot 13, 0x80586DAC

private:
    void UpdateTopMenu();              // 0x80585D0C, name descriptive: STATE_TOP_MENU
    void UpdateBuyList();              // 0x80585E84, name descriptive: STATE_BUY_LIST
    void UpdateBuyCount();             // 0x80585FD8, name descriptive: STATE_BUY_COUNT
    // 0x805860F4, name descriptive: STATE_MESSAGE and STATE_QUESTION, draws the page of mLastState
    void DrawLastState();
    void DrawBuyList();                // 0x80586220, name descriptive
    void DrawPartyStatus(int itemId);  // 0x80586624, name descriptive: draws party status comparison
    // 0x805866F8, name descriptive: draws one member's status comparison
    void DrawMemberStatus(int itemId, int playerType, int row);

    atn::D2A_Task* mTopBase;                       // +0x25B68, /data/d2anime/shop_sell_top_base.d2a,
                                                   // /data/d2anime/shop_material_top_base.d2a
    atn::D2A_Task* mStatusBase;                    // +0x25B6C, /data/d2anime/shop_material_status_base.d2a
    atn::D2A_Task* mStatusList[MEMBER_MAX];        // +0x25B70, /data/d2anime/shop_material_status_list.d2a
    Layout* mStatusUp[MEMBER_MAX][PARAM_MAX];      // +0x25B8C, data/d2anime/shop_status_up_loop.d2a
    Layout* mStatusDown[MEMBER_MAX][PARAM_MAX];    // +0x25BE0, data/d2anime/shop_status_down_loop.d2a
    Layout* mStatusEven[MEMBER_MAX][PARAM_MAX];    // +0x25C34, data/d2anime/shop_status_even_loop.d2a
    int mIsLoaded;                                 // +0x25C88, 0x805850BC: 1 when everything is loaded
    int mMenuCursor;                               // +0x25C8C, 0x805850C0, cursor in top menu
    int mListCursor;                               // +0x25C90, 0x805850C4, cursor in buy list
    int mListTop;                                  // +0x25C94, 0x805850C8, first visible line in buy list
};

#endif  // SHOPBUYSELL_H
