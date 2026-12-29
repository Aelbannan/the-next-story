#pragma once
#ifndef ATN_TEXTURECOMPOSITECOMMAND_H
#define ATN_TEXTURECOMPOSITECOMMAND_H

namespace atn {

// One step of a TextureComposite: draws something over the whole screen, which is copied to the texture afterwards.
class TextureCompositeCommand {
public:
    virtual ~TextureCompositeCommand() {}
    virtual void Execute() = 0;
};

}  // namespace atn

#endif  // ATN_TEXTURECOMPOSITECOMMAND_H
