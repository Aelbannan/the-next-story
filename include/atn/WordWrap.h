#pragma once
#ifndef ATN_WORDWRAP_H
#define ATN_WORDWRAP_H

#include "std/basic_string.h"
#include "std/vector.h"

namespace atn {

// Width of a character that is not in the font, for example an icon; negative if the font has it. The text continues
// behind the character and may be moved on (0x801F1418).
typedef float (*WordWrapWidthCallback)(wchar_t c, const wchar_t** text, float size);

}  // namespace atn

// Text broken into lines that are not wider than the given width. size and lang are those of Font::GetFontSizeUnicode.
// With oneCharacter a line ends where it is full, not at the last place in it where it may end. It takes one character
// more if it cannot end there.
std::wstring WrapText(const wchar_t* text, float width, float size, bool proportional, int lang, float spacing,
                      atn::WordWrapWidthCallback callback, bool oneCharacter);  // 0x800DFB40, name descriptive
// The same with one string for each line.
// 0x800E0000, name descriptive
void WrapTextLines(std::vector<std::wstring>& lines, const wchar_t* text, float width, float size,
                            bool proportional, int lang, float spacing, atn::WordWrapWidthCallback callback);

#endif  // ATN_WORDWRAP_H
