#ifndef NW4R_UT_BINARY_FILE_FORMAT_H
#define NW4R_UT_BINARY_FILE_FORMAT_H
#include <nw4r/types_nw4r.h>

#include <nw4r/ut/ut_ResEndian.h>

namespace nw4r {
namespace ut {

struct BinaryBlockHeader {
    be_u32 kind; // at 0x0
    be_u32 size; // at 0x4
};

struct BinaryFileHeader {
    be_u32 signature;  // at 0x0
    be_u16 byteOrder;  // at 0x4
    be_u16 version;    // at 0x6
    be_u32 fileSize;   // at 0x8
    be_u16 headerSize; // at 0xC
    be_u16 dataBlocks; // at 0xE
};

bool IsValidBinaryFile(const BinaryFileHeader* pHeader, u32 signature,
                       u16 version, u16 minBlocks);
bool IsReverseEndianBinaryFile(const BinaryFileHeader* pHeader);
BinaryBlockHeader* GetNextBinaryBlockHeader(BinaryFileHeader* pHeader,
                                            BinaryBlockHeader* pBlockHeader);

} // namespace ut
} // namespace nw4r

#endif
