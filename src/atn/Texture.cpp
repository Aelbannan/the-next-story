#include "atn/Texture.h"

#include "atn/GraphicsDevice.h"
#include "atn/MemoryManager.h"

#include <string.h>

namespace atn {

Texture::Texture() : mBuffer(0), mIsCreated(0), mWrapS(GX_CLAMP), mWrapT(GX_CLAMP), mNumMipLevels(0) {
    // BUG: memset only takes the lowest byte, 0x0D.
    memset(&mTexObj, 0xBAD0F00D, sizeof(mTexObj));
}

Texture::~Texture() {
    Release();
}

void Texture::Release() {
    mHandle.Release();
    mIsCreated = 0;
    if (mBuffer != 0) {
        MemoryManager::Instance()->Free(mBuffer);
        mBuffer = 0;
    }
}

void Texture::LoadRequest(const char* name) {
    mHandle.LoadRequest(name);
    mIsCreated = 0;
}

void Texture::LoadRequestWait(const char* name) {
    mHandle.LoadRequestWait(name);
    mIsCreated = 0;
    if (mHandle.GetState() == LoadHandle::STATE_READY) {
        mIsCreated = 1;
        mHandle.InitTexObj(&mTexObj, (GXTexWrapMode)mWrapS, (GXTexWrapMode)mWrapT);
    }
}

int Texture::IsLoading() {
    if (mHandle.IsLoading()) {
        return 1;
    }
    if (mIsCreated == 0 && mHandle.GetState() == LoadHandle::STATE_READY) {
        mIsCreated = 1;
        mHandle.InitTexObj(&mTexObj, (GXTexWrapMode)mWrapS, (GXTexWrapMode)mWrapT);
    }
    return 0;
}

int Texture::CreateResolveTexture() {
    int width = GraphicsDevice::instance_->GetWidth();
    int height = GraphicsDevice::instance_->GetHeight();
    return Create(width, height, GX_TF_RGB565, 0, "");
}

int Texture::Create(int width, int height, int format, int mipLevelNum, const char* name) {
    if (mBuffer != 0) {
        Release();
    }
    mNumMipLevels = mipLevelNum;
    unsigned int size = GXGetTexBufferSize(width, height, format, mipLevelNum > 1, mipLevelNum);
    mBuffer = MemoryManager::Instance()->AllocFromMem2(size, 32, MEMORY_TAG_6, "", "", 0, 0);
    GXInitTexObj(&mTexObj, mBuffer, width, height, (GXTexFmt)format, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&mTexObj, GX_NEAR, GX_NEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    mIsCreated = 1;
    return 1;
}

}  // namespace atn
