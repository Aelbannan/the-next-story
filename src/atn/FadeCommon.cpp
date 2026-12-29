// FadeCommon, FadeColor and FadeCapture are one original file: both Draw functions use the constants at 0x80731408 and
// 0x80880A0C, and 0x8006A250 and FadeCapture::SetTask the strings at 0x80731450.
#include "atn/FadeCommon.h"

#include "MemoryTag.h"
#include "atn/DrawHelper.h"
#include "atn/FadeColor.h"
#include "atn/FadeCapture.h"
#include "atn/GraphicsDevice.h"
#include "atn/RenderManager.h"

namespace atn {

FadeCommon::~FadeCommon() {}

void FadeCommon::UpdateFade() {
    if (mActive != 0) {
        mTime += mStep;
    }
    if (!IsEnd()) {
        return;
    }
    if (mStep > 0) {
        mTime = mDuration + mStart + mHold;
    } else {
        mTime = 0;
    }
    if (mPauseAtEnd != 0) {
        SetTaskPause(1);
    }
    if (mFreezeAtEnd != 0) {
        FreezeTask();
    }
    if (mDeleteAtEnd != 0) {
        DeleteTask();
    }
    mActive = 0;
}

int FadeCommon::IsEnd() const {
    if (mStep > 0) {
        return mTime >= mDuration + mStart + mHold;
    }
    return mTime <= 0;
}

FadeColor* FadeColor::SetTask(Task* parent, int duration, unsigned int colorStart, unsigned int colorEnd) {
    return new (MEMORY_TAG_12, "", "", 0) FadeColor(parent, duration, colorStart, colorEnd);
}

FadeColor::~FadeColor() {}

void FadeColor::Draw() {
    if (mActive != 0) {
        unsigned int color = GetColor();
        if (mDrawOnTop != 0) {
            DrawHelper::instance_->mLayer = RenderManager::LAYER_DEBUG;
        }
        DrawHelper::instance_->DrawD2Rect(0.0f, 0.0f, mDepth, GraphicsDevice::instance_->GetWidth(),
                                          GraphicsDevice::instance_->GetHeight(), color);
        if (mDrawOnTop != 0) {
            DrawHelper::instance_->mLayer = RenderManager::LAYER_2D_OBJECT;
        }
    }
}

FadeCapture::FadeCapture(Task* parent, int duration, unsigned int colorStart, unsigned int colorEnd, int isOwnBuffer)
    : FadeCommon(parent, duration, colorStart, colorEnd), mLayer(RenderManager::LAYER_POST_FX), mIsCaptured(0) {
    if (isOwnBuffer) {
        mTexture.Create(GraphicsDevice::instance_->GetWidth(), GraphicsDevice::instance_->GetHeight(), 6, 0,
                         "ResolveTexture");
    } else {
        mTexture.CreateResolveTexture();
    }
}

FadeCapture* FadeCapture::SetTask(Task* parent, int duration, unsigned int colorStart, unsigned int colorEnd,
                                  int isOwnBuffer) {
    return new (MEMORY_TAG_12, "", "", 0) FadeCapture(parent, duration, colorStart, colorEnd, isOwnBuffer);
}

FadeCapture::~FadeCapture() {}

bool FadeCapture::Query() {
    return true;
}

void FadeCapture::Draw() {
    if (mActive != 0) {
        DrawHelper::instance_->DrawFullScreen(mDepth, GetColor(), mTexture.GetTexObj());
    }
}

void FadeCapture::CaptureScreen() {
    RenderManager::instance_->AddResolveTexture(&mTexture, mLayer);
    mIsCaptured = 1;
}

}  // namespace atn
