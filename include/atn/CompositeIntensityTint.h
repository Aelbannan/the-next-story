#pragma once
#ifndef ATN_COMPOSITEINTENSITYTINT_H
#define ATN_COMPOSITEINTENSITYTINT_H

#include "atn/Color.h"
#include "atn/ITextureCompositor.h"
#include "atn/Texture.h"
#include "atn/TextureComposite.h"

namespace atn {

// Tints the brightness of a texture with one color, without mask textures. Removed by the linker; reconstructed from
// the traces in atn/CompositeIntensityTintMulti.cpp and from the name of that class. Nothing of the class is proven.
class CompositeIntensityTint : public ITextureCompositor {
public:
    CompositeIntensityTint(const char* name, const Color& color);
    virtual ~CompositeIntensityTint();
    virtual int IsLoading();
    virtual int IsComposited();
    virtual void Composite();
    virtual Color* GetColor(int index);

private:
    int mComposited;  // also set if the result already existed
    TextureComposite mComposite;
    Color mColor;
    Texture mTexture;
    Texture mIntensityTexture;  // "BaseTextureIntensity"
    TextureComposite mIntensityComposite;
    Texture mAlphaTexture;  // also "BaseTextureIntensity"
    TextureComposite mAlphaComposite;
};

}  // namespace atn

#endif  // ATN_COMPOSITEINTENSITYTINT_H
