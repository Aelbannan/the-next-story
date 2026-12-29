#include <nw4hbm/ut.h>

namespace nw4hbm {
namespace ut {

ResFont::ResFont() {}

ResFont::~ResFont() {}

bool ResFont::SetResource(void* pBuffer) {
    BinaryFileHeader* pHeader = static_cast<BinaryFileHeader*>(pBuffer);

    if (!IsManaging(NULL)) {
        return false;
    }

    if (pHeader->version == NW4R_VERSION(1, 4)) {
        if (!IsValidBinaryFile(pHeader, SIGNATURE, NW4R_VERSION(1, 4), 2)) {
            return false;
        }
    } else if (!IsValidBinaryFile(pHeader, SIGNATURE, NW4R_VERSION(1, 2), 2)) {
        return false;
    }

    FontInformation* pInfo = FindFontInformation(pHeader);
    if (pInfo == NULL) {
        return false;
    }

    SetResourceBuffer(pHeader, pInfo);
    InitReaderFunc(GetEncoding());
    return true;
}

// Retail replaces the offsets of the file by pointers here ('Rebuild') and
// marks the file as unpacked. ResFontBase works with the offsets instead, so
// the file stays as it is and there is only one kind of file.
FontInformation* ResFont::FindFontInformation(BinaryFileHeader* pHeader) {
    u8* pCur = reinterpret_cast<u8*>(pHeader) + pHeader->headerSize;
    FontInformation* pInfo = NULL;

    for (int i = 0; i < pHeader->dataBlocks; i++) {
        BinaryBlockHeader* pBlock = reinterpret_cast<BinaryBlockHeader*>(pCur);

        switch (pBlock->kind) {
        case SIGNATURE_FONTINFO: {
            pInfo = reinterpret_cast<FontInformation*>(pBlock + 1);
            break;
        }

        case SIGNATURE_TEXGLYPH:
        case SIGNATURE_CHARWIDTH:
        case SIGNATURE_CHARMAP:
        case SIGNATURE_GLGR: {
            break;
        }

        default: {
            return NULL;
        }
        }

        pCur += pBlock->size;
    }

    return pInfo;
}

} // namespace ut
} // namespace nw4hbm
