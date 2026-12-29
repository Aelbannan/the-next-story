#pragma once
#ifndef ATN_SOFTKEYBOARDBASE_H
#define ATN_SOFTKEYBOARDBASE_H

#include "atn/Vector2.h"
#include "atn/static_string.h"
#include <boost/function.hpp>

namespace atn {

// Grid of keys with a cursor and a text buffer. The only instance is <wchar_t, 0>, sizeof 0x24B4 (member of
// MP::SoftKeyboard at +0xF8), constructor 0x800C62B4, primary vtable 0x807794D8. The second
// template argument is not used.
// Member names without a source in their comment are descriptive.
template <typename T, int N>
class SoftKeyboardBase {
public:
    // sizeof 0x1C, constructor 0x80503AB0.
    struct Key {
        Key() : mEnabled(0) {}

        bool IsInside(const Vector2& position) const;  // 0x800C79DC, name descriptive: is the pointer on it

        int mEnabled;  // +0x00: set by SetKey
        T mCode;       // +0x04: the character, 0 if the place is empty
        Vector2 mMin;  // +0x08: area for the pointer (SoftKeyboardBase<wchar_t, 0>::Key::IsInside)
        Vector2 mMax;  // +0x10
        int mUnk18;    // +0x18, never used
    };

    // The bound functions are in the type information of the functors (0x8075AAA8). Rows, columns and keys before and
    // after the cursor has moved.
    typedef boost::function<void(int, int, const Key&, int, int, const Key&)> MoveCallback;
    typedef boost::function<void(int, int, const Key&)> KeyCallback;
    typedef boost::function<void()> Callback;
    // The last argument is true for the key under the cursor.
    typedef boost::function<void(int, int, const Key&, int)> DrawCallback;

    SoftKeyboardBase();
    virtual ~SoftKeyboardBase();  // slot 0, 0x800C63D8
    virtual void Execute();       // slot 1, 0x800C65F0, name descriptive
    virtual void Draw();          // slot 2, 0x800C6CD4, name descriptive

    // Inlined in MP::D2AMpMenu::SetState and EndPrevState; the names are descriptive.
    void SetText(const T* text) { mText = text; }
    const T* GetText() const { return mText.c_str(); }
    const static_string<0x400, T>& GetString() const { return mText; }  // copied in 0x80504C04 and 0x80505974

    // Weak at 0x80503ABC and 0x80503B08; the names are descriptive.
    void SetKey(int row, int column, const Key& key) {
        mKeys[row][column] = key;
        mKeys[row][column].mEnabled = 1;
    }
    void SetMaxLength(int length) { mMaxLength = length; }
    const Key* GetCursorKey() const { return mCursorKey; }  // inlined in MP::SoftKeyboard::OnDraw

    // Weak from 0x80503B10 on. Each one returns the function that was set before; the names are descriptive.
    MoveCallback SetOnMove(MoveCallback callback) {
        MoveCallback old = mOnMove;
        mOnMove = callback;
        return old;
    }
    KeyCallback SetOnPress(KeyCallback callback) {
        KeyCallback old = mOnPress;
        mOnPress = callback;
        return old;
    }
    KeyCallback SetOnRelease(KeyCallback callback) {
        KeyCallback old = mOnRelease;
        mOnRelease = callback;
        return old;
    }
    Callback SetOnFinish(Callback callback) {
        Callback old = mOnFinish;
        mOnFinish = callback;
        return old;
    }
    Callback SetOnDelete(Callback callback) {
        Callback old = mOnDelete;
        mOnDelete = callback;
        return old;
    }
    Callback SetOnCancel(Callback callback) {
        Callback old = mOnCancel;
        mOnCancel = callback;
        return old;
    }
    DrawCallback SetOnDraw(DrawCallback callback) {
        DrawCallback old = mOnDraw;
        mOnDraw = callback;
        return old;
    }

    void AddChar(T code);      // 0x800C6E60, name descriptive: adds a character to the text
    void DeleteChar();         // 0x800C6ED8, name descriptive: deletes the last character

    // Buttons of the controller that were pressed in this frame.
    bool IsUp() const;         // 0x800C6F28, name descriptive
    bool IsDown() const;       // 0x800C6FB4, name descriptive
    bool IsLeft() const;       // 0x800C7040, name descriptive: left, to the previous column
    bool IsRight() const;      // 0x800C70CC, name descriptive: right, to the next column
    bool IsDecide() const;     // 0x800C7158, name descriptive
    bool IsDecideReleased() const;  // 0x800C71D0, name descriptive: the same button was let go
    bool IsFinish() const;     // 0x800C7248, name descriptive: the plus button was let go
    bool IsDelete() const;     // 0x800C72C0, name descriptive
    bool IsCancel() const;     // 0x800C7338, name descriptive

    // 0x800C73B0, name descriptive: starts it and puts the cursor on the first key
    void Start();
    void End();                                              // 0x800C755C, name descriptive
    void SetCursor(int row, int column);                     // 0x800C7568, name descriptive: moves the cursor

private:
    static_string<0x400, T> mText;  // +0x0004
    Key mKeys[8][32];           // +0x0804
    int mUsePad;                // +0x2404: 1, the pad can be used
    int mUsePointer;            // +0x2408: 1, the cursor follows the pointer
    int mUseKeyboard;           // +0x240C: 1, the cursor follows the keys that are pressed (atn::IsKeyPressed)
    int mUnk2410;               // +0x2410: 0, only set by the constructor
    int mActive;                // +0x2414: 0, Execute does nothing until it is set
    int mCursorRow;             // +0x2418: -1
    int mCursorColumn;          // +0x241C: -1
    int mMaxLength;             // +0x2420: 0x400, set by SoftKeyboardBase<wchar_t, 0>::SetMaxLength
    Key* mCursorKey;            // +0x2424: key under the cursor, null before the first Execute
    MoveCallback mOnMove;       // +0x2428: set by SoftKeyboardBase<wchar_t, 0>::SetOnMove
    KeyCallback mOnPress;       // +0x243C: set by SoftKeyboardBase<wchar_t, 0>::SetOnPress
    KeyCallback mOnRelease;     // +0x2450: set by SoftKeyboardBase<wchar_t, 0>::SetOnRelease
    Callback mOnFinish;         // +0x2464: set by SoftKeyboardBase<wchar_t, 0>::SetOnFinish
    Callback mOnDelete;         // +0x2478: set by 0x805043C0, otherwise 0x800C6ED8 is called
    Callback mOnCancel;         // +0x248C: set by SoftKeyboardBase<wchar_t, 0>::SetOnCancel
    DrawCallback mOnDraw;       // +0x24A0: set by SoftKeyboardBase<wchar_t, 0>::SetOnDraw
};

}  // namespace atn

#endif  // ATN_SOFTKEYBOARDBASE_H
