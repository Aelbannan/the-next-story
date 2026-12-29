#ifndef ATN_TEXTURECACHEMANAGER4X128_H
#define ATN_TEXTURECACHEMANAGER4X128_H

#include "atn/ITextureCacheManager.h"

namespace atn {

class TextureCacheManager4x128 : public ITextureCacheManager {
public:
    TextureCacheManager4x128();
    virtual GXTexRegion* GetEntry(const GXTexObj* texture, GXTexMapID map);

private:
    void Init();  // inlined in the constructor, the name is descriptive
};

}  // namespace atn

#endif  // ATN_TEXTURECACHEMANAGER4X128_H
