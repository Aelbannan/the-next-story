#include "atn/SoftKeyboardBase.h"

#include "atn/Keyboard.h"
#include "atn/Pad.h"
#include "atn/WiiPad.h"

#include <wchar.h>

namespace atn {

// Was this key of the USB keyboard pressed in this frame.
bool IsKeyPressed(wchar_t code) {  // 0x800C6128, name descriptive
    Keyboard* keyboard = Keyboard::Order();
    return keyboard != 0 ? keyboard->Press(Keyboard::PORT_0, code) : false;
}

// Place of the pointer, outside of all keys if there is none.
Vector2 GetPointerPosition() {  // 0x800C6190, name descriptive
    WiiPad* pad = WiiPad::GetInstance();
    if (pad != 0 && pad->mPointerEnabled != 0) {
        return pad->GetPointer(0);
    }
    return Vector2(-1.0f, -1.0f);
}

// Removed by the linker. Reconstructed from the weak test and destructor of boost::function<void()> (0x800C61C0 and
// 0x800C622C) before the constructor, as the keyboard calls its functions; the name and body are not proven.
void CallCallback(const boost::function<void()>& function) {
    if (function) {
        boost::function<void()> callback(function);  // the function may be replaced while it runs
        callback();
    }
}

template <typename T, int N>
SoftKeyboardBase<T, N>::SoftKeyboardBase()
    : mUsePad(1), mUsePointer(1), mUseKeyboard(1), mUnk2410(0), mActive(0), mCursorRow(-1), mCursorColumn(-1),
      mMaxLength(0x400), mCursorKey(0) {}

template <typename T, int N>
SoftKeyboardBase<T, N>::~SoftKeyboardBase() {}

template <typename T, int N>
void SoftKeyboardBase<T, N>::Execute() {
    if (mActive == 0) {
        return;
    }

    // The cursor skips empty places and the other parts of a large key.
    if (IsUp()) {
        T code = mKeys[mCursorRow][mCursorColumn].mCode;
        int row = mCursorRow;
        do {
            mCursorRow--;
            if (mCursorRow < 0) {
                mCursorRow = 7;
            }
            if (mCursorRow == row) {
                break;
            }
        } while (mKeys[mCursorRow][mCursorColumn].mEnabled == 0 || mKeys[mCursorRow][mCursorColumn].mCode == 0 ||
                 code == mKeys[mCursorRow][mCursorColumn].mCode);
        if (mOnMove) {
            mOnMove(row, mCursorColumn, mKeys[row][mCursorColumn], mCursorRow, mCursorColumn,
                    mKeys[mCursorRow][mCursorColumn]);
        }
    }
    if (IsDown()) {
        T code = mKeys[mCursorRow][mCursorColumn].mCode;
        int row = mCursorRow;
        do {
            mCursorRow++;
            if (mCursorRow >= 8) {
                mCursorRow = 0;
            }
            if (mCursorRow == row) {
                break;
            }
        } while (mKeys[mCursorRow][mCursorColumn].mEnabled == 0 || mKeys[mCursorRow][mCursorColumn].mCode == 0 ||
                 code == mKeys[mCursorRow][mCursorColumn].mCode);
        if (mOnMove) {
            mOnMove(row, mCursorColumn, mKeys[row][mCursorColumn], mCursorRow, mCursorColumn,
                    mKeys[mCursorRow][mCursorColumn]);
        }
    }
    if (IsLeft()) {
        T code = mKeys[mCursorRow][mCursorColumn].mCode;
        int column = mCursorColumn;
        do {
            mCursorColumn--;
            if (mCursorColumn < 0) {
                mCursorColumn = 31;
            }
            if (mCursorColumn == column) {
                break;
            }
        } while (mKeys[mCursorRow][mCursorColumn].mEnabled == 0 || mKeys[mCursorRow][mCursorColumn].mCode == 0 ||
                 code == mKeys[mCursorRow][mCursorColumn].mCode);
        if (mOnMove) {
            mOnMove(mCursorRow, column, mKeys[mCursorRow][column], mCursorRow, mCursorColumn,
                    mKeys[mCursorRow][mCursorColumn]);
        }
    }
    if (IsRight()) {
        T code = mKeys[mCursorRow][mCursorColumn].mCode;
        int column = mCursorColumn;
        do {
            mCursorColumn++;
            if (mCursorColumn >= 32) {
                mCursorColumn = 0;
            }
            if (mCursorColumn == column) {
                break;
            }
        } while (mKeys[mCursorRow][mCursorColumn].mEnabled == 0 || mKeys[mCursorRow][mCursorColumn].mCode == 0 ||
                 code == mKeys[mCursorRow][mCursorColumn].mCode);
        if (mOnMove) {
            mOnMove(mCursorRow, column, mKeys[mCursorRow][column], mCursorRow, mCursorColumn,
                    mKeys[mCursorRow][mCursorColumn]);
        }
    }

    if (mUseKeyboard != 0) {
        bool isFound = false;
        for (int row = 0; row < 8; row++) {
            for (int column = 0; column < 32; column++) {
                Key* key = &mKeys[row][column];
                if (key->mEnabled != 0 && key->mCode != 0 && IsKeyPressed(key->mCode)) {
                    if (mOnMove) {
                        mOnMove(mCursorRow, mCursorColumn, mKeys[mCursorRow][mCursorColumn], row, column, *key);
                    }
                    mCursorRow = row;
                    mCursorColumn = column;
                    isFound = true;
                }
            }
            if (isFound) {
                break;
            }
        }
    }

    if (mUsePointer != 0) {
        bool isFound = false;
        Vector2 position = GetPointerPosition();
        for (int row = 0; row < 8; row++) {
            for (int column = 0; column < 32; column++) {
                Key* key = &mKeys[row][column];
                if (key->mEnabled != 0 && key->mCode != 0 && key->IsInside(position)) {
                    if (mCursorRow != row || mCursorColumn != column) {
                        if (mOnMove) {
                            mOnMove(mCursorRow, mCursorColumn, mKeys[mCursorRow][mCursorColumn], row, column,
                                    mKeys[row][column]);
                        }
                        mCursorRow = row;
                        mCursorColumn = column;
                    }
                    isFound = true;
                    break;
                }
            }
            if (isFound) {
                break;
            }
        }
    }

    if (IsDecide()) {
        T code = mKeys[mCursorRow][mCursorColumn].mCode;
        if (mOnPress) {
            mOnPress(mCursorRow, mCursorColumn, mKeys[mCursorRow][mCursorColumn]);
        } else {
            AddChar(code);
        }
    } else if (IsDecideReleased()) {
        if (mOnRelease) {
            mOnRelease(mCursorRow, mCursorColumn, mKeys[mCursorRow][mCursorColumn]);
        }
    } else if (IsFinish()) {
        if (mOnFinish) {
            mOnFinish();
        }
    } else if (IsDelete()) {
        if (mOnDelete) {
            mOnDelete();
        } else {
            DeleteChar();
        }
    } else if (IsCancel()) {
        if (mOnCancel) {
            mOnCancel();
        }
    }
    mCursorKey = &mKeys[mCursorRow][mCursorColumn];
}

template <typename T, int N>
void SoftKeyboardBase<T, N>::Draw() {
    if (mOnDraw.empty()) {
        return;
    }
    for (int row = 0; row < 8; row++) {
        for (int column = 0; column < 32; column++) {
            Key* key = &mKeys[row][column];
            if (key->mEnabled != 0 && key->mCode != 0) {
                mOnDraw(row, column, *key, mCursorKey == key);
            }
        }
    }
}

template <typename T, int N>
void SoftKeyboardBase<T, N>::AddChar(T code) {
    if (wcslen(mText.c_str()) < mMaxLength - 1 && wcslen(mText.c_str()) < 0x400 - 2) {
        T* end = &mText[wcslen(mText.c_str())];
        end[0] = code;
        end[1] = 0;
    }
}

template <typename T, int N>
void SoftKeyboardBase<T, N>::DeleteChar() {
    if (wcslen(mText.c_str()) != 0) {
        T* end = &mText[wcslen(mText.c_str())];
        end[-1] = 0;
    }
}

template <typename T, int N>
bool SoftKeyboardBase<T, N>::IsUp() const {
    bool result = mUsePad != 0;
    if (result) {
        result = Pad::IsRepeat(Pad::KEY_UP);
        if (!result) {
            result = Pad::IsRepeat(Pad::KEY_STICK_UP);
        }
    }
    return result;
}

template <typename T, int N>
bool SoftKeyboardBase<T, N>::IsDown() const {
    bool result = mUsePad != 0;
    if (result) {
        result = Pad::IsRepeat(Pad::KEY_DOWN);
        if (!result) {
            result = Pad::IsRepeat(Pad::KEY_STICK_DOWN);
        }
    }
    return result;
}

template <typename T, int N>
bool SoftKeyboardBase<T, N>::IsLeft() const {
    bool result = mUsePad != 0;
    if (result) {
        result = Pad::IsRepeat(Pad::KEY_LEFT);
        if (!result) {
            result = Pad::IsRepeat(Pad::KEY_STICK_LEFT);
        }
    }
    return result;
}

template <typename T, int N>
bool SoftKeyboardBase<T, N>::IsRight() const {
    bool result = mUsePad != 0;
    if (result) {
        result = Pad::IsRepeat(Pad::KEY_RIGHT);
        if (!result) {
            result = Pad::IsRepeat(Pad::KEY_STICK_RIGHT);
        }
    }
    return result;
}

template <typename T, int N>
bool SoftKeyboardBase<T, N>::IsDecide() const {
    bool result = mUsePad != 0;
    if (!result) {
        result = mUsePointer != 0;
    }
    if (result) {
        result = Pad::IsPress(Pad::KEY_A);
    }
    return result;
}

template <typename T, int N>
bool SoftKeyboardBase<T, N>::IsDecideReleased() const {
    bool result = mUsePad != 0;
    if (!result) {
        result = mUsePointer != 0;
    }
    if (result) {
        result = Pad::IsRelease(Pad::KEY_A);
    }
    return result;
}

template <typename T, int N>
bool SoftKeyboardBase<T, N>::IsFinish() const {
    bool result = mUsePad != 0;
    if (!result) {
        result = mUsePointer != 0;
    }
    if (result) {
        result = Pad::IsRelease(Pad::KEY_PLUS_2);
    }
    return result;
}

template <typename T, int N>
bool SoftKeyboardBase<T, N>::IsDelete() const {
    bool result = mUsePad != 0;
    if (!result) {
        result = mUsePointer != 0;
    }
    if (result) {
        result = Pad::IsPress(Pad::KEY_MINUS_2);
    }
    return result;
}

template <typename T, int N>
bool SoftKeyboardBase<T, N>::IsCancel() const {
    bool result = mUsePad != 0;
    if (!result) {
        result = mUsePointer != 0;
    }
    if (result) {
        result = Pad::IsPress(Pad::KEY_B);
    }
    return result;
}

template <typename T, int N>
void SoftKeyboardBase<T, N>::Start() {
    mActive = 1;
    if (mCursorRow >= 0 && mCursorColumn >= 0) {
        return;
    }
    for (int row = 0; row < 8; row++) {
        for (int column = 0; column < 32; column++) {
            Key* key = &mKeys[row][column];
            if (key->mEnabled != 0 && key->mCode != 0) {
                mCursorRow = row;
                mCursorColumn = column;
                break;
            }
        }
        if (mCursorRow >= 0 && mCursorColumn >= 0) {
            break;
        }
    }
}

template <typename T, int N>
void SoftKeyboardBase<T, N>::End() {
    mActive = 0;
}

template <typename T, int N>
void SoftKeyboardBase<T, N>::SetCursor(int row, int column) {
    if (row >= 0 && row < 8 && column >= 0 && column < 32 && mKeys[row][column].mEnabled != 0) {
        int oldRow = mCursorRow;
        int oldColumn = mCursorColumn;
        mCursorRow = row;
        mCursorColumn = column;
        if (mOnMove) {
            mOnMove(oldRow, oldColumn, mKeys[oldRow][oldColumn], mCursorRow, mCursorColumn,
                    mKeys[mCursorRow][mCursorColumn]);
        }
    }
}

template <typename T, int N>
bool SoftKeyboardBase<T, N>::Key::IsInside(const Vector2& position) const {
    return mMin.x <= position.x && position.x < mMax.x && mMin.y <= position.y && position.y < mMax.y;
}

template class SoftKeyboardBase<wchar_t, 0>;

}  // namespace atn
