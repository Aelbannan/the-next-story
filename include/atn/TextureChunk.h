#ifndef ATN_TEXTURECHUNK_H
#define ATN_TEXTURECHUNK_H

#include "atn/ChunkFile.h"

#include <revolution/GX.h>

namespace atn {

// Content of a texture file. The names are descriptive.
struct TextureChunk {
    ChunkHeader mHeader;  // +0x00
    GXTexFmt mFormat;     // +0x10
    int mWidth;           // +0x14
    int mHeight;          // +0x18
    int mMipLevelNum;     // +0x1C
    unsigned char* mUnk20;  // +0x20, an empty text behind the header, never read
    unsigned char* mImage;  // +0x24
};

} // namespace atn

#endif // ATN_TEXTURECHUNK_H
