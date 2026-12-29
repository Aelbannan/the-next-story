#pragma once
#ifndef ATN_POSTFXGODRAY_H
#define ATN_POSTFXGODRAY_H

#include "atn/Color.h"
#include "atn/IPostFx.h"
#include "atn/RenderConfig.h"
#include "atn/Texture.h"
#include "atn/Vector2.h"

namespace atn {

// Rays of light, sizeof 0x78.
// Member names without a source in their comment are descriptive.
class PostFxGodRay : public IPostFx {
public:
    PostFxGodRay();                              // 0x800AEE9C
    virtual void Render(RenderManager* render);  // 0x800AF544

    int IsEnabled() const;    // 0x800AEF4C, name descriptive
    void Update();            // 0x800AEF68, name descriptive: finds the light on the screen, called every frame

    const RenderConfig::GodRay* mSettings;  // +0x04: of the scene or of RenderConfig
    GXTexObj mFarTexObj;                    // +0x08: the picture where the depth is greatest, the sky
    Color mColor;                           // +0x28: approaches the color of the settings, cleared for each map
                                            // (0x8049ED90)
    Texture mDofDepthRamp;                  // +0x38: name from its string
    float mUnk68;                           // +0x68: 0, passed to ClearTexture, which does not use it
    Vector2 mPosition;                      // +0x6C: of the light, 0 to 1 on the screen, or its direction
    float mStrength;                        // +0x74: 0 if the light is behind the camera
};

}  // namespace atn

#endif  // ATN_POSTFXGODRAY_H
