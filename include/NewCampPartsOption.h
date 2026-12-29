#pragma once
#ifndef NEWCAMPPARTSOPTION_H
#define NEWCAMPPARTSOPTION_H

#include "NewCampPartsBase.h"
#include "atn/LH_Binary.h"
#include "atn/static_string.h"
#include "atn/static_vector.h"

namespace atn {
class D2A_Task;
class D3Anime;
class D3AnimeInstance;
}  // namespace atn

// Reference to a menu text. The names are descriptive.
struct MenuTextId {
    int mList;   // +0x00, 0 or 1, see GetMenuText
    int mIndex;  // +0x04, -1 for none
};

struct ItemText;

// sizeof 0x14C0. Creator 0x80521E20, constructor 0x80521E84, destructor 0x805227D0, vtable 0x80793610.
// The settings page of the camp menu.
// The names of the members are descriptive, except those with the word of a layout,
// csv file or debug label behind them.
class NewCampPartsOption : public NewCampPartsBase {
public:
    // The enumerators are descriptive.
    enum State {
        STATE_PAGE,         // choose a page
        STATE_COMMAND,      // PAGE_COMMAND
        STATE_CONTROLLER,   // PAGE_CONTROLLER
        STATE_CONTROLLER2,  // PAGE_CONTROLLER2
        STATE_CAMERA,       // PAGE_CAMERA
        STATE_SCREEN,       // PAGE_SCREEN
        STATE_SOUND,        // PAGE_SOUND
        STATE_BRIGHTNESS,   // opened from the last line of PAGE_SOUND
        STATE_DEFAULT       // asks whether all settings are set back
    };

    // Pages +0xF0.
    enum { PAGE_COMMAND, PAGE_CONTROLLER, PAGE_CONTROLLER2, PAGE_CAMERA, PAGE_SCREEN, PAGE_SOUND, PAGE_NUM };

    // Layouts of an item (0x805266C0).
    enum ItemType {
        ITEM_NONE,
        ITEM_SELECT0,
        ITEM_SELECT1,
        ITEM_SELECT3,
        ITEM_SELECT4,
        ITEM_SELECT5,
        ITEM_SELECT6,
        ITEM_SELECT7,
        ITEM_SELECT8,
        ITEM_SELECT9,
        ITEM_BAR,
        ITEM_BAR2
    };

    enum { PART_NUM = 7, PART_BACK = 2, PART_PAGE = 3, COMMAND_NUM = 2, LAYOUT_NUM = 2, BRIGHTNESS_MAX = 5 };

    // One setting, sizeof 0x20, constructor 0x80526694.
    struct Item {
        Item();

        // Inlined everywhere; the names are descriptive.
        bool IsBar() const {
            switch (mType) {
                case ITEM_BAR:
                case ITEM_BAR2:
                    return true;
            }
            return false;
        }
        atn::D3AnimeInstance* GetAnime() const { return mAnime; }  // inlined in SetLayoutVisible, name descriptive
        // The registers of Draw (0x805243A0) show two getters; the names are descriptive.
        int IsEnabled() const { return mIsEnabled; }
        int IsShown() const { return mIsShown; }
        int IsMoving() const;
        void SetNames(int value);
        void SetBar(int value);
        void StartMove(int direction);

        void Update(int isSelected, atn::D3Anime* page);  // 0x8052635C

        int mType;                     // +0x00, ItemType
        int mIndex;                    // +0x04, place in the page
        int mValue;                    // +0x08
        int mNum;                      // +0x0C, number of values
        int mIsEnabled;                // +0x10
        int mIsShown;                  // +0x14
        atn::D3AnimeInstance* mAnime;  // +0x18
        const MenuTextId* mNames;      // +0x1C, names of the values, 0 for a bar
    };

    // sizeof 0xC, constructor 0x80526660, destructor 0x805226A8.
    struct Page {
        Page();

        // Inlined everywhere; the names are descriptive.
        int IsLoading() const;
        void StartLoad(int noWait);
        void Start(const ItemText* texts);
        void SetTaskPause(int pause);
        void SetVisible(int visible);

        void SetItem(int index, int type, atn::Task* parent);  // 0x805266C0

        atn::D3Anime* mAnime;     // +0x00
        int mNum;                 // +0x04, number of items
        boost::scoped_array<Item> mItems;  // +0x08
    };

    // Names of one command for the pictures of the controller, sizeof 0x110, constructor 0x80522714, destructor
    // 0x80522768.
    struct CommandName {
        atn::static_string<16, char> mName;                            // +0x00, variable of the layout
        atn::static_string<32, wchar_t> mTexts[LAYOUT_NUM][COMMAND_NUM];  // +0x10, by controller and setting
    };

    static NewCampPartsOption* SetTask(NewCampTask* parent);  // 0x80521E20

