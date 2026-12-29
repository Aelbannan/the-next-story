#include "atn/LineBreak.h"

// Line breaking for texts in all languages. The functions follow the WordWrap sample of Microsoft.

namespace {

// A character with a rule. The names of the struct and its members are descriptive.
struct BreakChar {
    wchar_t mChar;
    bool mNotAtStart;  // cannot be the first of a line
    bool mNotAtEnd;    // cannot be the last of a line
};

const BreakChar s_BreakChars[] = {
    {0x0021, true, false},
    {0x0024, false, true},
    {0x0025, true, false},
    {0x0027, true, true},
    {0x0028, false, true},
    {0x0029, true, false},
    {0x002E, true, true},
    {0x002F, true, true},
    {0x003A, true, false},
    {0x003B, true, false},
    {0x003F, true, false},
    {0x005B, false, true},
    {0x005C, false, true},
    {0x005D, true, false},
    {0x007B, false, true},
    {0x007D, true, false},
    {0x00A2, true, false},
    {0x00A3, false, true},
    {0x00A5, false, true},
    {0x00A7, false, true},
    {0x00A8, true, false},
    {0x00A9, true, false},
    {0x00AE, true, false},
    {0x00B0, true, false},
    {0x00B7, true, false},
    {0x02C7, true, false},
    {0x02C9, true, false},
    {0x2013, true, false},
    {0x2014, true, false},
    {0x2015, true, false},
    {0x2016, true, false},
    {0x2018, false, true},
    {0x2019, true, false},
    {0x201C, false, true},
    {0x201D, true, false},
    {0x2025, true, false},
    {0x2026, true, false},
    {0x2027, true, false},
    {0x2032, true, false},
    {0x2033, true, false},
    {0x2035, false, true},
    {0x2103, true, false},
    {0x2122, true, false},
    {0x2236, true, false},
    {0x2574, true, false},
    {0x266F, false, true},
    {0x3001, true, false},
    {0x3002, true, false},
    // BUG: the next two are in the wrong order, so that the binary search does not find 0x3003.
    {0x3005, true, false},
    {0x3003, true, false},
    {0x3008, false, true},
    {0x3009, true, false},
    {0x300A, false, true},
    {0x300B, true, false},
    {0x300C, false, true},
    {0x300D, true, false},
    {0x300E, false, true},
    {0x300F, true, false},
    {0x3010, false, true},
    {0x3011, true, false},
    {0x3012, false, true},
    {0x3014, false, true},
    {0x3015, true, false},
    {0x3016, false, true},
    {0x3017, true, false},
    {0x301D, false, true},
    {0x301E, true, false},
    {0x301F, true, false},
    {0x3041, true, false},
    {0x3043, true, false},
    {0x3045, true, false},
    {0x3047, true, false},
    {0x3049, true, false},
    {0x3063, true, false},
    {0x3083, true, false},
    {0x3085, true, false},
    {0x3087, true, false},
    {0x308E, true, false},
    {0x3099, true, false},
    {0x309A, true, false},
    {0x309B, true, false},
    {0x309C, true, false},
    {0x309D, true, false},
    {0x309E, true, false},
    {0x30A1, true, false},
    {0x30A3, true, false},
    {0x30A5, true, false},
    {0x30A7, true, false},
    {0x30A9, true, false},
    {0x30C3, true, false},
    {0x30E3, true, false},
    {0x30E5, true, false},
    {0x30E7, true, false},
    {0x30EE, true, false},
    {0x30F5, true, false},
    {0x30F6, true, false},
    {0x30FB, true, false},
    {0x30FC, true, false},
    {0x30FD, true, false},
    {0x30FE, true, false},
    {0xFE50, true, false},
    {0xFE51, true, false},
    {0xFE52, true, false},
    {0xFE54, true, false},
    {0xFE55, true, false},
    {0xFE56, true, false},
    {0xFE57, true, false},
    {0xFE59, false, true},
    {0xFE5A, true, false},
    {0xFE5B, false, true},
    {0xFE5C, true, false},
    {0xFE5D, false, true},
    {0xFE5E, true, false},
    {0xFF01, true, false},
    {0xFF02, true, false},
    {0xFF04, false, true},
    {0xFF05, true, false},
    {0xFF07, true, false},
    {0xFF08, false, true},
    {0xFF09, true, false},
    {0xFF0C, true, false},
    {0xFF0E, true, false},
    {0xFF1A, true, false},
    {0xFF1B, true, false},
    {0xFF1F, true, false},
    {0xFF20, false, true},
    {0xFF3B, false, true},
    {0xFF3D, true, false},
    {0xFF40, true, false},
    {0xFF5B, false, true},
    {0xFF5C, true, false},
    {0xFF5D, true, false},
    {0xFF5E, true, false},
    {0xFFE0, true, true},
    {0xFFE1, false, true},
    {0xFFE5, false, true},
    {0xFFE6, false, true},
    {0x0000, false, false},
};

bool IsWhiteSpace(wchar_t c) {
    return c == L'\t' || c == L'\r' || c == L' ' || c == 0x3000;
}

// Hangul, the other characters of the Far East and their wide forms.
bool IsEastAsianChar(wchar_t c) {
    return (0x1100 <= c && c <= 0x11FF) || (0x3000 <= c && c <= 0xD7AF) || (0xF900 <= c && c <= 0xFAFF) ||
           (0xFF00 <= c && c <= 0xFFDC);
}

const BreakChar* FindBreakChar(wchar_t c) {
    int first = 0;
    int last = sizeof(s_BreakChars) / sizeof(s_BreakChars[0]) - 1;
    while (first <= last) {
        int middle = first + (last - first) / 2;
        if (c == s_BreakChars[middle].mChar) {
            return &s_BreakChars[middle];
        }
        if (c < s_BreakChars[middle].mChar) {
            last = middle - 1;
        }
        if (c >= s_BreakChars[middle].mChar) {
            first = middle + 1;
        }
    }
    return 0;
}

bool IsNotAtStart(wchar_t c) {
    const BreakChar* breakChar = FindBreakChar(c);
    if (breakChar != 0) {
        return breakChar->mNotAtStart;
    }
    return false;
}

bool IsNotAtEnd(wchar_t c) {
    const BreakChar* breakChar = FindBreakChar(c);
    if (breakChar != 0) {
        return breakChar->mNotAtEnd;
    }
    return false;
}

}  // namespace

