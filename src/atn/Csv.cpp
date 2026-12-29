#include "atn/Csv.h"

// The members of CsvBase that are not in the header, for the five kinds of file. All of them are strong symbols, and
// <c,124,13,34> has no NextLine in the game, so they are instantiated here one by one.
namespace atn {

// Is this the first byte of a Shift-JIS character of two bytes (0x80 to 0x9F). The name is descriptive.
static inline bool IsLeadByte(char c) {
    return (unsigned char)(c + 0x80) <= 0x1F;
}

static inline bool IsLeadByte(wchar_t) {
    return false;
}

// Is the character in the string. The name is descriptive.
template <typename T>
static inline bool Contains(const T* str, T c) {
    for (int i = 0; str[i] != 0; i++) {
        if (c == str[i]) {
            return true;
        }
    }
    return false;
}

template <typename T>
static inline void TrimLeft(T* cell, const T* trimStr) {
    int trim = 0;
    for (int i = 0; cell[i] != 0; i++) {
        if (!Contains(trimStr, cell[i])) {
            break;
        }
        trim++;
    }
    if (trim > 0) {
        int i;
        for (i = 0; cell[trim + i] != 0; i++) {
            cell[i] = cell[trim + i];
        }
        cell[i] = 0;
    }
}

template <typename T, T Separator, T CarriageReturn, T Quote>
T* CsvBase<T, Separator, CarriageReturn, Quote>::GetNextCell() {
    memset(mCell, 0, sizeof(mCell));
    int quoted = 0;
    int atEnd = 1;
    int length = 0;
    for (unsigned int i = mPosition; i < mLength; i++) {
        if (quoted) {
            if (mString[i] == Quote) {
                if (mString[i + 1] == Quote) {
                    mCell[length++] = mString[i];
                    i++;
                } else {
                    quoted = 0;
                }
            } else {
                mCell[length++] = mString[i];
                if (IsLeadByte(mString[i])) {
                    i++;
                    mCell[length++] = mString[i];
                }
            }
        } else if (mString[i] == Quote) {
            quoted = 1;
        } else if (mString[i] == Separator) {
            mPosition = i + 1;
            atEnd = 0;
            break;
        } else if (mString[i] == CarriageReturn) {
            mPosition = i;
            atEnd = 0;
            break;
        } else {
            mCell[length++] = mString[i];
            if (IsLeadByte(mString[i])) {
                i++;
                mCell[length++] = mString[i];
            }
        }
    }
    if (atEnd && length + mPosition >= mLength) {
        mPosition = mLength;
    }
    if (mTrimLeft != 0) {
        TrimLeft(mCell, mTrimStr);
    }
    return mCell;
}

template <typename T, T Separator, T CarriageReturn, T Quote>
int CsvBase<T, Separator, CarriageReturn, Quote>::NextLine() {
    int quoted = 0;
    for (; mPosition < mLength; mPosition++) {
        if (quoted) {
            if (mString[mPosition] == Quote) {
                if (mString[mPosition + 1] == Quote) {
                    mPosition++;
                } else {
                    quoted = 0;
                }
            } else if (IsLeadByte(mString[mPosition])) {
                mPosition++;
            }
        } else if (mString[mPosition] == Quote) {
            quoted = 1;
        } else if (mString[mPosition] == CarriageReturn) {
            mPosition += 2;
            return mPosition < mLength;
        } else if (IsLeadByte(mString[mPosition])) {
            mPosition++;
        }
    }
    return 0;
}

template <typename T, T Separator, T CarriageReturn, T Quote>
void CsvBase<T, Separator, CarriageReturn, Quote>::SetTrimStr(const T* str) {
    for (int i = 0;; i++) {
        mTrimStr[i] = str[i];
        if (str[i] == 0) {
            break;
        }
    }
}

template char* CsvBase<char, ',', '\r', '"'>::GetNextCell();
template int CsvBase<char, ',', '\r', '"'>::NextLine();
template void CsvBase<char, ',', '\r', '"'>::SetTrimStr(const char* str);

template wchar_t* CsvBase<wchar_t, ',', '\r', '"'>::GetNextCell();
template int CsvBase<wchar_t, ',', '\r', '"'>::NextLine();
template void CsvBase<wchar_t, ',', '\r', '"'>::SetTrimStr(const wchar_t* str);

template char* CsvBase<char, '\t', '\r', '"'>::GetNextCell();
template int CsvBase<char, '\t', '\r', '"'>::NextLine();
template void CsvBase<char, '\t', '\r', '"'>::SetTrimStr(const char* str);

template wchar_t* CsvBase<wchar_t, '\t', '\r', '"'>::GetNextCell();
template int CsvBase<wchar_t, '\t', '\r', '"'>::NextLine();
template void CsvBase<wchar_t, '\t', '\r', '"'>::SetTrimStr(const wchar_t* str);

template char* CsvBase<char, '|', '\r', '"'>::GetNextCell();
template void CsvBase<char, '|', '\r', '"'>::SetTrimStr(const char* str);

}  // namespace atn
