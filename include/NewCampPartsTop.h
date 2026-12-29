#pragma once
#ifndef NEWCAMPPARTSTOP_H
#define NEWCAMPPARTSTOP_H

#include "NewCampPartsBase.h"
#include "atn/static_vector.h"

class GameLoadTask;

namespace atn {
class D2A_Task;
class D3AnimeInstance;
}  // namespace atn

// sizeof 0x1D8. Creator 0x8052911C, constructor 0x80529180, destructor 0x80529374, vtable 0x80793740.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, except those with the word of a layout,
// csv file or debug label behind them.
class NewCampPartsTop : public NewCampPartsBase {
public:
    // Values of MenuItem::mNo. Names descriptive, after the page that the entry opens.
    enum {
        ITEM_EQUIP = 0, ITEM_COLOR = 1, ITEM_MAP_SELECT = 2, ITEM_STATUS = 3, ITEM_ITEM = 4, ITEM_HINT = 5,
        ITEM_OPTION = 6, ITEM_INFO = 7
    };
    // Values of mState. Names descriptive.
    enum {
        STATE_MENU = 0,
        STATE_INFO = 1,      // the list of ITEM_INFO is open
        STATE_QUESTION = 2,
        STATE_LEAVE = 4,     // waits for the fade
        STATE_LOAD = 5,      // MenuLoadTask is open
        STATE_WARNING = 6
    };
    // sizeof 0x18. The type name is descriptive.
    struct MenuItem {
        int mNo;                       // +0x00, 0x80529308: ITEM_EQUIP to ITEM_INFO
        int mIndex;                    // +0x04, 0x80529318: variable "index"
        int mTitle;                    // +0x08, 0x80529324: variable "title"
        int mTitleLang;                // +0x0C, 0x80529330: variable "titleLang"
        atn::D3AnimeInstance* mList;   // +0x10, 0x805292E0: file main_menu_list.d2b
        atn::D3AnimeInstance* mListShine;  // +0x14, 0x805292FC: file main_menu_list_shine.d2b
    };

    static NewCampPartsTop* SetTask(NewCampTask* parent);  // 0x8052911C

    explicit NewCampPartsTop(NewCampTask* parent);
    virtual ~NewCampPartsTop();          // slot 0, 0x80529374
    virtual void Execute();              // slot 2, 0x805294FC
    virtual void Draw();                 // slot 3, 0x80529528
    virtual void SetMap(MapTask* map);   // slot 5, 0x805293CC
    virtual void SetupLayouts();         // slot 6, 0x80529B48
    virtual void Open();                 // slot 7, 0x80529B4C
    virtual void Close();                // slot 8, 0x80529C14
    virtual void ExecutePage();          // slot 9, 0x80529C74
    virtual void EnterPage();            // slot 10, 0x8052A66C

    bool IsDialogOpen();  // 0x805294E8, name descriptive

    MenuItem mMenuItems[8];                 // +0xD4, elements of 0x18 bytes: the lines of the menu
    // +0x194, count and items, 0x805291AC; capacity up to the next known member
    atn::static_vector<MenuItem*, 8> mShownItems;
    atn::D2A_Task* mCampInfo3;               // +0x1B8, /data/d2anime/camp_info3.d2b
    int mInfoCursor;                         // +0x1BC, 0x8052922C: cursor of mCampInfo3
    int mWaitFrame;                          // +0x1C0, 0x805291C4: frames in STATE_LEAVE, the choice follows after 60
    unsigned char mUnk1C4[0x4];              // +0x1C4, never used
    GameLoadTask* mLoadTask;                 // +0x1C8, 0x805291C8: GameLoadTask of the page
    int mEnableLoad;                         // +0x1CC, 0x805291CC: variable "enableLoad"
    int mIsReadingHeaders;                   // +0x1D0, 0x805291D0
    unsigned char mUnk1D4[0x4];              // +0x1D4, never used
};

#endif  // NEWCAMPPARTSTOP_H
