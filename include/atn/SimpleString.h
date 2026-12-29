#pragma once
#ifndef ATN_SIMPLESTRING_H
#define ATN_SIMPLESTRING_H

#include <string.h>

#include "MemoryTag.h"

namespace atn {

// Owns a copy of a text, a null pointer stands for the empty one. sizeof 4. The names of the class, of c_str and of
// sNullString are in LastWorld_tools.rso, the number is always 0; the other names are descriptive.
template <typename C, int N>
class SimpleStringBase {
public:
    SimpleStringBase() : mText(0) {}
    ~SimpleStringBase() { Clear(); }

    const C* c_str() const {
        static C sNullString[1];  // 0x8087EF00
        return mText != 0 ? mText : sNullString;
    }

    void Set(const C* text, int length) {
        if (text != 0 && length != 0) {
            C* copy = new (MEMORY_TAG_1, "", "", 0) C[length + 1];
            memcpy(copy, text, length * sizeof(C));
            copy[length] = 0;
            Clear();
            mText = copy;
        } else {
            Clear();
        }
    }
    void Set(const C* text) { Set(text, text != 0 ? GetLength(text) : 0); }
    SimpleStringBase& operator=(const SimpleStringBase& other) {
        Set(other.c_str());
        return *this;
    }

    void Clear() {
        if (mText != 0) {
            delete[] mText;
            mText = 0;
        }
    }

private:
    // Inlined in Material::SetTextureNames, a level of its own for strlen.
    static int GetLength(const C* text) { return strlen(text); }

    C* mText;  // +0x00
};

}  // namespace atn

#endif  // ATN_SIMPLESTRING_H
