#pragma once
#ifndef ATN_POSTFXRAIN_H
#define ATN_POSTFXRAIN_H

#include "atn/IPostFx.h"
#include "atn/RenderConfig.h"
#include "atn/SimpleArray.h"
#include "atn/Texture.h"
#include "atn/Vector2.h"

namespace atn {

// Drops of rain on the lens and shimmering air, sizeof 0xE8.
class PostFxRain : public IPostFx {
public:
    // Drop on the lens, sizeof 0x1C. Its constructor is 0x800B0A44.
    struct Drop {
        // Values of mState. Names descriptive.
        enum { STATE_FREE = 0, STATE_STAY = 1, STATE_RUN = 2 };
        Vector2 mPosition;  // +0x00: in pixels
        Vector2 mSize;      // +0x08
        float mAlpha;       // +0x10
        float mTime;        // +0x14
        int mState;         // +0x18: STATE_
    };

    PostFxRain();                                // 0x800B089C
    virtual void Render(RenderManager* render);  // 0x800B105C

    bool IsEnabled() const;    // 0x800B0A48, name descriptive: is one of the two effects enabled
    void DrawDrops();          // 0x800B0A70, name descriptive
    void DrawHaze();           // 0x800B0CD4, name descriptive: draws the shimmering air
    void Reset();              // 0x800B1554, name descriptive: removes the drops, both effects begin again at 0
    void Update();             // 0x800B1598, name descriptive: moves the drops, called every frame

private:
    RenderConfig::Rain mRain;                 // +0x04: approaches mRainSettings
    const RenderConfig::Rain* mRainSettings;  // +0x14: of the scene or of RenderConfig
    RenderConfig::Haze mHaze;                 // +0x18: approaches mHazeSettings, only mEnabled and mWarp are used
    const RenderConfig::Haze* mHazeSettings;  // +0x54
    Vector2 mScroll;                          // +0x58
    GXTexObj mWarpTexture;                    // +0x60: directions in which the picture is moved
    SimpleArray<Drop> mDrops;                 // +0x80
    Texture mDropWarp;                        // +0x88: name from the file name
    Texture mHeatWaves;                       // +0xB8: name from the file name
};

}  // namespace atn

#endif  // ATN_POSTFXRAIN_H
