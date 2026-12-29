#include <nw4hbm/ut.h>

namespace nw4hbm {
namespace ut {

bool IsValidBinaryFile(const BinaryFileHeader* pHeader, u32 signature,
                       u16 version, u16 minBlocks) {
    if (pHeader->signature != signature) {
        return false;
    }

    // The fields convert from big endian, so this is the order of the file
    if (pHeader->byteOrder != NW4R_BYTEORDER_BIG) {
        return false;
    }

    if (pHeader->version != version) {
        return false;
    }

    if (pHeader->fileSize <
        sizeof(BinaryFileHeader) + (minBlocks * sizeof(BinaryBlockHeader))) {
        return false;
    }

    if (pHeader->dataBlocks < minBlocks) {
        return false;
    }

    return true;
}

} // namespace ut
} // namespace nw4hbm
