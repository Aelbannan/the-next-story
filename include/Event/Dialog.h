#pragma once
#ifndef EVENT_DIALOG_H
#define EVENT_DIALOG_H

#include "atn/D2A_Task.h"
#include "atn/LipSyncControl.h"
#include "atn/RenderConfig.h"
#include "atn/SimpleArray.h"
#include "atn/Task.h"
#include "atn/Texture.h"
#include "atn/Vector2.h"
#include "std/basic_string.h"

class CharaTask;

namespace Event {

class Actor;
class DialogHead;

// Window with the texts of an event and the heads of the characters. sizeof 0x1A0 (allocation in 0x802288D0),
// constructor 0x802280B4, primary vtable 0x807839E0.
class Dialog : public atn::Task {
public:
    // Values of mTextState. Names descriptive.
    enum { TEXT_STATE_NONE = 0, TEXT_STATE_APPEARS = 1, TEXT_STATE_COMPLETE = 2, TEXT_STATE_WAITS = 3 };
    static Dialog* SetTask(atn::Task* parent);  // 0x802288D0, name as in the other tasks

    explicit Dialog(atn::Task* parent);
    virtual ~Dialog();           // slot 0, 0x80229D20
    virtual bool Query();        // slot 1, 0x802296BC
    virtual void Execute();  // slot 2, 0x80229DEC, empty
    virtual void Draw();         // slot 3, 0x80229AC0

    // The names of the parameters are those of "dialog.speaker" and "dialog.text" in Event/ActionType.cpp. The game
    // does not use sceneNo and style.
    // 0x80228AF4, only calls SetSpeaker, name descriptive
    void ShowSpeaker(int place, const Actor* actor, int mood, int moodId, int length, int sceneNo);
    // Shows the head of a character at this place.
    // 0x80228AF8, name descriptive
    void SetSpeaker(int place, const Actor* actor, int mood, int moodId, int length, int sceneNo);
    // 0x80228CA0, name descriptive: writes a line of the text
    void AddText(int section, const wchar_t* text, int anim, int size, int style, int color, int append, float length,
                 float speed, int line);
    void Start();                                  // 0x80228FD8, name descriptive
    bool WaitForButton();                          // 0x802291BC, name descriptive: waits at the end of a cut
    void End();                                    // 0x80229240, name descriptive
    void Clear(int hideHeads);                     // 0x802292AC, name descriptive
    void UpdateInput();                            // 0x80229414, name descriptive
    // 0x8022960C, name descriptive: head that shows this actor, 0 if there is none
    CharaTask* GetSpeaker(const Actor* actor);
    void Update();                                 // 0x802297AC, name descriptive

    // The name is descriptive.
    struct PlaceInfo {
        float mX;    // +0x00
        float mY;    // +0x04
        int mAlign;  // +0x08
    };

private:
    // The names of the nested types are descriptive.
    struct Head {
        Head() : mKey(0) {}

        unsigned int mKey;   // +0x00: made of the character and of the mood by Event::Dialog::Dialog
        DialogHead* mTask;   // +0x04
    };

    struct Place {
        const PlaceInfo* mRate;  // +0x00: x and y as a part of the screen (0x80742E58)
        atn::Vector2 mPos;       // +0x04
        DialogHead* mHead;       // +0x0C: 0
    };

    void SetPlaces();  // inlined in Event::Dialog::Dialog and Clear, descriptive
    static std::string GetModelName(const Actor* actor, int mood);  // 0x80228928, name descriptive
    // Inlined in Event::Dialog::Dialog and SetSpeaker, the names are descriptive.
    static unsigned int MakeKey(const Actor* actor, int mood);
    Head* FindHead(const Actor* actor, int mood);

    int mHeadNum;                                              // +0x048
    Head mHeads[16];                                           // +0x04C
    Place mPlaces[4];                                          // +0x0CC
    atn::D2A_Task* mButton;                                    // +0x10C: ui_c_event_button.d2a
    int mTextState;                                            // +0x110: TEXT_STATE_
    int mTextWait;                                             // +0x114: -1, frames of TEXT_STATE_COMPLETE
    int mSavedFlag;                                            // +0x118: 0
    int mLastPlace;                                            // +0x11C: -1
    atn::Texture mFilter;                                      // +0x120: ui_c_event_under_filter.texture
    int mFilterFrame;                                          // +0x150: -1, the filter is drawn from 0 on (0x80229AC0)
    atn::RenderConfig::Dof mDof;                               // +0x154
    atn::LipSyncData mLipSync;                                 // +0x184: copy of mLipSyncParams
    atn::SimpleArray<atn::LipSyncData::Param> mLipSyncParams;  // +0x190: eight elements with 5 and 1
    unsigned char mIsTextComplete;                             // +0x198: 0
    unsigned char mIsStarted;                                  // +0x199: 0
};

}  // namespace Event

#endif  // EVENT_DIALOG_H
