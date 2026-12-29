#pragma once
#ifndef ATN_LINEBREAK_H
#define ATN_LINEBREAK_H

// Where a line of a text may end. The name of the file is descriptive.

// Can a line that begins at start end in front of the character at text?
bool CanBreakLine(const wchar_t* text, const wchar_t* start);  // 0x800DF22C, name descriptive
// Start of the next line, null at the end of the text.
const wchar_t* FindNextLine(const wchar_t* text);  // 0x800DFADC, name descriptive

#endif  // ATN_LINEBREAK_H
