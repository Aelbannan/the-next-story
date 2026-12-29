#pragma once
#ifndef MP_D2AMPMENUFRIENDROOM_H
#define MP_D2AMPMENUFRIENDROOM_H

#include "atn/D2A_Task.h"
#include "atn/TaskGroup.h"
#include "std/vector.h"

namespace MP {
class D2AMpMenuFriendRoom;
}

namespace MP {

// List of the rooms of the friends: opens an own room or enters one. sizeof 0x110 (0x804B9D44). The class name is from
// RTTI; member names are descriptive, method names are descriptive or keep their address.
class D2AMpMenuFriendRoom : public atn::Task {
public:
    static D2AMpMenuFriendRoom* GetInstance() { return instance_; }  // 0x804D5FBC, weak
    // 0x804B9D44, name descriptive: creates the instance when needed
    static D2AMpMenuFriendRoom* CreateInstance(atn::Task* parent);

    static D2AMpMenuFriendRoom* instance_;  // 0x8087F5B8, name descriptive as in the sister classes

    explicit D2AMpMenuFriendRoom(atn::Task* parent);  // 0x804B9DAC
    virtual ~D2AMpMenuFriendRoom();                   // slot 0, 0x804BA088
    virtual bool Query();                             // slot 1, 0x804BA138
    virtual void Execute();                           // slot 2, 0x804BA82C
    virtual void Draw();                              // slot 3, 0x804BAFAC
    virtual void OnOpen();                            // slot 5, 0x804BA824, name descriptive
    virtual void OnClose();                           // slot 6, 0x804BA828, name descriptive

    // Values of mState. The names are descriptive.
    enum State {
        STATE_NONE = 0,
        STATE_START = 1,
        STATE_LIST = 2,
        STATE_CLOSE = 4,
        STATE_END = 5,
        STATE_WAIT = 6,
        STATE_LOBBY = 7,
        STATE_CONNECT = 8,  // opens or enters a room
        STATE_CONNECT_END = 9,
        STATE_QUIT = 10  // set by End()
    };

    void StartConnect();             // inlined in 0x804BA350: text of the state STATE_CONNECT, name descriptive
    void SetState(int state);        // 0x804BA350, name descriptive: next state
    void UpdateList();               // 0x804BA970, name descriptive: input of the list
    void DrawList();                 // 0x804BB10C, name descriptive
    // 0x804BB2CC, name descriptive: fills the lines of the list, after it has read the friends again
    void SetRows(int isUpdate);
    void End();                      // 0x804BBB60, name descriptive: hides everything

    // The names are descriptive.
    int GetState() const { return mState; }           // inlined in 0x804B0F58 and 0x804FB460
    int IsCanceled() const { return mCanceled; }      // inlined in MP::D2AMpMenu::Execute

private:
    enum {
        ROW_NUM = 10
    };

    int GetInput(int count);
    void LeaveState();
    void UpdateStart();
    void ReadFriends();

    atn::D2A_Task* mLogo;                             // +0x48, online_groupselect_logo.d2a
    atn::D2A_Task* mBase;                             // +0x4C, online_groupselect_base.d2a
    atn::D2A_Task* mList[ROW_NUM];                    // +0x50, online_groupselect_list.d2a
    atn::D2A_Task* mInfoBack;                         // +0x78, online_info_back.d2a
    atn::D2A_Task* mInfoCancel;                       // +0x7C, online_info_cancel.d2a
    atn::D2A_Task* mScrollBar;                        // +0x80, scroll_bar.d2a
    atn::D2A_Task* mConnect;                          // +0x84, online_connect_base.d2a
    int mState;                                       // +0x88
    int mPrevState;                                   // +0x8C
    int mUnk90;                                       // +0x90, never used
    int mTop;                                         // +0x94, number of friends above the window
    int mUnk98[2];                                    // +0x98, never used
    int mCanceled;                                    // +0xA0, the player has left the list
    int mUnkA4;                                       // +0xA4, only set by the constructor
    int mUnkA8;                                       // +0xA8, only set by the constructor
    int mCursor;                                      // +0xAC, 0 for the own room
    int mUnkB0;                                       // +0xB0, never used
    int mRoomNum;                                     // +0xB4, number of friends with a state
    atn::D2A_TaskGroup<atn::D2A_Task*, 16> mLayouts;  // +0xB8
    std::vector<int> mFriends;                        // +0xFC, numbers for atn::net::UserData
    int mUpdateTime;                                  // +0x108, frames until the friends are read again
    int mUnk10C;                                      // +0x10C, never used
};

}  // namespace MP

#endif  // MP_D2AMPMENUFRIENDROOM_H
