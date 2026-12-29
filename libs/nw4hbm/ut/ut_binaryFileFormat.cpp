// All hosts of the port are little-endian. types_nw4hbm.h does not know that, and
// this is the only file that uses its NW4R_BYTEORDER_NATIVE.
#if defined(TARGET_PC) && !defined(NW4R_LITTLE_ENDIAN)
#define NW4R_LITTLE_ENDIAN
#endif

#include <nw4hbm/ut.h>

namespace nw4hbm {
namespace ut {

bool IsValidBinaryFile(const BinaryFileHeader* pHeader, u32 signature,
                       u16 version, u16 minBlocks) {
    if (pHeader->signature != signature) {
        return false;
    }

    if (pHeader->byteOrder != NW4R_BYTEORDER_NATIVE) {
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
