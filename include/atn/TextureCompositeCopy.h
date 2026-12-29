#pragma once
#ifndef ATN_TEXTURECOMPOSITECOPY_H
#define ATN_TEXTURECOMPOSITECOPY_H

#include "atn/Color.h"
#include "atn/Texture.h"
#include "atn/TextureCompositeCommand.h"

namespace atn {

// Draws a texture, multiplied by a color. sizeof 0x18 (allocation in CompositeIntensityTintMulti::Composite).
class TextureCompositeCopy : public TextureCompositeCommand {
public:
    TextureCompositeCopy(const Texture* texture, Color color) : mTexture(texture), mColor(color) {}  // 0x800D8B80
    virtual void Apply(TextureCompositeImage& image, TextureCompositeSources& sources) const;  // 0x800D7D00

private:
    const Texture* mTexture;  // +0x04
    Color mColor;             // +0x08
};

}  // namespace atn

#endif  // ATN_TEXTURECOMPOSITECOPY_H
