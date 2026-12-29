#pragma once
#ifndef ATN_COMPOSITEDTEXTUREHANDLE_H
#define ATN_COMPOSITEDTEXTUREHANDLE_H

namespace atn {

class CompositedTexture;
class Texture;

// Counted reference to a CompositedTexture, sizeof 4. The names of the two classes are in LastWorld_tools.rso, those
// of the methods are descriptive.
class CompositedTextureHandle {
public:
    CompositedTextureHandle();       // 0x800D87A4
    void AddReference() const;       // 0x800D87B0, name descriptive
    void Release();                  // 0x800D87C4, name descriptive: gives the reference back
    Texture* GetResult() const;      // 0x800D8808, name descriptive

    CompositedTexture* GetTexture() const { return mTexture; }
    CompositedTextureHandle& operator=(const CompositedTextureHandle& other) {  // inlined in 0x80095750
        other.AddReference();
        mTexture = other.mTexture;
        return *this;
    }

    CompositedTexture* mTexture;  // +0x00
};

}  // namespace atn

#endif  // ATN_COMPOSITEDTEXTUREHANDLE_H
