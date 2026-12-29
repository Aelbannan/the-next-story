#pragma once
#ifndef ATN_ITEXTURECACHEMANAGER_H
#define ATN_ITEXTURECACHEMANAGER_H

#include <revolution/GX.h>

namespace atn {

// Divides the texture memory for GXSetTexRegionCallback (0x80076FD4). The class name is in LastWorld_tools.rso.
// Sizeof 0x1AC. The members are here because both managers share FindRegion; the names of these are descriptive.
class ITextureCacheManager {
public:
    virtual ~ITextureCacheManager() {}
    virtual GXTexRegion* GetEntry(const GXTexObj* texture, GXTexMapID map) = 0;

protected:
    // Region for a texture; one that is already in the cache keeps its place (0x800D6898).
    // Null for textures with a palette.
    GXTexRegion* FindRegion(const GXTexObj* texture, GXTexMapID map);

    int mNext;                 // +0x004: only set to 0
    int mNum;                  // +0x008
    GXTexRegion mRegions[8];   // +0x00C: textures with mipmaps, and those with 32 bits and without mipmaps
    GXTexRegion mRegions1[8];  // +0x08C: textures without mipmaps
    GXTexRegion mRegions2[8];  // +0x10C: textures with 32 bits and mipmaps
    const u8* mImages[8];    // +0x18C: image that each region was last used for
};

}  // namespace atn

#endif  // ATN_ITEXTURECACHEMANAGER_H
