#pragma once
#ifndef ATN_COMPOSITEINTENSITYTINTMULTI_H
#define ATN_COMPOSITEINTENSITYTINTMULTI_H

#include "atn/Color.h"
#include "atn/CompositedTextureHandle.h"
#include "atn/Texture.h"
#include "atn/ITextureCompositor.h"
#include "atn/TextureComposite.h"

namespace atn {

// Tints a texture with up to six mask textures of three colours each. sizeof 0x38C (allocation in
// 0x8020CC64), constructor 0x800D8C14, primary vtable 0x80779830.
class CompositeIntensityTintMulti : public ITextureCompositor {
public:
    // One mask as passed to the constructor, sizeof 0x40.
    struct Mask {
        const char* mName;  // +0x00: texture name
        Color mColors[3];   // +0x04
        int mEnabled[3];    // +0x34: the mask is loaded only if one of them is set
    };

    typedef CompositedTexture Result;  // shared by equal compositors: found by 0x800D8624 or created by 0x800D8698

    CompositeIntensityTintMulti(const char* name, const Mask* masks, int maskNum);  // 0x800D8C14
    virtual ~CompositeIntensityTintMulti();                                         // slot 0, 0x800D8E84
    virtual int IsLoading();                                                        // slot 1, 0x800D8F5C
    virtual int IsComposited();                                                     // slot 2, 0x800D93D4
    virtual void Composite();                                                       // slot 3, 0x800D8FEC
    // slot 4, 0x800D9400: of the first mask
    virtual Color* GetColor(int index);

private:
    int mComposited;                           // +0x00C: also set if the result already existed
    TextureComposite mComposite;               // +0x010
    Color mColors[6][3];                       // +0x030
    int mEnabled[6][3];                        // +0x150
    Texture mTexture;                          // +0x198
    Texture mMasks[6];                         // +0x1C8
    Texture mIntensityTexture;                 // +0x2E8: "BaseTextureIntensity"
    TextureComposite mIntensityComposite;      // +0x318
    Texture mAlphaTexture;                     // +0x338: the alpha of mTexture, also "BaseTextureIntensity"
    TextureComposite mAlphaComposite;          // +0x368
    int mMaskNum;                              // +0x388
};

}  // namespace atn

#endif  // ATN_COMPOSITEINTENSITYTINTMULTI_H
