#pragma once
#ifndef ATN_POSTFXDOF_H
#define ATN_POSTFXDOF_H

#include "atn/IPostFx.h"

#include <revolution/GX.h>

namespace atn {

// Depth of field, sizeof 0x7C.
// Member names without a source in their comment are descriptive.
class PostFxDof : public IPostFx {
public:
    PostFxDof();  // 0x800AC5F4

    virtual void Render(RenderManager* render);  // 0x800AC6DC

private:
    void UpdateDepthTexture();  // 0x800ACCB8, name descriptive: makes mDepthTexture again if the distances have changed

    int mClearFar;           // +0x04: RenderConfig::Dof::mClearFar of mDepthTexture
    GXTexObj mTexture0;      // +0x08
    GXTexObj mTexture1;      // +0x28
    GXTexObj mDepthTexture;  // +0x48: 256 x 256 pixels, how blurred each depth is
    unsigned char* mDepthBuffer;  // +0x68: pixels of mDepthTexture
    int mStartDepth;              // +0x6C: depths that belong to mDepthTexture, 0 to 65535
    int mEndDepth;                // +0x70
    int mNearStartDepth;          // +0x74
    int mNearEndDepth;            // +0x78
};

}  // namespace atn

#endif  // ATN_POSTFXDOF_H