    explicit NewCampPartsOption(NewCampTask* parent);
    virtual ~NewCampPartsOption();                     // slot 0, 0x805227D0
    virtual void Execute();                            // slot 2, 0x805231F4
    virtual void Draw();                               // slot 3, 0x805233FC
    virtual void SetMap(MapTask* map);                 // slot 5, 0x80522880
    virtual void SetupLayouts();                       // slot 6, 0x80524824
    virtual void Open();                               // slot 7, 0x80524D54
    virtual void Close();                              // slot 8, 0x80524DA0
    virtual void ExecutePage();                        // slot 9, 0x80524E84
    virtual void EnterPage();                          // slot 10, 0x80524E5C
    virtual void SetLayoutVisible(int visible);        // slot 13, 0x80524C00
    virtual void SetMindows(atn::MindowsFolder* parent);  // slot 14, 0x80526138
    virtual void ResetFrameOn();                       // slot 16, 0x8052624C
    virtual int IsLoading();                           // slot 17, 0x80522878

    void ReadCommandNames();               // 0x8052293C, name descriptive
    void ExchangeCommandNames();           // 0x80522DDC, name descriptive: exchanges the names of exchanged commands
    void SetCommandNames(int setting);     // inlined in NewCampPartsOption::Draw, the name is descriptive
    void SaveSettings();                   // 0x805251D0, name descriptive: stores the settings in the SetConfig
    void LoadSettings();                   // 0x8052549C, name descriptive: reads the settings from the SetConfig
    void SetState(int state, int isLast);  // 0x805256C8, isLast puts the cursor on the last item
    void UpdatePage();                     // 0x80525804, name descriptive: STATE_PAGE
    // 0x80525A0C, name descriptive: moves through the items of a page and changes them
    void UpdateItems(int num, int first);
    void UpdateCommand();                  // 0x80525F0C, name descriptive: STATE_COMMAND
    void UpdateDefault();                  // STATE_DEFAULT; inlined in ExecutePage, the name is descriptive
    void CheckDefault();                   // asks for the defaults; inlined in ExecutePage, the name is descriptive

private:
    // Inlined; the names are descriptive.
    void ResetCommands() {
        for (int i = 0; i < COMMAND_NUM; i++) {
            mCommands[i] = 0;
            mCommandAlpha[i] = 1.0f;
            mCommandAlphaStep[i] = 0.0f;
        }
    }
    // Is the cursor on the items of a page.
    int IsItemState() const {
        return mOptionState != STATE_PAGE && mOptionState != STATE_COMMAND && mOptionState != STATE_DEFAULT;
    }
    int IsCurrentPage(int page) const { return IsItemState() && page == mPage; }
    int IsCurrentItem(int page, int item) const { return IsCurrentPage(page) && item == mItemIndex; }

    float mMoveRate;                              // +0xD4, moves the pages after a change, 0 at the end
    int mOptionState;                             // +0xD8, State
    int mLastOptionState;                         // +0xDC, the state before
    int mPageCursor;                              // +0xE0, cursor of STATE_PAGE (0x80525718)
    int mItemIndex;                               // +0xE4, current item
    int mPage;                                    // +0xE8, current page
    unsigned char mUnkEC[0x4];                    // +0xEC, never used
    Page mPages[PAGE_NUM];                        // +0xF0
    atn::D3Anime* mControllerCursor;              // +0x138, /data/d2anime/option_controller_cursor.d2a
    atn::D3Anime* mControllers[LAYOUT_NUM];       // +0x13C, /data/d2anime/option_controller0.d2a
    atn::D3Anime* mControllerDives[LAYOUT_NUM];   // +0x144, /data/d2anime/option_controller0_dive.d2a
    float mDiveAlpha[LAYOUT_NUM];                 // +0x14C, how visible +0x144 is
    int mIsCommandChange;                         // +0x154, 1 while the names of two commands are exchanged
    int mCommands[COMMAND_NUM];                   // +0x158, settings of the command page
    float mCommandAlpha[COMMAND_NUM];             // +0x160, how visible the names of the commands are
    float mCommandAlphaStep[COMMAND_NUM];         // +0x168, change of +0x160 per frame
    int mBrightness;                              // +0x170, brightness, -5 to 5
    atn::D2A_Task* mBrightnessBase;               // +0x174, /data/d2anime/brightness_base.d2a
    atn::D2A_Task* mBrightnessBar;                // +0x178, /data/d2anime/brightness_bar.d2a
    atn::D2A_Task* mStatusSelect;                 // +0x17C, /data/d2anime/status_select.d2a
    float mArrow;                                 // +0x180, lights an arrow of +0x17C, 0 at the end
    atn::LH_Binary mControllerInfoFile;           // +0x184, names of the commands
    atn::static_vector<CommandName, 18> mCommandNames;                // +0x18C
    atn::Vector3 mMoveOffset;                     // +0x14B0, debug label "MoveOffset"
    unsigned char mUnk14BC[0x4];                  // +0x14BC, never used
};

#endif  // NEWCAMPPARTSOPTION_H
