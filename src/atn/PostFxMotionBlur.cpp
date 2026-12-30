#include "atn/PostFxMotionBlur.h"

#include "atn/Color.h"
#include "atn/DrawHelper.h"
#include "atn/GraphicsDevice.h"
#include "atn/MemoryManager.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "tns/frame_rate.hpp"

#include <math.h>
#include <revolution/GX.h>

namespace atn {

PostFxMotionBlur::PostFxMotionBlur()
    : mFrameNo(-1), mFrameNum(0), mShift(0.0f), mScale(1.0f), mIsEnabled(0), mFade(0.0f), mDivisor(0) {
    for (int i = 0; i < 4; i++) {
        mBuffers[i] = 0;
    }
    CreateFrames(2);
}

void PostFxMotionBlur::CreateFrames(int divisor) {
    if (mDivisor == divisor) {
        return;
    }
    mDivisor = divisor;
    int width = GraphicsDevice::Order()->GetWidth() / divisor;
    int height = GraphicsDevice::Order()->GetHeight() / divisor;
    for (int i = 0; i < 4; i++) {
        if (mBuffers[i] != 0) {
            MemoryManager::Instance()->Free(mBuffers[i]);
        }
        unsigned long size = GXGetTexBufferSize(width, height, GX_TF_RGB565, GX_FALSE, 0);
        mBuffers[i] = MemoryManager::Instance()->AllocFromMem2(size, 0x20, MEMORY_TAG_6, "", "", 0, 0);
        GXInitTexObj(&mFrames[i], mBuffers[i], width, height, GX_TF_RGB565, GX_CLAMP, GX_CLAMP, GX_FALSE);
        GXInitTexObjLOD(&mFrames[i], GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    }
    mFrameNo = -1;
    mFrameNum = 0;
}

void PostFxMotionBlur::Render(RenderManager* render) {
    if (render->IsSplit()) {
        // The pictures that are kept would be those of both players. It begins again with the whole screen.
        mFrameNo = -1;
        mFrameNum = 0;
        mIsEnabled = 0;
        mFade = 0.0f;
        return;
    }
    if (!tns::frame_rate::isBetween()) {
        DrawBlur();
        return;
    }
    // The fade and the pictures that are kept go on with the update itself. Until then its picture has the same place.
    const int frameNo = mFrameNo;
    const int frameNum = mFrameNum;
    const int isEnabled = mIsEnabled;
    const float fade = mFade;
    DrawBlur();
    mFrameNo = frameNo;
    mFrameNum = frameNum;
    mIsEnabled = isEnabled;
    mFade = fade;
}

void PostFxMotionBlur::DrawBlur() {
    if (mIsEnabled != RenderConfig::Order()->GetMotionBlur().mEnabled) {
        mIsEnabled = RenderConfig::Order()->GetMotionBlur().mEnabled;
        if (RenderConfig::Order()->GetMotionBlur().mEnabled != 0) {
            mFade = RenderConfig::Order()->GetMotionBlur().mStartBlend != 0 ? 1.0f : 0.0f;
        } else {
            mFade = RenderConfig::Order()->GetMotionBlur().mEndBlend != 0 ? 1.0f : 0.0f;
        }
    } else {
        if (mFade > 0.0f) {
            mFade -= RenderConfig::Order()->GetMotionBlur().mEnabled != 0
                         ? RenderConfig::Order()->GetMotionBlur().mStartBlendSpeed
                         : RenderConfig::Order()->GetMotionBlur().mEndBlendSpeed;
        }
        if (RenderConfig::Order()->GetMotionBlur().mEnabled == 0 && mFade <= 0.0f) {
            mFrameNo = -1;
            mFrameNum = 0;
            return;
        }
    }
    mScale = RenderConfig::Order()->GetMotionBlur().mScale;
    mShift = RenderConfig::Order()->GetMotionBlur().mShift;

    // Weights of the current picture and of the frames before it; the sum is 1.
    float weights[5];
    float sum = 0.0f;
    for (int i = 0; i < mFrameNum + 1; i++) {
        float x = i;
        float a = powf(x, mScale);
        float b = powf(x, mShift);
        weights[i] = (1.0f + b) / (1.0f + a);
        sum += weights[i];
    }
    float scale = 1.0f / sum;
    for (int i = 0; i < mFrameNum + 1; i++) {
        weights[i] *= scale;
    }
    if (mFade > 0.0f) {
        float fadeSum = 0.0f;
        for (int i = 0; i < mFrameNum + 1; i++) {
            if (mIsEnabled != 0) {
                weights[i] = Lerp(i == 0 ? 1.0f : 0.0f, weights[i], 1.0f - mFade);
            } else {
                weights[i] = Lerp(weights[i], i == 0 ? 1.0f : 0.0f, 1.0f - mFade);
            }
            fadeSum += weights[i];
        }
        float fadeScale = 1.0f / fadeSum;
        for (int i = 0; i < mFrameNum + 1; i++) {
            weights[i] *= fadeScale;
        }
    }

    RenderManager::instance_->CopyFrameBuffer(1);
    int screenWidth = GraphicsDevice::Order()->GetWidth();
    int screenHeight = GraphicsDevice::Order()->GetHeight();
    int frameNo = (mFrameNo + 1) % 4;
    int width = screenWidth / mDivisor;
    int height = screenHeight / mDivisor;
    GXSetNumTexGens(1);
    GXSetNumChans(0);
    GXSetNumTevStages(1);
    GXSetNumIndStages(0);
    GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetTevDirect(GX_TEVSTAGE0);
    GraphicsDevice::instance_->LoadTexObj(RenderManager::instance_->GetFrameBuffer().GetTexObj(), 0);
    GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_COPY);
    GraphicsDevice::instance_->SetViewport(0, 0, width, height);
    RenderManager::instance_->DrawFullScreen();
    GXSetTexCopySrc(0, 0, width, height);
    GXSetTexCopyDst(width, height, GX_TF_RGB565, GX_FALSE);
    GXCopyTex(mBuffers[frameNo], GX_TRUE);

    GXSetNumTexGens(1);
    GXSetNumChans(1);
    GXSetNumTevStages(1);
    GXSetNumIndStages(0);
    GXSetTevOp(GX_TEVSTAGE0, GX_MODULATE);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetTevDirect(GX_TEVSTAGE0);
    GraphicsDevice::instance_->LoadTexObj(RenderManager::instance_->GetFrameBuffer().GetTexObj(), 0);
    GraphicsDevice::instance_->ResetViewport();
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ZERO, GX_LO_COPY);
    Color color(weights[0], weights[0], weights[0], 1.0f);
    RenderManager::instance_->DrawScreenQuad(0.0f, 0.0f, color);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_COPY);
    for (int i = 0; i < mFrameNum; i++) {
        color.r = weights[i + 1];
        color.g = weights[i + 1];
        color.b = weights[i + 1];
        GraphicsDevice::instance_->LoadTexObj(&mFrames[(mFrameNo - i + 4) % 4], 0);
        RenderManager::instance_->DrawScreenQuad(0.0f, 0.0f, color);
    }

    if (RenderConfig::Order()->GetMotionBlur().mDebug != 0) {
        float x = 16.0f;
        float y = screenHeight - screenHeight / 4.0f - 32.0f;
        float width = (screenWidth - 32.0f - 64.0f) / 4.0f;
        for (int i = 0; i < mFrameNum; i++) {
            DrawHelper::instance_->DrawD2(x, y, 0.0f, width, 0.7f * width, 0xFFFFFFFF,
                                          &mFrames[(mFrameNo - i + 4) % 4], false);
            x += 16.0f + width;
        }
        DrawHelper::instance_->DrawD2(x, y, 0.0f, width, 0.7f * width, 0xFFFFFFFF, &mFrames[frameNo], false);
    }
    if (RenderConfig::Order()->GetMotionBlur().mFrozen == 0) {
        mFrameNo = (mFrameNo + 1) % 4;
        mFrameNum = mFrameNum + 1 > 3 ? 3 : mFrameNum + 1;
    }
}

}  // namespace atn
