#pragma once
#ifndef MP_D2AMPMENUMESSAGELIST_H
#define MP_D2AMPMENUMESSAGELIST_H

#include "atn/D2A_Task.h"
#include "atn/TaskGroup.h"

namespace MP {
class D2AMpMenuMessageList;
}

extern int gMessagePage;  // shown page of the message slots

namespace MP {

// List of the voice messages that the player has chosen in D2AMpMenuSetMessage; one is sent in the lobby or in a
// match. sizeof 0xB8 (0x804C2FF8). The class name is from RTTI; member names are descriptive, method names are
// descriptive or keep their address.
class D2AMpMenuMessageList : public atn::Task {
public:
    static D2AMpMenuMessageList* GetInstance() { return instance_; }  // 0x804D5FCC, weak
    // 0x804C2FF8, name descriptive: creates the instance when needed
    static D2AMpMenuMessageList* CreateInstance(atn::Task* parent);

    static D2AMpMenuMessageList* instance_;  // 0x8087F5D4, name descriptive as in the sister classes

    explicit D2AMpMenuMessageList(atn::Task* parent);  // 0x804C3060
    virtual ~D2AMpMenuMessageList();                   // slot 0, 0x804C319C
    virtual bool Query();                              // slot 1, 0x804C3220
    virtual void Execute();                            // slot 2, 0x804C3B78
    virtual void Draw();                               // slot 3, 0x804C506C
    virtual void OnOpen();                             // slot 5, 0x804C38B8, name descriptive
    virtual void OnClose();                            // slot 6, 0x804C38BC, name descriptive

    // Values of mState. The names are descriptive.
    enum State {
        STATE_NONE = 0,
        STATE_START = 1,
        STATE_SELECT = 2,
        STATE_CLOSE = 3,
        STATE_END = 4
    };

    void SetState(int state);      // 0x804C35F0, name descriptive: next state
    void ShowButtonHelp(int enable);  // 0x804C38C0, name descriptive: shows or hides the help for the buttons
    int MoveCursor(int count);     // 0x804C4150, name descriptive: moves the cursor, 1 for the A button, 2 for B
    void UpdateList();             // 0x804C4530, name descriptive: input of the list
    void DrawList();               // 0x804C50C0, name descriptive
    void End();                    // 0x804C5638, name descriptive

    int GetState() const { return mState; }                 // inlined in 0x804BD9D4, the name is descriptive
    bool IsEnd() const { return mState == STATE_END; }  // 0x804D65B0, name descriptive

private:
    atn::D2A_Task* mBase;                             // +0x48, online_message_base2.d2a
    atn::D2A_Task* mCursorMark;                       // +0x4C, camp_cursor.d2a
    atn::D2A_TaskGroup<atn::D2A_Task*, 16> mLayouts;  // +0x50
    int mState;                                       // +0x94
    int mPrevState;                                   // +0x98
    int mUnk9C;                                       // +0x9C, never used
    int mSkip;                                        // +0xA0, skips one Execute
    int mUnkA4;                                       // +0xA4, only set by the constructor
    int mUnkA8;                                       // +0xA8, only set by the constructor
    int mCursor;                                      // +0xAC
    float mScrollTimer;                               // +0xB0, moves a text that is too long
    int mUnkB4;                                       // +0xB4, never used
};

}  // namespace MP

#endif  // MP_D2AMPMENUMESSAGELIST_H
