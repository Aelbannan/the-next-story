#ifndef NW4HBM_UT_BINARY_FILE_FORMAT_H
#define NW4HBM_UT_BINARY_FILE_FORMAT_H
#include <nw4hbm/types_nw4hbm.h>

#include <nw4hbm/ut/ut_ResEndian.h>

namespace nw4hbm {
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

static_assert(sizeof(BinaryBlockHeader) == 0x8);
static_assert(sizeof(BinaryFileHeader) == 0x10);

bool IsValidBinaryFile(const BinaryFileHeader* pHeader, u32 signature,
                       u16 version, u16 minBlocks);
bool IsReverseEndianBinaryFile(const BinaryFileHeader* pHeader);
BinaryBlockHeader* GetNextBinaryBlockHeader(BinaryFileHeader* pHeader,
                                            BinaryBlockHeader* pBlockHeader);

} // namespace ut
} // namespace nw4hbm

#endif
