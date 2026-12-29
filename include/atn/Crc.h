#pragma once
#ifndef ATN_CRC_H
#define ATN_CRC_H

namespace atn {

// 0x800DC6B4, name from LastWorld_tools.rso. Names inside many game files are stored as this value.
unsigned int crc32(const char* text);

}  // namespace atn

// CRC-32 with polynomial 0x04C11DB7, most significant bit first, with a final inversion. All 939 callers pass 0 as the
// second argument, which is not read.
extern "C" unsigned int CalcCrc32(const char* text, int unused);  // 0x800DC880, name descriptive

// The checksum of crc32 for data that is no text.
extern "C" unsigned int CalcCrc32Data(const char* data, unsigned int size);  // 0x800DC500, name descriptive

#endif  // ATN_CRC_H
