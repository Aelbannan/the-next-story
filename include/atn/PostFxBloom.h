#pragma once
#ifndef ATN_POSTFXBLOOM_H
#define ATN_POSTFXBLOOM_H

#include "atn/IPostFx.h"

#include <revolution/GX.h>

// 0x800A981C: draws a texture five times with the given distance and copies the picture into a buffer. The kernel has
// the five weights; without one all pictures weigh the same. The pictures lie on both sides of the center, or from it
// to one side if isOneSided is set. The names of the arguments are descriptive.
void BlurTexture(const GXTexObj* source, unsigned char* destination, int width, int height, int format,
                            float x, float y, const float* kernel = 0, int isOneSided = 0);

namespace atn {

// Glow of the bright parts of the picture, sizeof 0x44.
class PostFxBloom : public IPostFx {
public:
    PostFxBloom();  // 0x800A9E54

    virtual void Render(RenderManager* render);  // 0x800A9E64

private:
    GXTexObj mTexture0;  // +0x04
    GXTexObj mTexture1;  // +0x24
};

}  // namespace atn

#endif  // ATN_POSTFXBLOOM_H
