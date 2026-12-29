#pragma once
#ifndef MP_D2ACOMMONDIALOG_H
#define MP_D2ACOMMONDIALOG_H

#include "atn/D2A_Task.h"

namespace MP {
class D2ACommonDialog;
}

namespace MP {

// Common notice and yes/no dialog for multiplayer menus. sizeof 0x78 (0x804AC430),
// constructor 0x804AC488, vtable 0x80790888.
// The names of the members without another source are descriptive.
class D2ACommonDialog : public atn::Task {
public:
    static D2ACommonDialog* GetInstance() { return instance_; }  // 0x804D16E0, weak
    // 0x804AC430, name descriptive, creates MP::D2ACommonDialog::instance_
    static D2ACommonDialog* CreateInstance(atn::Task* parent);

    static D2ACommonDialog* instance_;  // 0x8087F588, name descriptive as in the sister classes

    explicit D2ACommonDialog(atn::Task* parent);  // 0x804AC488
    virtual ~D2ACommonDialog();                   // 0x804AC588
    virtual bool Query();                         // 0x804AC5E0
    virtual void Execute();                       // 0x804AD8CC
    virtual void Draw();                          // 0x804ADB60

    // Values of mState. The names are descriptive.
    enum {
        STATE_CLOSED = 0,
        STATE_NOTICE = 1,
        STATE_NOTICE_END = 2,  // the notice was closed
        STATE_YES_NO = 3,
        STATE_YES = 4,  // answers of STATE_YES_NO
        STATE_NO = 5
    };

    bool IsAnswered() const;                          // 0x804AC734, name descriptive, was the dialog answered
    bool IsYesAnswered() const;                       // 0x804AC79C, name descriptive
    bool IsNoAnswered() const;                        // 0x804AC7EC, name descriptive
    void OpenNotice(int loop, float step, int type);  // 0x804AC83C, name descriptive
    // 0x804AC96C, name descriptive, opens the yes/no dialog
    void OpenYesNo(int loop, float step, int cursor, int type);
    void Close();                                     // 0x804ACAF8, name descriptive
    void ShowLayouts();                               // 0x804ACD10, name descriptive
    void HideLayouts();                               // 0x804ACDBC, name descriptive
    void ClearTexts();                                // 0x804ACE68, name descriptive
    void SetTextLine(const wchar_t* text, int line);  // 0x804AD000, name descriptive, sets one line of its text
    void SetText(const wchar_t* text);                // 0x804AD1EC, name descriptive
    void Cancel();                                    // 0x804AD738, name descriptive

    bool IsClosed() const { return mState == STATE_CLOSED; }  // 0x804D6000

    int mCursor;               // +0x48, cursor of the answer
    int mState;                // +0x4C, STATE_
    int mType;                 // +0x50, layout in use
    atn::D2A_Task* mLayouts[6];  // +0x54, camp_info.d2a and others
    int mCursorNum;            // +0x6C, argument num of MoveListCursor
    int mCursorRowNum;         // +0x70, argument rowNum of MoveListCursor
    int mUnk74;                // +0x74, never used
};

}  // namespace MP

#endif  // MP_D2ACOMMONDIALOG_H
