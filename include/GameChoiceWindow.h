#pragma once
#ifndef GAMECHOICEWINDOW_H
#define GAMECHOICEWINDOW_H

#include "GameMessage.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/Task.h"

// sizeof 0x88. Constructor 0x803B434C, destructor 0x803B443C, vtable 0x8078B4D0.
// The names of the members are descriptive, unless a comment says something else.
class GameChoiceWindow : public atn::Task {
public:
    enum { CHOICE_MAX = 4 };

    enum State {
        STATE_CLOSED = 0,
        STATE_OPENING = 1,
        STATE_OPEN = 2,
        STATE_ANSWERED = 3,
        STATE_CLOSING = 4
    };

    explicit GameChoiceWindow(atn::Task* parent);
    virtual ~GameChoiceWindow();  // slot 0, 0x803B443C
    virtual bool Query();         // slot 1, 0x803B4494
    virtual void Execute();       // slot 2, 0x803B4564

    // The names of the methods are descriptive.
    static GameChoiceWindow* SetTask(atn::Task* parent);  // inlined in 0x803B5470
    bool IsAnswered() const;  // 0x803B4C24
    void SetChoices();        // 0x803B4C38, name descriptive: sets up the answers of mMessage

    void Open(const GameMessage* message) {
        mMessage = message;
        mState = STATE_OPENING;
        mTime = 0;
        mSelected = 0;
        SetChoices();
    }
    void Close() {
        mState = STATE_CLOSING;
        mTime = 0;
    }
    void Select(int choice) {
        if (mEnabled[choice]) {
            mAnswer = choice;
            mState = STATE_ANSWERED;
            mSelected = mChoices[mAnswer];
        }
    }
    int GetAnswer() const { return mAnswer; }

    typedef atn::D2A_TaskInstanceBase<32, 8> Layout;

    const GameMessage* mMessage;   // +0x48, text of the answers
    Layout* mBase;                 // +0x4C, /data/d2anime/ui_select_4.d2a
    Layout* mChoices[CHOICE_MAX];  // +0x50, ui_select_4_l.d2a, _r, _u and _d
    Layout* mSelected;             // +0x60, layout of the answer
    int mEnabled[CHOICE_MAX];      // +0x64, whether there is a text for the choice
    int mTime;                     // +0x74, frames since the change of the state
    int mState;                    // +0x78
    int mAnswer;                   // +0x7C, -1 for none
    int mChoiceNum;                // +0x80, number of the lines of the text
    int mStickFree;                // +0x84, the stick has been let go since the window opened
};

#endif  // GAMECHOICEWINDOW_H
