#ifndef ATN_TEXTURECHUNK_H
#define ATN_TEXTURECHUNK_H

#include "atn/ChunkFile.h"

#include <revolution/GX.h>

namespace atn {

// Content of a texture file. The names are descriptive.
struct TextureChunk {
    ChunkHeader mHeader;  // +0x00
    tns::BE<GXTexFmt> mFormat;     // +0x10
    tns::BE<int> mWidth;           // +0x14
    tns::BE<int> mHeight;          // +0x18
    tns::BE<int> mMipLevelNum;     // +0x1C
    tns::OffsetPtr<unsigned char> mUnk20;  // +0x20, an empty text behind the header, never read
    tns::OffsetPtr<unsigned char> mImage;  // +0x24
};

static_assert(sizeof(TextureChunk) == 0x28, "layout of the file");

} // namespace atn

#endif // ATN_TEXTURECHUNK_H
