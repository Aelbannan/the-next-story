#include "atn/LH_Texture.h"

#include "atn/ChunkFile.h"
#include "atn/LoadTexture.h"
#include "atn/Loader.h"
#include "atn/TextureChunk.h"

namespace atn {

LoadTexture::~LoadTexture() {}

void LoadTexture::Setup() {
    if (mState == LoadHandle::STATE_READ) {
        SetState(LoadHandle::STATE_READY);
        ChunkFile file;
        file.Fix(mBuffer, mBufferSize, ChunkFile::Callback(), 0);
        DCFlushRange(mBuffer, mBufferSize);
    }
}

void LH_Texture::InitTexObj(GXTexObj* object, GXTexWrapMode wrapS, GXTexWrapMode wrapT) const {
    if (mCore != 0) {
        const TextureChunk* chunk = GetFirstChunk<TextureChunk>(mCore->mBuffer);
        GXInitTexObj(object, chunk->mImage, chunk->mWidth, chunk->mHeight, chunk->mFormat, wrapS, wrapT, GX_FALSE);
    }
}

unsigned int LH_Texture::GetNumMipLevels() const {
    return mCore != 0 ? GetFirstChunk<TextureChunk>(mCore->mBuffer)->mMipLevelNum.get() : 0;
}

void LH_Texture::LoadRequest(const char* name) {
    Release();
    mCore = Loader::sInstance->Request<LoadTexture>(name, 1);
}

} // namespace atn
