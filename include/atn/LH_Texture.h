#ifndef ATN_LH_TEXTURE_H
#define ATN_LH_TEXTURE_H

#include "atn/LoadHandle.h"

#include <revolution/GX.h>

namespace atn {

class LH_Texture : public LoadHandle {
public:
    virtual void LoadRequest(const char* name);

    // 0x80478158, name descriptive: sets the texture up for GX, without mipmaps
    void InitTexObj(GXTexObj* object, GXTexWrapMode wrapS, GXTexWrapMode wrapT) const;
    unsigned int GetNumMipLevels() const;
};

} // namespace atn

#endif // ATN_LH_TEXTURE_H
