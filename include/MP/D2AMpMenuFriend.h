#pragma once
#ifndef MP_D2AMPMENUFRIEND_H
#define MP_D2AMPMENUFRIEND_H

#include "atn/D2A_Task.h"
#include "atn/TaskGroup.h"
#include "atn/net/Manager.h"
#include "std/vector.h"

namespace MP {
class D2AMpMenuFriend;
}

namespace MP {

// List of the friends: adds one by the key and deletes one. sizeof 0x3B8 (0x804B6988). The class name is from RTTI;
// member names are descriptive, method names are descriptive or keep their address.
class D2AMpMenuFriend : public atn::Task {
public:
    static D2AMpMenuFriend* GetInstance() { return instance_; }  // 0x804D5FB4, weak
    // 0x804B6988, name descriptive: creates the instance when needed
    static D2AMpMenuFriend* CreateInstance(atn::Task* parent);

    static D2AMpMenuFriend* instance_;  // 0x8087F5B0, name descriptive as in the sister classes

    explicit D2AMpMenuFriend(atn::Task* parent);  // 0x804B69F0
    virtual ~D2AMpMenuFriend();                   // slot 0, 0x804B6D4C
    virtual bool Query();                         // slot 1, 0x804B6DFC
    virtual void Execute();                       // slot 2, 0x804B7920
    virtual void Draw();                          // slot 3, 0x804B8A80
    virtual void OnOpen();                        // slot 5, 0x804B76EC, name descriptive
    virtual void OnClose();                       // slot 6, 0x804B76F0, name descriptive

    // Values of mState. The names are descriptive.
    enum State {
        STATE_NONE = 0,
        STATE_START = 1,
        STATE_LIST = 2,
        STATE_DELETE = 3,  // asks whether to delete the friend
        STATE_INPUT = 4,   // input of the key of a new friend
        STATE_CLOSE = 5,
        STATE_END = 6
    };

    void SetState(int state);             // 0x804B6F08, name descriptive: next state
    void EndPrevState();                  // 0x804B76F4, name descriptive: ends the previous state
    void UpdateList();                    // 0x804B79F4, name descriptive: input of the list
    void UpdateQuestion();                // 0x804B7F88, name descriptive: input of the question
    void UpdateKey();                     // 0x804B83F4, name descriptive: input of the key
    void DrawList();                      // 0x804B8C54, name descriptive
    void DrawListClosing();               // 0x804B8E14, name descriptive: draws the list while it closes
    void SetRows();                       // 0x804B9014, name descriptive: fills the lines of the list
    void SetOnlineStates();               // 0x804B9694, name descriptive: shows who is online
    int GetFriendStateText(int friendNo);  // 0x804B988C, name descriptive: number of the text for the state of a friend
    void SetKeyDigits();                  // 0x804B9960, name descriptive: places the digits of the key
    bool DeleteFriend(wchar_t* message);  // 0x804B9B68, name descriptive: deletes the selected friend
    void End();                           // 0x804B9D40, name descriptive

    int GetState() const { return mState; }  // inlined in MP::D2AMpMenu::Execute and Draw

private:
    enum {
        ROW_NUM = 10,
        DIGIT_NUM = 12,
        ARROW_NUM = 2
    };

    void ReadFriends();
    int GetInput(int count);
    const wchar_t* GetFriendName(atn::net::UserData* user, int index);

    wchar_t mMessage[256];                            // +0x48, result of deleting a friend
    bool mSaving;                                     // +0x248, waits for the file
    atn::D2A_Task* mLogo;                             // +0x24C, online_friendlist_logo.d2a
    atn::D2A_Task* mBase;                             // +0x250, online_friendlist_base.d2a
    atn::D2A_Task* mMyself;                           // +0x254, online_friendlist_list.d2a
    atn::D2A_Task* mList[ROW_NUM];                    // +0x258, online_friendlist_list.d2a
    atn::D2A_Task* mInputBase;                        // +0x280, online_friendlist_input_base.d2a
    atn::D2A_Task* mInputCursor;                      // +0x284, online_friendlist_input2.d2a
    atn::D2A_Task* mInputDigits[DIGIT_NUM];           // +0x288, online_friendlist_input1.d2a
    atn::D2A_Task* mScrollBar;                        // +0x2B8, scroll_bar.d2a
    int mState;                                       // +0x2BC
    int mPrevState;                                   // +0x2C0
    int mUnk2C4;                                      // +0x2C4, never used
    int mTop;                                         // +0x2C8, number of friends above the window
    int mArrowTimes[ARROW_NUM];                       // +0x2CC, flashing of the arrows of the digit, -1 for none
    int mSkip;                                        // +0x2D4, skips one Execute
    int mUnk2D8;                                      // +0x2D8, only set by the constructor
    int mUnk2DC;                                      // +0x2DC, only set by the constructor
    int mCursor;                                      // +0x2E0, 0 for the own line, which adds a friend
    int mDigit;                                       // +0x2E4, cursor of the key
    int mDigits[DIGIT_NUM];                           // +0x2E8
    int mSelected;                                    // +0x318, cursor of the friend to delete, -1 for none
    int mUpdateTime;                                  // +0x31C, frames until the names are read again
    int mCloseFrame;                                  // +0x320
    atn::D2A_TaskGroup<atn::D2A_Task*, 32> mLayouts;  // +0x324
    std::vector<int> mFriends;                        // +0x3A8, numbers for atn::net::UserData
    int mUnk3B4;                                      // +0x3B4, never used
};

}  // namespace MP

#endif  // MP_D2AMPMENUFRIEND_H
