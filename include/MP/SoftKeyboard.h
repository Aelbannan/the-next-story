#pragma once
#ifndef MP_SOFTKEYBOARD_H
#define MP_SOFTKEYBOARD_H

// First: the RTTI stands in reverse order of the declarations, that of atn::Task behind that of the keyboard.
#include "atn/Task.h"

#include "atn/SoftKeyboardU.h"

namespace atn {
class D2A_Task;
}  // namespace atn

namespace MP {

// Keyboard on the screen for the name of the player. sizeof 0x25C0, constructor 0x805029E0, vtable 0x80792D38. The
// names of the members and of the states are descriptive.
class SoftKeyboard : public atn::Task {
public:
    typedef atn::SoftKeyboardU::Key Key;

    enum { ROW_NUM = 4, COLUMN_NUM = 11, KEY_NUM = 38, FUNCTION_KEY_NUM = 4, NAME_LENGTH = 8 };
    enum State {
        STATE_CLOSED = 0,
        STATE_OPEN = 1,
        STATE_INPUT = 2,
        STATE_CLOSE = 3,  // the layouts play backwards
        STATE_DIALOG = 4  // waits for the message that the name is empty
    };

    explicit SoftKeyboard(atn::Task* parent);
    virtual ~SoftKeyboard();     // slot 0, 0x80504A44
    virtual bool Query();        // slot 1, 0x80504AB8
    virtual void Execute();  // slot 2, 0x80504D50
    virtual void Draw();         // slot 3, 0x80505084

    static SoftKeyboard* SetTask(atn::Task* parent);  // 0x80502978, the name follows the other tasks

    static SoftKeyboard* instance_;  // 0x8087F860, name descriptive as in the sister classes
    // 0x80504C04, name descriptive: shows the text of the keyboard in the layout
    void ShowText();
    void Open();                                      // 0x805053FC, name descriptive: opens the keyboard
    void Close();                                     // 0x8050541C, name descriptive: closes it

    void SetText(const wchar_t* text) { mKeyboard.SetText(text); }  // inlined in MP::D2AMpMenu::SetState
    const wchar_t* GetText() const { return mKeyboard.GetText(); }  // inlined in MP::D2AMpMenu::EndPrevState

    atn::D2A_Task* mLogo;                          // +0x48, /data/d2anime/online_name_logo.d2a
    atn::D2A_Task* mBase;                          // +0x4C, /data/d2anime/online_name_base.d2a
    atn::D2A_Task* mKey[KEY_NUM];                  // +0x50, /data/d2anime/online_name_key1.d2a
    atn::D2A_Task* mFunctionKey[FUNCTION_KEY_NUM];  // +0xE8, back, space, random and end

    atn::SoftKeyboardU mKeyboard;  // +0xF8, sizeof 0x24B4
    State mState;                  // +0x25AC
    int mCursor;                   // +0x25B0, number of the cursor position in the layout
    int mLength;                   // +0x25B4, number of characters that are shown
    int mIsDecided;                // +0x25B8, 0 if the input was cancelled
    unsigned char mUnk25BC[0x4];   // +0x25BC, never used

private:
    // Called by the keyboard, the constructor binds them. The names are descriptive.
    // 0x805058EC, name descriptive
    void OnMove(int oldRow, int oldColumn, const Key& oldKey, int row, int column, const Key& key);
    void OnPress(int row, int column, const Key& key);    // 0x80505514, name descriptive: a key was pressed
    void OnRelease(int row, int column, const Key& key);  // 0x805058E8, name descriptive: does nothing
    void OnFinish();                                      // 0x80505974, name descriptive: end of the input
    void OnDelete();                                      // 0x80505AB8, name descriptive: removes a character
    void OnCancel();                                      // 0x80505BBC, name descriptive
    void OnDraw(int row, int column, const Key& key, int isCursor);  // 0x80505C20, name descriptive: draws a key
};

}  // namespace MP

#endif  // MP_SOFTKEYBOARD_H
