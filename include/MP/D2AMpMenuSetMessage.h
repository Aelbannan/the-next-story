#pragma once
#ifndef MP_D2AMPMENUSETMESSAGE_H
#define MP_D2AMPMENUSETMESSAGE_H

#include "MP/Manager2.h"
#include "atn/D2A_Task.h"
#include "atn/SoundHandle.h"
#include "atn/TaskGroup.h"

namespace MP {

// Menu that chooses the voice messages for the 40 slots of the list: slot, category, group and message are selected
// one after the other. sizeof 0x218 (0x804C8778). The class name is from RTTI; member names are descriptive, method
// names are descriptive or keep their address.
// The names of the members without another source are descriptive.
class D2AMpMenuSetMessage : public atn::Task {
public:
    static D2AMpMenuSetMessage* CreateInstance(atn::Task* parent);  // 0x804C8778, name descriptive

    static D2AMpMenuSetMessage* instance_;  // 0x8087F5EC, name descriptive as in the sister classes

    explicit D2AMpMenuSetMessage(atn::Task* parent);  // 0x804C87E0
    virtual ~D2AMpMenuSetMessage();                   // slot 0, 0x804C8C30
    virtual bool Query();                             // slot 1, 0x804C8CF4
    virtual void Execute();                           // slot 2, 0x804C972C
    virtual void Draw();                              // slot 3, 0x804CAF88
    virtual void OnOpen();                            // slot 5, 0x804C9358, name descriptive
    virtual void OnClose();                           // slot 6, 0x804C935C, name descriptive

    // Values of mState. The names are descriptive.
    enum {
        STATE_NONE = 0,
        STATE_START = 1,
        STATE_SLOT = 2,
        STATE_RESET = 3,  // asks whether to reset
        STATE_CATEGORY = 4,
        STATE_GROUP = 5,
        STATE_MESSAGE = 6,
        STATE_CLOSE = 7,
        STATE_END = 8
    };

    void SetState(int state);                // 0x804C8D80, name descriptive: next state
    void EndPrevState();                     // 0x804C9360, name descriptive: ends the previous state
    // 0x804C9C88, name descriptive: moves the cursor, 1 for the A button, 2 for B
    int MoveCursor(int columns, int rows);
    void UpdateSlots();                      // 0x804C9EF8, name descriptive: input of the slots
    void UpdateMessages();                   // 0x804CA250, name descriptive: input of the messages
    void SetGroupPositions();                // 0x804CAAE8, name descriptive: places the lists of categories and groups
    void SetMessagePositions();              // 0x804CAD90, name descriptive: places the list of messages
    void DrawCursor();                       // 0x804CB0B8, name descriptive
    void DrawSlots();                        // 0x804CB2F0, name descriptive: draws the texts of the slots
    void DrawCategories();                   // 0x804CB74C, name descriptive
    void DrawGroups();                       // 0x804CBA1C, name descriptive
    void DrawMessages();                     // 0x804CBBD8, name descriptive
    void DrawMessageTexts();                 // 0x804CBCD0, name descriptive: draws the texts of the messages
    void SetCategoryTexts();                 // 0x804CC618, name descriptive
    bool HasMessage(int category, int group);  // inlined in 0x804CC7A4; the name is descriptive
    void SetGroupTexts();                    // 0x804CC7A4, name descriptive
    void FindMessages();                     // 0x804CCB54, name descriptive: finds the messages of the group
    void ScrollMessages(int delta);          // 0x804CD2F8, name descriptive

    int GetState() const { return mState; }  // inlined in MP::D2AMpMenu::Execute and Draw, the name is descriptive

private:
    enum {
        COLUMN_COUNT = 3,
        LIST_COUNT = 24,
        GROUP_COUNT = 20,
        ROW_COUNT = 8
    };

    void PlaySelect();
    void PlayMessageVoice(const PlayMessage* message);

    atn::D2A_Task* mLogo;                              // +0x48, online_message_logo.d2a
    atn::D2A_Task* mBase;                              // +0x4C, online_message_base.d2a
    atn::D2A_Task* mSelectBase;                        // +0x50, online_message_select_base.d2a
    atn::D2A_Task* mMessageWindow;                     // +0x54, online_message_select3.d2a
    atn::D2A_Task* mColumns[COLUMN_COUNT];             // +0x58, online_message_select1.d2a
    atn::D2A_Task* mSelected[2];                       // +0x64, online_message_select2.d2a
    atn::D2A_Task* mSelectedText[2];                   // +0x6C, online_message_list.d2a
    atn::D2A_Task* mList[LIST_COUNT];                  // +0x74, online_message_list.d2a
    atn::D2A_Task* mScrollBar;                         // +0xD4, scroll_bar.d2a
    int mState;                                        // +0xD8
    int mPrevState;                                    // +0xDC
    int mSkipExecute;                                  // +0xE0, skips one Execute
    int mCursor;                                       // +0xE4
    int mCount;                                        // +0xE8, number of messages in the group
    int mTop;                                          // +0xEC, number of messages above the window
    int mRows[ROW_COUNT];                              // +0xF0, messages in the window, -1 for none
    int mGroupEnabled[GROUP_COUNT];                    // +0x110, 1 if the category has messages of the group
    int mSlot;                                         // +0x160
    int mCategory;                                     // +0x164
    int mGroup;                                        // +0x168
    int mMessageCursor;                                // +0x16C
    float mScrollTimer;                                // +0x170, moves a text that is too long
    atn::SoundHandle mVoice;                           // +0x174
    atn::D2A_TaskGroup<atn::D2A_Task*, 37> mLayouts;   // +0x178
    int mChanged;                                      // +0x210, the slots have to be saved
};

}  // namespace MP

#endif  // MP_D2AMPMENUSETMESSAGE_H
