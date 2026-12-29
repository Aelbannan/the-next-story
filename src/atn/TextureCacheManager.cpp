#include "atn/TextureCacheManager4x128.h"
#include "atn/TextureCacheManager8x32.h"

namespace atn {

GXTexRegion* ITextureCacheManager::FindRegion(const GXTexObj* texture, GXTexMapID map) {
    GXTexFmt format = GXGetTexObjFmt(texture);
    int isMipMap = GXGetTexObjMipMap(texture);
    const u8* image = static_cast<const u8*>(GXGetTexObjData(texture));

    int index = -1;
    for (int i = 0; i < mNum; i++) {
        if (image == mImages[i]) {
            index = i;
            break;
        }
    }
    if (index == -1) {
        index = map % mNum;
        mImages[index] = image;
    }

    GXTexRegion* region = 0;
    switch (format) {
    case GX_TF_C4:
    case GX_TF_C8:
    case GX_TF_C14X2:
        break;
    case GX_TF_RGBA8:
        region = isMipMap ? &mRegions2[index] : &mRegions[index];
        break;
    default:
        region = isMipMap ? &mRegions[index] : &mRegions1[index];
        break;
    }
    return region;
}

inline void TextureCacheManager8x32::Init() {
    mNext = 0;
    mNum = 8;
    for (int i = 0; i < mNum; i++) {
        GXInitTexCacheRegion(&mRegions[i], GX_FALSE, i * 0x10000, 0, 0x80000 + i * 0x10000, 0);
        GXInitTexCacheRegion(&mRegions1[i], GX_FALSE, i * 0x10000, 0, 0, 3);
        GXInitTexCacheRegion(&mRegions2[i], GX_TRUE, i * 0x10000, 0, 0x80000 + i * 0x10000, 0);
    }
}

TextureCacheManager8x32::TextureCacheManager8x32() {
    Init();
}

GXTexRegion* TextureCacheManager8x32::GetEntry(const GXTexObj* texture, GXTexMapID map) {
    return FindRegion(texture, map);
}

inline void TextureCacheManager4x128::Init() {
    mNext = 0;
    mNum = 4;
    for (int i = 0; i < mNum; i++) {
        GXInitTexCacheRegion(&mRegions[i], GX_FALSE, i * 0x20000, 1, 0x80000 + i * 0x20000, 1);
        GXInitTexCacheRegion(&mRegions1[i], GX_FALSE, i * 0x20000, 1, 0, 3);
        GXInitTexCacheRegion(&mRegions2[i], GX_TRUE, i * 0x20000, 0, 0x80000 + i * 0x20000, 0);
    }
}

TextureCacheManager4x128::TextureCacheManager4x128() {
    Init();
}

GXTexRegion* TextureCacheManager4x128::GetEntry(const GXTexObj* texture, GXTexMapID map) {
    return FindRegion(texture, map);
}

}  // namespace atn
