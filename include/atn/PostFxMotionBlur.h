#pragma once
#ifndef ATN_POSTFXMOTIONBLUR_H
#define ATN_POSTFXMOTIONBLUR_H

#include "atn/IPostFx.h"

#include <revolution/GX.h>

namespace atn {

// Mixes the last frames into the picture, sizeof 0xB0.
// Member names without a source in their comment are descriptive.
class PostFxMotionBlur : public IPostFx {
public:
    PostFxMotionBlur();                          // 0x800AFE40
    virtual void Render(RenderManager* render);  // 0x800AFFEC

    // 0x800AFEBC, name descriptive: allocates the frames, smaller than the screen by the divisor
    void CreateFrames(int divisor);

private:
    void DrawBlur();  // in the game the body of Render

    GXTexObj mFrames[4];         // +0x04
    unsigned char* mBuffers[4];  // +0x84: pixels of mFrames
    int mFrameNo;                // +0x94: last frame that was written, -1 at the beginning
    int mFrameNum;               // +0x98: number of older frames that are used, at most 3
    float mShift;                // +0x9C: exponents for the weight of a frame
    float mScale;                // +0xA0
    int mIsEnabled;              // +0xA4
    float mFade;                 // +0xA8: 1 to 0 after the effect was switched on or off
    int mDivisor;                // +0xAC
};

}  // namespace atn

#endif  // ATN_POSTFXMOTIONBLUR_H
