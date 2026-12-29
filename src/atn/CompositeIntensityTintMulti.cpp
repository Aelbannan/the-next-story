#include "atn/CompositeIntensityTintMulti.h"

#include "MemoryTag.h"
#include "atn/CompositeIntensityTint.h"
#include "atn/CompositedTexture.h"
#include "atn/TextureCompositeCopy.h"
#include "atn/TextureCompositeCopyAlpha.h"
#include "atn/TextureCompositeMaskIntensitySingle.h"

namespace atn {

CompositedTextureHandle::CompositedTextureHandle() : mTexture(0) {}

void CompositedTextureHandle::AddReference() const {
    if (mTexture != 0) {
        mTexture->AddReference();
    }
}

void CompositedTextureHandle::Release() {
    if (mTexture != 0) {
        mTexture->Release();
        mTexture = 0;
    }
}

Texture* CompositedTextureHandle::GetResult() const {
    return &mTexture->mTexture;
}

// The class CompositeIntensityTint was removed by the linker. Reconstructed from the weak functions
// 0x800D8814-0x800D8C14, which stand here although CompositeIntensityTintMulti is the first class that uses them, from
// the constant 0.0f (0x80881220) before 1.0f and from the name of that class; the name and bodies are not proven. The
// model is CompositeIntensityTintMulti. The weak constructor of TextureCompositeMaskIntensitySingle stands behind that
// class, so this one had no masks.
CompositeIntensityTint::CompositeIntensityTint(const char* name, const Color& color) : mComposited(0) {
    mColor = color;
    // The texture stands for the mask in the list of the results.
    CompositeIntensityTintMulti::Mask mask;
    mask.mName = name;
    for (int i = 0; i < 3; i++) {
        mask.mColors[i] = Color(0.0f, 0.0f, 0.0f, 0.0f);
        mask.mEnabled[i] = 0;
    }
    mask.mColors[0] = color;
    mask.mEnabled[0] = 1;
    CompositedTexture* texture = CompositedTextureList::GetInstance()->Find(name, &mask, 1);
    if (texture == 0) {
        mResult.mTexture = CompositedTextureList::GetInstance()->Create(name, &mask, 1);
        mResult.mTexture->AddReference();
        mTexture.LoadRequest(name);
    } else {
        mResult.mTexture = texture;
        mResult.mTexture->AddReference();
        mComposited = 1;
    }
}

CompositeIntensityTint::~CompositeIntensityTint() {
    mResult.Release();
}

int CompositeIntensityTint::IsLoading() {
    if (mComposited == 0) {
        return mTexture.IsLoading();
    }
    return 0;
}

void CompositeIntensityTint::Composite() {
    mHasStarted = 1;
    if (mComposited == 0) {
        Texture* result = mResult.GetResult();
        result->Create(mTexture.GetWidth(), mTexture.GetHeight(), GX_TF_CMPR, mTexture.GetNumMipLevels(),
                       "CompositeTexture");

        mIntensityTexture.Create(mTexture.GetWidth(), mTexture.GetHeight(), GX_TF_I8, mTexture.GetNumMipLevels(),
                                 "BaseTextureIntensity");
        mIntensityComposite.Setup(&mIntensityTexture, GX_TF_I8);
        mIntensityComposite.AddCommand(new (MEMORY_TAG_6, "", "", 0)
                                           TextureCompositeCopy(&mTexture, Color(1.0f, 1.0f, 1.0f, 1.0f)));

        mAlphaTexture.Create(mTexture.GetWidth(), mTexture.GetHeight(), GX_TF_I4, mTexture.GetNumMipLevels(),
                             "BaseTextureIntensity");
        mAlphaComposite.Setup(&mAlphaTexture, GX_CTF_R4);
        mAlphaComposite.AddCommand(new (MEMORY_TAG_6, "", "", 0)
                                       TextureCompositeCopyAlpha(&mTexture, Color(1.0f, 1.0f, 1.0f, 1.0f)));

        mComposite.Setup(result, -1);
        mComposite.SetAlphaTexture(&mAlphaTexture);
        mComposite.AddCommand(new (MEMORY_TAG_6, "", "", 0) TextureCompositeCopy(&mIntensityTexture, mColor));
    }
}

int CompositeIntensityTint::IsComposited() {
    mComposited = mComposited || mComposite.IsFinished();
    return mComposited;
}

Color* CompositeIntensityTint::GetColor(int index) {
    return &mColor;
}

CompositeIntensityTintMulti::CompositeIntensityTintMulti(const char* name, const Mask* masks, int maskNum)
    : mComposited(0), mMaskNum(maskNum) {
    CompositedTexture* texture = CompositedTextureList::GetInstance()->Find(name, masks, maskNum);
    if (texture == 0) {
        mResult.mTexture = CompositedTextureList::GetInstance()->Create(name, masks, maskNum);
        mResult.mTexture->AddReference();
        mTexture.LoadRequest(name);
        for (int i = 0; i < mMaskNum; i++) {
            for (int j = 0; j < 3; j++) {
                mColors[i][j] = masks[i].mColors[j];
                mEnabled[i][j] = masks[i].mEnabled[j];
            }
            if (mEnabled[i][0] || mEnabled[i][1] || mEnabled[i][2]) {
                mMasks[i].LoadRequest(masks[i].mName);
            }
        }
    } else {
        mResult.mTexture = texture;
        mResult.mTexture->AddReference();
        mComposited = 1;
    }
}

CompositeIntensityTintMulti::~CompositeIntensityTintMulti() {
    mResult.Release();
}

int CompositeIntensityTintMulti::IsLoading() {
    if (mComposited == 0) {
        int loading = mTexture.IsLoading();
        for (int i = 0; i < mMaskNum; i++) {
            loading |= mMasks[i].IsLoading();
        }
        return loading;
    }
    return 0;
}

void CompositeIntensityTintMulti::Composite() {
    mHasStarted = 1;
    if (mComposited == 0) {
        Texture* result = mResult.GetResult();
        result->Create(mTexture.GetWidth(), mTexture.GetHeight(), GX_TF_CMPR, mTexture.GetNumMipLevels(),
                       "CompositeTexture");

        mIntensityTexture.Create(mTexture.GetWidth(), mTexture.GetHeight(), GX_TF_I8, mTexture.GetNumMipLevels(),
                                 "BaseTextureIntensity");
        mIntensityComposite.Setup(&mIntensityTexture, GX_TF_I8);
        mIntensityComposite.AddCommand(new (MEMORY_TAG_6, "", "", 0)
                                           TextureCompositeCopy(&mTexture, Color(1.0f, 1.0f, 1.0f, 1.0f)));

        mAlphaTexture.Create(mTexture.GetWidth(), mTexture.GetHeight(), GX_TF_I4, mTexture.GetNumMipLevels(),
                             "BaseTextureIntensity");
        mAlphaComposite.Setup(&mAlphaTexture, GX_CTF_R4);
        mAlphaComposite.AddCommand(new (MEMORY_TAG_6, "", "", 0)
                                       TextureCompositeCopyAlpha(&mTexture, Color(1.0f, 1.0f, 1.0f, 1.0f)));

        mComposite.Setup(result, -1);
        mComposite.SetAlphaTexture(&mAlphaTexture);
        mComposite.AddCommand(new (MEMORY_TAG_6, "", "", 0)
                                  TextureCompositeCopy(&mTexture, Color(1.0f, 1.0f, 1.0f, 1.0f)));

        Color channels[3] = {Color(1.0f, 0.0f, 0.0f, 0.0f), Color(0.0f, 1.0f, 0.0f, 0.0f),
                             Color(0.0f, 0.0f, 1.0f, 0.0f)};
        for (int i = 0; i < mMaskNum; i++) {
            for (int j = 0; j < 3; j++) {
                if (mEnabled[i][j]) {
                    mComposite.AddCommand(new (MEMORY_TAG_6, "", "", 0) TextureCompositeMaskIntensitySingle(
                        &mTexture, &mIntensityTexture, &mMasks[i], mColors[i][j], channels[j]));
                }
            }
        }
    }
}

int CompositeIntensityTintMulti::IsComposited() {
    mComposited = mComposited || mComposite.IsFinished();
    return mComposited;
}

Color* CompositeIntensityTintMulti::GetColor(int index) {
    return &mColors[0][index];
}

}  // namespace atn
