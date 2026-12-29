#pragma once
#ifndef ATN_POSTFXGAMMA_H
#define ATN_POSTFXGAMMA_H

#include "atn/IPostFx.h"
#include "atn/RenderConfig.h"
#include "atn/Texture.h"

namespace atn {

// Corrects the brightness of the picture with its average luminance, sizeof 0x350.
// Member names without a source in their comment are descriptive.
class PostFxGamma : public IPostFx {
public:
    PostFxGamma();                               // 0x800AD0F0
    virtual void Render(RenderManager* render);  // 0x800AD834

    void Update();       // 0x800AD340, name descriptive: takes the settings of RenderConfig if a gamma has changed
    void CalcGammaRamp();  // 0x800AD484, name descriptive: calculates mGammaRamp
    void CalcAverageLum();  // 0x800AD648, name descriptive: average of mLumFrame

private:
    RenderConfig::GammaSettings mSettings;  // +0x004
    GXTexObj mTexObjs[8];                   // +0x038: the picture, smaller each time
    // The names of the textures are those of their strings.
    Texture mAverageLum;   // +0x138
    int mLumFrameNum;      // +0x168: counts the textures in mLumFrame, never read
    int mLumFrameNo;       // +0x16C: next one that is written
    Texture mLumFrame[8];  // +0x170: luminance of the last frames
    Texture mGammaLut;     // +0x2F0
    Texture mGammaRamp;    // +0x320
};

}  // namespace atn

#endif  // ATN_POSTFXGAMMA_H