// Can a line that begins at start end in front of the character at text?
bool CanBreakLine(const wchar_t* text, const wchar_t* start) {
    if (text == start) {
        return false;
    }
    if (IsWhiteSpace(text[0]) && IsNotAtStart(text[1])) {
        return false;
    }
    if (text - start > 1) {
        if (IsWhiteSpace(text[-2]) && text[-1] == L'"' && !IsWhiteSpace(text[0])) {
            return false;
        }
    }
    if (!IsWhiteSpace(text[-1]) && text[0] == L'"' && IsWhiteSpace(text[1])) {
        return false;
    }
    // The game computes this twice and does not use the first result.
    bool canBreak =
        (IsWhiteSpace(text[0]) || IsEastAsianChar(text[0]) || IsEastAsianChar(text[-1]) || text[-1] == L'-') &&
        !IsNotAtStart(text[0]) && !IsNotAtEnd(text[-1]);
    return (IsWhiteSpace(text[0]) || IsEastAsianChar(text[0]) || IsEastAsianChar(text[-1]) || text[-1] == L'-') &&
           !IsNotAtStart(text[0]) && !IsNotAtEnd(text[-1]);
}

// Start of the next line, null at the end of the text.
const wchar_t* FindNextLine(const wchar_t* text) {
    while (IsWhiteSpace(*text)) {
        text++;
    }
    if (text != 0 && *text == L'\n') {
        text++;
    }
    if (*text == 0) {
        return 0;
    }
    return text;
}
