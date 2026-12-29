#pragma once
#ifndef ATN_TEXTURECOMPOSITECOPYALPHA_H
#define ATN_TEXTURECOMPOSITECOPYALPHA_H

#include "atn/Color.h"
#include "atn/Texture.h"
#include "atn/TextureCompositeCommand.h"

namespace atn {

// Draws the alpha of a texture as a gray picture, multiplied by a color. sizeof 0x18 (allocation in
// CompositeIntensityTintMulti::Composite).
class TextureCompositeCopyAlpha : public TextureCompositeCommand {
public:
    TextureCompositeCopyAlpha(const Texture* texture, Color color) : mTexture(texture), mColor(color) {}  // 0x800D8BD8
    virtual void Apply(TextureCompositeImage& image, TextureCompositeSources& sources) const;  // 0x800D7F18

private:
    const Texture* mTexture;  // +0x04
    Color mColor;             // +0x08
};

}  // namespace atn

#endif  // ATN_TEXTURECOMPOSITECOPYALPHA_H
