#ifndef ATN_TEXTURECACHEMANAGER8X32_H
#define ATN_TEXTURECACHEMANAGER8X32_H

#include "atn/ITextureCacheManager.h"

namespace atn {

class TextureCacheManager8x32 : public ITextureCacheManager {
public:
    TextureCacheManager8x32();
    virtual GXTexRegion* GetEntry(const GXTexObj* texture, GXTexMapID map);

private:
    void Init();  // inlined in the constructor, the name is descriptive
};

}  // namespace atn

#endif  // ATN_TEXTURECACHEMANAGER8X32_H
