#pragma once
#ifndef ATN_TEXTURECOMPOSITEMASKINTENSITY_H
#define ATN_TEXTURECOMPOSITEMASKINTENSITY_H

#include "atn/Color.h"
#include "atn/Texture.h"
#include "atn/TextureCompositeCommand.h"

namespace atn {

// Draws the brightness of a texture in three colors at once, one for each channel of the mask. Removed by the linker;
// reconstructed from its sister TextureCompositeMaskIntensitySingle, see atn/TextureComposite.cpp. Nothing of the class is
// proven.
class TextureCompositeMaskIntensity : public TextureCompositeCommand {
public:
    TextureCompositeMaskIntensity(const Texture* texture, const Texture* intensity, const Texture* mask, Color red,
                                  Color green, Color blue)
        : mTexture(texture), mMask(mask), mIntensity(intensity), mRedColor(red), mGreenColor(green), mBlueColor(blue) {}
    virtual void Apply(TextureCompositeImage& image, TextureCompositeSources& sources) const;

private:
    const Texture* mTexture;
    const Texture* mMask;
    const Texture* mIntensity;
    Color mRedColor;
    Color mGreenColor;
    Color mBlueColor;
};

}  // namespace atn

#endif  // ATN_TEXTURECOMPOSITEMASKINTENSITY_H
