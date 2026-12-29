#pragma once
#ifndef ATN_TEXTURECOMPOSITEMASKINTENSITYSINGLE_H
#define ATN_TEXTURECOMPOSITEMASKINTENSITYSINGLE_H

#include "atn/Color.h"
#include "atn/Texture.h"
#include "atn/TextureCompositeCommand.h"

namespace atn {

// Draws the brightness of a texture in a color where the mask is set. The second color selects the channels of the
// mask. sizeof 0x30 (allocation in CompositeIntensityTintMulti::Composite).
class TextureCompositeMaskIntensitySingle : public TextureCompositeCommand {
public:
    TextureCompositeMaskIntensitySingle(const Texture* texture, const Texture* intensity, const Texture* mask,
                                        Color color, Color channel)  // 0x800D9378
        : mTexture(texture), mMask(mask), mIntensity(intensity), mColor(color), mChannel(channel) {}
    virtual void Apply(TextureCompositeImage& image, TextureCompositeSources& sources) const;  // 0x800D775C

private:
    const Texture* mTexture;    // +0x04
    const Texture* mMask;       // +0x08
    const Texture* mIntensity;  // +0x0C
    Color mColor;               // +0x10
    Color mChannel;             // +0x20
};

}  // namespace atn

#endif  // ATN_TEXTURECOMPOSITEMASKINTENSITYSINGLE_H
