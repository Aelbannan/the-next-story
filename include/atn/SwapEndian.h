#pragma once
#ifndef ATN_SWAPENDIAN_H
#define ATN_SWAPENDIAN_H

namespace atn {

// Turns the byte order of a number. The size of the type decides; the name is descriptive.
template <class T>
inline T SwapEndian(const T& value) {
    T result;
    if constexpr (sizeof(T) == 2) {
        const unsigned short& bits = *(const unsigned short*)&value;
        *(unsigned short*)&result = ((bits >> 8) & 0xFF) | ((bits << 8) & 0xFF00);
    } else if constexpr (sizeof(T) == 4) {
        const unsigned int& bits = *(const unsigned int*)&value;
        *(unsigned int*)&result = (bits >> 24) | ((bits >> 8) & 0xFF00) | ((bits << 8) & 0xFF0000) |
                                  ((bits << 24) & 0xFF000000);
    } else if constexpr (sizeof(T) == 8) {
        const unsigned long long& bits = *(const unsigned long long*)&value;
        *(unsigned long long*)&result = (bits >> 56) | (bits << 56) | ((bits >> 8) & 0xFF000000ULL) |
                                        ((bits << 8) & 0xFF00000000ULL) | ((bits >> 24) & 0xFF0000ULL) |
                                        ((bits << 24) & 0xFF0000000000ULL) | ((bits >> 40) & 0xFF00ULL) |
                                        ((bits << 40) & 0xFF000000000000ULL);
    } else {
        result = value;
    }
    return result;
}

// One line of the description of a structure whose byte order is turned; the last line has the type TYPE_END.
// sizeof 8. The names are descriptive.
struct SwapFormat {
    enum Type {
        TYPE_END = -1,
        TYPE_SKIP = 0,  // bytes that stay as they are
        TYPE_16 = 1,
        TYPE_32 = 2,
        TYPE_64 = 3,
        TYPE_STRUCT = 4  // described by mStruct
    };

    short mType;                // +0x00
    short mNum;                 // +0x02
    const SwapFormat* mStruct;  // +0x04
};

}  // namespace atn

// Turns the byte order of everything in a structure and returns the size of it.
int SwapStruct(char* data, const atn::SwapFormat* format);  // 0x802371BC, name descriptive

#endif  // ATN_SWAPENDIAN_H
