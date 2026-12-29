#pragma once
#ifndef ATN_POSTFXCOLORMATRIX_H
#define ATN_POSTFXCOLORMATRIX_H

#include "atn/IPostFx.h"
#include "atn/RenderConfig.h"

namespace atn {

class Scene;

// Multiplies the colors of the picture with the matrix of the scene, sizeof 0xFC.
// The matrix of a new scene is faded in.
class PostFxColorMatrix : public IPostFx {
public:
    PostFxColorMatrix();  // 0x800AA6C4

    virtual void Render(RenderManager* render);  // 0x800AAE2C

    void Update();       // 0x800AA8DC, name descriptive: calculates mCurrent for this frame
    void Reset();        // 0x800AAE20, name descriptive: the next frame uses the matrix of its scene without a fade

    RenderConfig::ColorMatrix mCurrent;  // +0x04
    RenderConfig::ColorMatrix mStart;    // +0x54
    RenderConfig::ColorMatrix mTarget;   // +0xA4
    Scene* mScene;                       // +0xF4: scene of mTarget
    float mRate;                         // +0xF8: 0 to 1, from mStart to mTarget
};

}  // namespace atn

#endif  // ATN_POSTFXCOLORMATRIX_H
