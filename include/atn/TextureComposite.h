#pragma once
#ifndef ATN_TEXTURECOMPOSITE_H
#define ATN_TEXTURECOMPOSITE_H

#include "atn/IRender.h"
#include "atn/Texture.h"
#include "atn/TextureCompositeCommand.h"
#include "std/vector.h"

namespace atn {

// Draws the content of a texture with a list of commands in the frame after Setup, every mip level. sizeof 0x20
// (0x800D8C14). The names of the methods and members are descriptive.
class TextureComposite : public IRender {
public:
    TextureComposite();           // 0x800D71A4
    virtual ~TextureComposite();  // slot 0, 0x800D71D4
    virtual void Render(RenderManager* render);  // 0x800D7278
    // 0x800D8104
    virtual int IsShadowVisible(const Matrix3x4* matrix, const Vector3* position, const Frustum* frustum, AABB* box) {
        return 1;
    }
    virtual void Prerender(RenderManager* render) {}  // 0x800D8100

    // 0x800D7254: draws to the texture. The format is that of the copy from the frame buffer (GXTexFmt), -1 for RGBA8;
    // the picture is converted to CMPR if the format does not fit to the texture.
    void Setup(Texture* texture, int format);
    void SetAlphaTexture(Texture* texture) { mAlphaTexture = texture; }  // 0x800D8C0C
    void AddCommand(TextureCompositeCommand* command) { mCommands.push_back(command); }  // 0x800D8894
    int IsFinished() const { return mIsFinished; }  // inlined in CompositeIntensityTintMulti::IsComposited

private:
    // Not in the game: the drawing and the conversion of Render.
    void Compose();

    int mIsFinished;                                   // +0x04
    int mFormat;                                       // +0x08
    Texture* mTexture;                                 // +0x0C
    Texture* mAlphaTexture;                            // +0x10: I4, replaces the alpha for CMPR
    std::vector<TextureCompositeCommand*> mCommands;  // +0x14: owned, deleted after the drawing
};

}  // namespace atn

#endif  // ATN_TEXTURECOMPOSITE_H
