#pragma once
#ifndef ATN_TEXTURE_H
#define ATN_TEXTURE_H

#include "atn/LH_Texture.h"
#include <revolution/GX.h>

namespace atn {

// A texture file or a render target, sizeof 0x30 (stride in PostFxGamma and LensFlare).
// The class and method names are in LastWorld_tools.rso, which also lists IsValid(), GetName() const and
// operator=(const Texture&). The game has a copy of the last one at 0x8052E8D8 and none of the other two.
// Member names without a source in their comment are descriptive.
class Texture {
public:
    Texture();                      // 0x800D5738
    ~Texture();                     // 0x800D5808
    void LoadRequest(const char* name);  // 0x800D5908
    void LoadRequestWait(const char* name);  // 0x800D594C, name descriptive: loads and waits for the end
    int IsLoading();                // 0x800D59B8: builds the texture object once the file is there
    int CreateResolveTexture();     // 0x800D5A3C: allocates a buffer of the screen size, returns 1
    // 0x800D5B58, name descriptive: allocates a buffer, returns 1. The name is not used.
    int Create(int width, int height, int format, int mipLevelNum, const char* name);

    // Frees the file and the buffer; the destructor has the same code. The name is descriptive.
    void Release();  // 0x800D58A4
    GXTexObj* GetTexObj() { return &mTexObj; }  // 0x804ABF40, name descriptive

    // Both are inlined in MaterialTexture::UpdateTexObj, IsValid also in DrawHelper::DrawD2UVMask.
    // IsValid is in LastWorld_tools.rso, the other name is descriptive.
    int IsValid() {
        return mBuffer != 0 || (IsLoading() == 0 && mHandle.GetState() == LoadHandle::STATE_READY);
    }
    // Inlined in Scene::CreateCloudTextures; the name is descriptive.
    void SetWrap(int wrapS, int wrapT) {
        mWrapS = wrapS;
        mWrapT = wrapT;
    }
    // 0x800D8828, 0x800D884C; the names are descriptive.
    int GetWidth() const { return GXGetTexObjWidth(&mTexObj); }
    int GetHeight() const { return GXGetTexObjHeight(&mTexObj); }
    GXTexFmt GetFormat() const { return GXGetTexObjFmt(&mTexObj); }
    int GetNumMipLevels() const { return mBuffer != 0 ? mNumMipLevels : mHandle.GetNumMipLevels(); }

    GXTexObj mTexObj;               // +0x00
    LH_Texture mHandle;             // +0x20
    unsigned char* mBuffer;         // +0x28: owned buffer of a render target
    unsigned char mIsCreated;       // +0x2C: mTexObj is ready; the member name is descriptive
    signed char mWrapS;             // +0x2D: GXTexWrapMode, for a loaded file only
    signed char mWrapT;             // +0x2E
    signed char mNumMipLevels;      // +0x2F: number of mipmaps of mBuffer, cleared by the constructor
};

}  // namespace atn

#endif  // ATN_TEXTURE_H
