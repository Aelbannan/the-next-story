#pragma once
#ifndef ATN_TEXTURECOMPOSITECOMMAND_H
#define ATN_TEXTURECOMPOSITECOMMAND_H

namespace atn {

class TextureCompositeImage;
class TextureCompositeSources;

// One step of a TextureComposite: changes the image, which is converted to the texture
// afterwards. The game draws over the whole screen instead (Execute).
class TextureCompositeCommand {
public:
    virtual ~TextureCompositeCommand() {}
    virtual void Apply(TextureCompositeImage& image, TextureCompositeSources& sources) const = 0;
};

}  // namespace atn

#endif  // ATN_TEXTURECOMPOSITECOMMAND_H
