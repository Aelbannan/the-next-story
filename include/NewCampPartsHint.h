#pragma once
#ifndef NEWCAMPPARTSHINT_H
#define NEWCAMPPARTSHINT_H

#include "NewCampPartsBase.h"
#include "atn/Color.h"
#include "std/vector.h"

class TutorialTask;

namespace atn {
class D3Anime;
class D3AnimeInstance;
}  // namespace atn

namespace db {
struct TutorialInfo;
}  // namespace db

// sizeof 0x1A0. Creator 0x80514724, constructor 0x80514788, destructor 0x80514AB0, vtable 0x807933C8.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, except those with the word of a layout,
// csv file or debug label behind them.
class NewCampPartsHint : public NewCampPartsBase {
public:
    enum { PART_NUM = 12, CATEGORY_NUM = 7, ROW_NUM = 10 };

    // Indices of mParts that are used by number.
    enum { PART_LIST = 1, PART_CATEGORY = 5 };

    // Values of mHintState.
    enum State {
        STATE_CATEGORY = 0,  // a category is chosen
        STATE_LIST = 1,      // a tutorial is chosen
        STATE_TUTORIAL = 2   // the tutorial is shown
    };

    static NewCampPartsHint* SetTask(NewCampTask* parent);  // 0x80514724

    explicit NewCampPartsHint(NewCampTask* parent);
    virtual ~NewCampPartsHint();                       // slot 0, 0x80514AB0
    virtual void Execute();                            // slot 2, 0x80514C14
    virtual void Draw();                               // slot 3, 0x80514C90
    virtual void SetMap(MapTask* map);                 // slot 5, 0x80514B44
    virtual void SetupLayouts();                       // slot 6, 0x8051531C
    virtual void Open();                               // slot 7, 0x805159CC
    virtual void Close();                              // slot 8, 0x80515A3C
    virtual void ExecutePage();                        // slot 9, 0x80515E48
    virtual void EnterPage();                          // slot 10, 0x80515ACC
    virtual void SetLayoutVisible(int visible);        // slot 13, 0x80515958
    virtual void SetMindows(atn::MindowsFolder* parent);  // slot 14, 0x80516740
    virtual void ResetFrameOn();                       // slot 16, 0x80516908
    virtual int IsLoading();                           // slot 17, 0x80514B3C

    void SetState(int state);  // 0x80515F2C, name descriptive
    void UpdateCategory();     // 0x80516008, name descriptive: STATE_CATEGORY
    void UpdateList();         // 0x80516410, name descriptive: STATE_LIST
    void SetListTexts();       // 0x80516548, name descriptive: sets the texts of the rows
    void MakeList();           // inlined in SetupLayouts, EnterPage and UpdateCategory, name descriptive
    void ResetList();          // makes the list again from its start; inlined in UpdateCategory, name descriptive

    int mHintState;                    // +0xD4, State
    int mUnkD8;                        // +0xD8, 0x805147F0, only cleared
    unsigned char mUnkDC[0x4];         // +0xDC, never used
    int mUnkE0;                        // +0xE0, 0x805147F4, only cleared
    unsigned char mUnkE4[0x4];         // +0xE4, never used
    int mCategory;                     // +0xE8, chosen category
    int mListCursor;                   // +0xEC, chosen tutorial
    int mListTop;                      // +0xF0, first tutorial that is shown
    atn::D3AnimeInstance* mTutorialList[ROW_NUM];  // +0xF4, /data/d2anime/hint_tutorial_list.d2a
    atn::D3Anime* mItemListBase;       // +0x11C, /data/d2anime/item_list_base.d2a
    atn::D3Anime* mTextNoItem;         // +0x120, /data/d2anime/shop_text_noitem.d2a
    atn::D3AnimeInstance* mScrollBar;  // +0x124, scroll_bar.d2a
    int mIsPopup;                      // +0x128, 1 while a popup of this page may be open
    std::vector<const db::TutorialInfo*> mTutorials;  // +0x12C, the tutorials of the category that the player knows
    TutorialTask* mTutorialTask;       // +0x138, 0x80514A50: TutorialTask of the page
    int mTutorialWaitFrame;            // +0x13C, frames until the state changes after the tutorial
    float mOpenRate;                   // +0x140, 0 if this is the current page, else 1
    atn::Vector3 mMoveOffset;          // +0x144, debug label "MoveOffset"
    atn::Vector3 mOpenOffset;          // +0x150, debug label "OpenOffset"
    atn::Color mTutorial;              // +0x15C, debug label "Tutorial"
    atn::Color mTutorialShadow;        // +0x16C, debug label "TutorialShadow"
    atn::Color mTips;                  // +0x17C, debug label "Tips"
    atn::Color mTipsShadow;            // +0x18C, debug label "TipsShadow"
    unsigned char mUnk19C[0x4];        // +0x19C, never used
};

#endif  // NEWCAMPPARTSHINT_H
