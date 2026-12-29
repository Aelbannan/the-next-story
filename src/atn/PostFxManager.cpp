#include "atn/PostFxManager.h"

#include "atn/MemoryManager.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"

#include <revolution/GX.h>
#include <revolution/OS.h>

static unsigned long sMaxUsedSize;  // 0x8087EF88, name descriptive: most memory that was in use
atn::PostFxManager* atn::PostFxManager::instance_;

namespace atn {

const unsigned long BUFFER_SIZE = 0x8CA00;

PostFxManager* PostFxManager::CreateInstance(Task* parent) {
    instance_ = new (MEMORY_TAG_6, "", "", 0) PostFxManager(parent);
    return instance_;
}

bool PostFxManager::Query() {
    return IsChildTaskAllQueried();
}

void PostFxManager::Execute() {}

void PostFxManager::Draw() {
    mGodRay.Update();
    mColorMatrix.Update();
    mGamma.Update();
    mRain.Update();
    AddEffects();
}

PostFxManager::PostFxManager(Task* parent)
    : Task(parent),
      mAllocator(MemoryManager::Instance()->AllocFromMem2(BUFFER_SIZE, 0x20, MEMORY_TAG_6, "", "", 0, 0), BUFFER_SIZE),
      mLayer(RenderManager::LAYER_POST_FX) {}

PostFxManager::~PostFxManager() {}

void PostFxManager::AddEffects() {
    if (RenderConfig::instance_->GetBloom().mEnabled != 0) {
        float depth = RenderConfig::instance_->mBloomDepth;
        RenderManager::instance_->AddRender(&mBloom, mLayer, depth);
    }
    if (mGodRay.IsEnabled()) {
        RenderManager::instance_->AddRender(&mGodRay, RenderManager::LAYER_POST_FX, 0.0f);
    }
    if (RenderConfig::instance_->GetDof().mEnabled != 0) {
        float depth = RenderConfig::instance_->mDofDepth;
        RenderManager::instance_->AddRender(&mDof, RenderManager::LAYER_POST_FX, depth);
    }
    RenderManager::instance_->AddRender(&mMotionBlur, RenderManager::LAYER_POST_FX, 0.0f);
    if (RenderConfig::instance_->GetColorMatrix().mEnabled != 0) {
        RenderManager::instance_->AddRender(&mColorMatrix, mLayer, mColorMatrix.mCurrent.mPriority);
    }
    RenderManager::instance_->AddRender(&mGamma, RenderManager::LAYER_POST_FX,
                                        RenderConfig::instance_->GetGamma().mPriority);
    if (mRain.IsEnabled()) {
        RenderManager::instance_->AddRender(&mRain, RenderManager::LAYER_POST_FX, 0.0f);
    }
    if (RenderConfig::instance_->GetDamage().mEnabled != 0) {
        RenderManager::instance_->AddRender(&mDamage, RenderManager::LAYER_POST_FX, 0.0f);
    }
    mAllocator.Clear();
}

unsigned char* PostFxManager::AllocTextureBuffer(int width, int height, int format) {
    unsigned long size = GXGetTexBufferSize(width, height, format, GX_FALSE, 0);
    unsigned char* buffer = mAllocator.Alloc(size, 0x20, MEMORY_TAG_6, "TempPostFxTexture");
    DCInvalidateRange(buffer, size);
    return buffer;
}

void PostFxManager::ClearBuffers() {
    mAllocator.Clear();
}

void PostFxManager::EndBuffers() {
    unsigned long size = mAllocator.GetCapacity() - mAllocator.GetFreeSize();
    sMaxUsedSize = sMaxUsedSize > size ? sMaxUsedSize : size;
    mAllocator.Clear();
}

void PostFxManager::Reset() {
    mColorMatrix.Reset();
    mRain.Reset();
}

}  // namespace atn
