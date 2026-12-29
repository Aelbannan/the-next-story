#pragma once
#ifndef GAMETEXTMESSAGEWINDOW_H
#define GAMETEXTMESSAGEWINDOW_H

#include "GameMessage.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/SoundHandle.h"
#include "atn/Task.h"
#include "atn/static_deque.h"

// Window with the text of a voice. sizeof 0x1C0. Creator 0x803B612C, constructor 0x803B6190, destructor 0x803B6260,
// vtable 0x8078B460.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, unless a comment says something else.
class GameTextMessageWindow : public atn::Task {
public:
    enum State {
        STATE_CLOSED = 0,
        STATE_OPENING = 1,
        STATE_OPEN = 2,
        STATE_CLOSING = 3
    };
    enum { VOICE_WAIT_MAX = 90 };  // frames

    explicit GameTextMessageWindow(atn::Task* parent);
    virtual ~GameTextMessageWindow();  // slot 0, 0x803B6260
    virtual bool Query();              // slot 1, 0x803B62C8
    virtual void Execute();            // slot 2, 0x803B6324

    // SetTask, Open, Close and PushNext are in LastWorld_tools.rso with these parameters.
    static GameTextMessageWindow* SetTask(atn::Task* parent);  // 0x803B612C

    // 0x803B6970: shows a message if no more important one is there; time 0 stands for the length of the voice
    void Open(const GameMessage& message, int time, float priority);
    void Close(int now);  // 0x803B6C88
    // 0x803B6E04, name descriptive: the same as Open for a window that is open
    void Reopen(const GameMessage& message, int time, float priority);
    void PushNext(const GameMessage& message);  // 0x803B78B4: the message comes after the present one
    void SetEndFlag();                          // 0x803B78E8, name descriptive: sets the flag that waits for the end

    // Inlined in GameEventScript::ExecComSubtitle, the name is descriptive.
    bool IsReady(float priority) const { return mState == 0 || priority <= mPriority; }
    int GetState() const { return mState; }  // the same

private:
    // Inlined everywhere; the names are descriptive.
    bool HasVoice() const;
    static bool IsKeyActive();
    void PlayVoice();
    void Start();

    void SetTexts();  // 0x803B710C, name descriptive: writes mMessage to the layout

public:
    atn::D2A_TaskInstanceBase<32, 8>* mWindow;                // +0x48, /data/d2anime/ui_friend_mes.d2a
    const GameMessage* mMessage;                              // +0x4C
    int mState;                                               // +0x50, State
    int mOpenWaitFrame;                                       // +0x54, frames until the window opens
    int mTime;                                                // +0x58, frames until it closes
    int mVoiceWaitFrame;                                      // +0x5C, frames that the voice has been loading
    float mPriority;                                          // +0x60, priority of the message
    int mUnk64;                                               // +0x64, 0x803B61E4, only set by the constructor
    float mUnk68;                                             // +0x68, 0x803B61E8, only set by the constructor
    atn::SoundHandle mVoice;                                  // +0x6C
    bool mUsesMessageWindow;                                  // +0x70, the GameMessageWindow is open with
                                                              // mWindowMessage
    bool mHasEndFlag;                                         // +0x71, a flag is set at the end
    int mIsEndFlagGlobal;                                     // +0x74, 0 local flag, 1 global flag
    int mEndFlagNo;                                           // +0x78, number of the flag
    GameMessage mWindowMessage;                               // +0x7C, without a text
    atn::static_deque<const GameMessage*, 64> mNextMessages;  // +0xB4, messages of PushNext
    unsigned char mUnk1BC[0x4];                               // +0x1BC, never used
};

#endif  // GAMETEXTMESSAGEWINDOW_H
