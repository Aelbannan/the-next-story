#pragma once
#ifndef GAMEMESSAGEWINDOW_H
#define GAMEMESSAGEWINDOW_H

#include "GameChoiceWindow.h"
#include "GameMessage.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/Task.h"

// Window with a message of a character. sizeof 0x60, vtable 0x8078B4A0. The method names are descriptive.
class GameMessageWindow : public atn::Task {
public:
    enum State {
        STATE_CLOSED = 0,
        STATE_OPENING = 1,
        STATE_OPEN = 2,
        STATE_CLOSING = 3,
        STATE_CHOICE = 4
    };

    explicit GameMessageWindow(atn::Task* parent);  // inlined in SetTask
    virtual ~GameMessageWindow();
    virtual bool Query();
    virtual void Execute();

    static GameMessageWindow* SetTask(atn::Task* parent);  // 0x803B5470

    void Open(const GameMessage& message, int time);  // 0x803B5774
    void Close(int now);                              // 0x803B57B0: at once if the argument is set
    void CloseChoice();                               // 0x803B57EC
    void OpenNext(const GameMessage& message, int time);  // 0x803B5830, name in LastWorld_tools.rso
    void OpenChoice(int id);                          // 0x803B583C: with a message of the scene
    void OpenChoice(const GameMessage* message);      // 0x803B58D8
    int IsDecided() const;                           // 0x803B5950: open and the key to go on is pressed

    bool IsClosed() const { return mState == STATE_CLOSED; }
    bool IsOpen() const { return mState == STATE_OPEN || mState == STATE_CHOICE; }
    GameChoiceWindow* GetChoice() const { return mChoice; }
    int GetState() const { return mState; }  // inlined in GameTask::CanOpenMenu

private:
    void SetMessage();  // 0x803B5974: writes mMessage to the layout

    atn::D2A_TaskInstanceBase<32, 8>* mWindow;  // +0x48, /data/d2anime/ui_talk.d2a
    const GameMessage* mMessage;                // +0x4C
    int mState;                                 // +0x50
    GameChoiceWindow* mChoice;                  // +0x54
    int mTime;                                  // +0x58, frames until the window closes, 0 for no limit
    int mUnk5C;                                 // +0x5C, not initialised, never used
};

#endif  // GAMEMESSAGEWINDOW_H
