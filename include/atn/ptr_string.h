#pragma once
#ifndef ATN_PTR_STRING_H
#define ATN_PTR_STRING_H

#include <macros.h>

#include "std/basic_string.h"

namespace atn {

// Refers to a text that something else owns. The name is in the typeinfo of the vtables 0x80782FF0
// (wchar_t) and 0x807835B8 (char); the number is always 0.
template <typename C, int N>
class ptr_string_base {
public:
    ptr_string_base() : mText(0) {}   // 0x8020C4B0, 0x8021FB40
    ptr_string_base(const C* text) : mText(text) {}  // inlined in MP::SoftKeyboard::OnPress
    virtual ~ptr_string_base() {}     // 0x8020C07C, 0x8021FB58

    // Inlined in MP::PlayMessageTable::Parse: a copy never has a null pointer.
    ptr_string_base& operator=(const ptr_string_base& other) {
        mText = other.c_str();
        return *this;
    }

    // Two static helpers inlined in LogMessageTask::AddMessage; the names are descriptive.
    static const C* SafeText(const C* text) { return text != 0 ? text : &nullChar_; }
    static bool Equals(const C* a, const C* b) {
        typedef std::char_traits<C> Traits;
        return Traits::compare(SafeText(a), b, MAX(Traits::length(SafeText(a)), Traits::length(b))) == 0;
    }

    bool operator==(const C* text) const { return Equals(mText, text); }  // inlined in LogMessageTask::AddMessage

    const C* c_str() const { return GetText() != 0 ? GetText() : &nullChar_; }  // inlined in 0x8021FD7C and 0x8021BE98

    C operator[](unsigned int index) const { return mText[index]; }  // inlined in MP::SoftKeyboard::OnPress

    const C* GetText() const { return mText; }  // may be null; the name is descriptive

    const C* mText;  // +0x04

private:
    // The value stands here: the constant comes before those of BattleTask.cpp.
    static const C nullChar_ = 0;  // <wchar_t, 0>: 0x808813D0; the name is in LastWorld_tools.rso
};

template <typename C, int N>
const C ptr_string_base<C, N>::nullChar_;

}  // namespace atn

#endif  // ATN_PTR_STRING_H
