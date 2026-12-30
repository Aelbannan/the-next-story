#include "atn/PostFxDof.h"

#include "atn/DrawHelper.h"
#include "atn/GraphicsDevice.h"
#include "atn/MemoryManager.h"
#include "atn/PostFxBloom.h"
#include "atn/PostFxManager.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"

#include <revolution/GX.h>
#include <revolution/OS.h>

namespace atn {

PostFxDof::PostFxDof() : mStartDepth(-1), mEndDepth(-1), mNearStartDepth(-1), mNearEndDepth(-1) {
    unsigned int size = GXGetTexBufferSize(256, 256, GX_TF_I8, GX_FALSE, 0);
    mDepthBuffer = MemoryManager::Instance()->AllocFromMem2(size, 0x20, MEMORY_TAG_6, "", "", 0, 0);
    GXInitTexObj(&mDepthTexture, mDepthBuffer, 256, 256, GX_TF_I8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&mDepthTexture, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
}

void PostFxDof::Render(RenderManager* render) {
    int width = GraphicsDevice::instance_->GetWidth();
    int height = GraphicsDevice::instance_->GetHeight();
    int blurWidth = RenderConfig::instance_->mDof.mWidth;
    int blurHeight = RenderConfig::instance_->mDof.mHeight;
    UpdateDepthTexture();

    unsigned char* buffer0 = PostFxManager::GetInstance()->AllocTextureBuffer(blurWidth, blurHeight, GX_TF_RGBA8);
    GXInitTexObj(&mTexture0, buffer0, blurWidth, blurHeight, GX_TF_RGBA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&mTexture0, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    unsigned char* buffer1 = PostFxManager::GetInstance()->AllocTextureBuffer(blurWidth, blurHeight, GX_TF_RGBA8);
    GXInitTexObj(&mTexture1, buffer1, blurWidth, blurHeight, GX_TF_RGBA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&mTexture1, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);

    GXPixModeSync();
    GXInvalidateTexAll();
    RenderManager::instance_->CopyFrameBuffer(0);
    GXSetTexCopySrc(0, 0, width, height);
    GXSetTexCopyDst(blurWidth, blurHeight, GX_TF_RGBA8, GX_TRUE);
    GXCopyTex(buffer0, GX_TRUE);
    GXPixModeSync();

    BlurTexture(&mTexture0, buffer1, blurWidth, blurHeight, GX_TF_RGBA8, RenderConfig::instance_->mDof.mBlurWidth,
                0.0f);
    BlurTexture(&mTexture1, buffer0, blurWidth, blurHeight, GX_TF_RGBA8, 0.0f,
                RenderConfig::instance_->mDof.mBlurHeight);

    GXSetNumTevStages(3);
    GXSetNumChans(0);
    GXSetNumTexGens(4);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetTexCoordGen(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetTexCoordGen(GX_TEXCOORD2, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetTexCoordGen(GX_TEXCOORD3, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GraphicsDevice::instance_->LoadTexObj(RenderManager::instance_->GetFrameBuffer().GetTexObj(), 0);
    GraphicsDevice::instance_->LoadTexObj(&RenderManager::instance_->mDepthTexture, 1);
    GraphicsDevice::instance_->LoadTexObj(&mTexture0, 2);
    GraphicsDevice::instance_->LoadTexObj(&mDepthTexture, 3);

    GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP3, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_RED);

    // The two bytes of the depth are the coordinates in mDepthTexture.
    GXSetNumIndStages(1);
    GXSetIndTexOrder(GX_INDTEXSTAGE0, GX_TEXCOORD1, GX_TEXMAP1);
    GXSetIndTexCoordScale(GX_INDTEXSTAGE0, GX_ITS_1, GX_ITS_1);
    GXSetTevIndWarp(GX_TEVSTAGE1, GX_INDTEXSTAGE0, GX_FALSE, GX_TRUE, GX_ITM_0);
    float scale = 0.5f;
    float indMtx[2][3];
    indMtx[0][0] = 0.0f;
    indMtx[0][1] = scale;
    indMtx[0][2] = 0.0f;
    indMtx[1][0] = scale;
    indMtx[1][1] = 0.0f;
    indMtx[1][2] = 0.0f;
    GXSetIndTexMtx(GX_ITM_0, indMtx, 1);
    GXSetTevOp(GX_TEVSTAGE1, GX_PASSCLR);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
    GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVREG0);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD3, GX_TEXMAP3, GX_COLOR_NULL);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevColorIn(GX_TEVSTAGE2, GX_CC_CPREV, GX_CC_TEXC, GX_CC_C0, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE2, GX_TEXCOORD2, GX_TEXMAP2, GX_COLOR_NULL);
    GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevAlphaIn(GX_TEVSTAGE2, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
    GXSetTevAlphaOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    if (RenderConfig::instance_->mDof.mView) {
        GXSetTevKColor(GX_KCOLOR1, GXColor{0, 0, 255, 255});
        GXSetTevKColorSel(GX_TEVSTAGE2, GX_TEV_KCSEL_K1);
        GXSetTevColorIn(GX_TEVSTAGE2, GX_CC_CPREV, GX_CC_KONST, GX_CC_C0, GX_CC_ZERO);
    }
    GraphicsDevice::instance_->ResetViewport();
    RenderManager::instance_->DrawFullScreen();

    if (RenderConfig::instance_->mDof.mDebug) {
        DrawHelper::instance_->DrawD2(16.0f, 16.0f, 0.0f, width / 3.0f, height / 3.0f, 0xFFFFFFFF,
                                      &RenderManager::instance_->mDepthTexture, false);
        DrawHelper::instance_->DrawD2(16.0f, 32.0f + height / 3.0f, 0.0f, width / 3.0f, height / 3.0f, 0xFFFFFFFF,
                                      &mTexture0, false);
        DrawHelper::instance_->DrawD2(32.0f + width / 3.0f, 32.0f + height / 3.0f, 0.0f, width / 3.0f, height / 3.0f,
                                      0xFFFFFFFF, &mDepthTexture, false);
    }
}

// Value of the depth buffer for a distance, 0 at the near clip and 1 at the far clip. Inlined in
// PostFxDof::UpdateDepthTexture, the name is descriptive.
static inline float GetDepth(float distance, float nearClip, float farClip) {
    return 1.0f - (farClip * nearClip / distance - nearClip) / (farClip - nearClip);
}

void PostFxDof::UpdateDepthTexture() {
    float nearClip = RenderManager::instance_->GetDrawCamera().GetNearClip();
    float farClip = RenderManager::instance_->GetDrawCamera().GetFarClip();
    float depth0 = GetDepth(RenderConfig::instance_->GetDof().mStart, nearClip, farClip);
    float depth1 = GetDepth(RenderConfig::instance_->GetDof().mEnd, nearClip, farClip);
    float depth2 = GetDepth(RenderConfig::instance_->GetDof().mNearStart, nearClip, farClip);
    float depth3 = GetDepth(RenderConfig::instance_->GetDof().mNearEnd, nearClip, farClip);
    int value0 = 65535.0f * depth0;
    int value1 = 65535.0f * depth1;
    int value2 = 65535.0f * depth2;
    int value3 = 65535.0f * depth3;
    if (value1 <= value0) {
        value1 = value0 + 1;
    }
    if (value2 <= value3) {
        value2 = value3 + 1;
    }

    if (mStartDepth != value0 || mEndDepth != value1 || mNearStartDepth != value2 || mNearEndDepth != value3 ||
        mClearFar != RenderConfig::instance_->GetDof().mClearFar) {
        unsigned char* pixels = mDepthBuffer;
        for (int i = 0; i < 0x10000; i++) {
            int x = i / 256;
            int y = i % 256;
            float depth = i / 65535.0f;
            float farRate = (depth - depth0) / (depth1 - depth0);
            if (farRate < 0.0f) {
                farRate = 0.0f;
            } else if (farRate > 1.0f) {
                farRate = 1.0f;
            }
            float nearRate = -((depth - depth2) / (depth2 - depth3));
            if (nearRate < 0.0f) {
                nearRate = 0.0f;
            } else if (nearRate > 1.0f) {
                nearRate = 1.0f;
            }
            float rate = farRate + nearRate;
            if (rate < 0.0f) {
                rate = 0.0f;
            } else if (rate > 1.0f) {
                rate = 1.0f;
            }
            pixels[y * 256 + x] = (int)(65535.0f * rate) >> 8;
        }
        mClearFar = RenderConfig::instance_->GetDof().mClearFar;
        if (mClearFar) {
            for (int y = 1; y <= 2; y++) {
                for (int x = 1; x <= 2; x++) {
                    pixels[(256 - y) * 256 + (256 - x)] = 0;
                }
            }
        }
        unsigned int size = GXGetTexBufferSize(256, 256, GX_TF_I8, GX_FALSE, 0);
        EncodeTexture(mDepthBuffer, GX_TF_I8, 256, 256);
        DCFlushRange(mDepthBuffer, size);
        mStartDepth = value0;
        mEndDepth = value1;
        mNearStartDepth = value2;
        mNearEndDepth = value3;
    }
    GXInitTexObj(&mDepthTexture, mDepthBuffer, 256, 256, GX_TF_I8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&mDepthTexture, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
}

}  // namespace atn
