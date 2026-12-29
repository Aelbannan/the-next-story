#ifndef ATN_D2A_TEXTURE_H
#define ATN_D2A_TEXTURE_H

#include "atn/D2A_Common.h"
#include "atn/Texture.h"
#include "atn/Vector4.h"

namespace atn {

// Picture of a layout, with an optional mask.
class D2A_Texture : public D2A_Common {
public:
    // Bits of mFlags of a texture. Names descriptive.
    enum {
        FLAG_ROTATE = 1,  // drawn with DrawD2UVRotate
        FLAG_MASK = 8     // mMask is used
    };
    D2A_Texture(D2A_Data* data, int index);  // 0x801F94F4
    virtual ~D2A_Texture();
    virtual void AddVariables();
    virtual void Slot2();
    virtual void Update();
    virtual void Draw();
    virtual int IsLoading();
    virtual void Slot6();

    // Load the texture with the name at the end of the path; its directory and extension are not used. Without load,
    // which is always 1, nothing is loaded.
    int LoadTexture(const char* file, int load);  // 0x801FD5A0, name descriptive: the picture
    int LoadMask(const char* file, int load);     // 0x801FDA20, name descriptive
    void GetRect(Vector4* uv, Vector4* maskUv);   // 0x801F9E70: parts of the two textures that are drawn

    d2a::VarUv mUv;                // +0x12C
    d2a::VarUv mMaskUv;            // +0x160
    Texture mTexture;              // +0x194
    Texture mMask;                 // +0x1C4: used if mFlags has the bit 8
    D2AFormula mUvFormulas[4];      // +0x1F4
    D2AFormula mMaskUvFormulas[4];  // +0x204
};

} // namespace atn

#endif // ATN_D2A_TEXTURE_H
