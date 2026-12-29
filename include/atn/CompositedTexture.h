#pragma once
#ifndef ATN_COMPOSITEDTEXTURE_H
#define ATN_COMPOSITEDTEXTURE_H

#include "atn/Color.h"
#include "atn/CompositeIntensityTintMulti.h"
#include "atn/Texture.h"
#include "std/list.h"

namespace atn {

// A texture made by CompositeIntensityTintMulti, shared by all users with the same masks and colors, sizeof 0x1BC.
// The class name is in LastWorld_tools.rso, those of the members and methods are descriptive.
class CompositedTexture {
public:
    // What a texture is made of, sizeof 0x188.
    struct Key {
        struct Mask {
            unsigned int mName;  // +0x00: CRC-32
            Color mColors[3];    // +0x04
            int mEnabled[3];     // +0x34
        };

        Key(const char* name, const CompositeIntensityTintMulti::Mask* masks, int maskNum);  // 0x800D81CC
        bool operator==(const Key& other) const;                                             // 0x800D82BC

        unsigned int mName;  // +0x00: CRC-32
        int mMaskNum;        // +0x04
        Mask mMasks[6];      // +0x08
    };

    CompositedTexture(const char* name, const CompositeIntensityTintMulti::Mask* masks, int maskNum)
        : mReferenceNum(0), mKey(name, masks, maskNum) {}

    void AddReference();  // 0x800D8448
    void Release();       // 0x800D8458: also deletes the textures that nothing refers to

    int mReferenceNum;  // +0x000
    Key mKey;           // +0x004
    Texture mTexture;   // +0x18C
};

// All composited textures, sizeof 0xC. The name is descriptive.
class CompositedTextureList {
public:
    // Always inlined, the object is at 0x807C77F4.
    static CompositedTextureList* GetInstance() {
        static CompositedTextureList instance;
        return &instance;
    }

    // 0x800D8624: null if there is none
    CompositedTexture* Find(const char* name, const CompositeIntensityTintMulti::Mask* masks, int maskNum);
    // 0x800D8698
    CompositedTexture* Create(const char* name, const CompositeIntensityTintMulti::Mask* masks, int maskNum);
    // Inlined in CompositedTexture::Release.
    void DeleteUnused() {
        std::list<CompositedTexture*>::iterator end = mTextures.end();
        for (std::list<CompositedTexture*>::iterator it = mTextures.begin(); it != end;) {
            CompositedTexture* texture = *it;
            if (texture->mReferenceNum == 0) {
                delete texture;
                it = mTextures.erase(it);
            } else {
                ++it;
            }
        }
    }

private:
    std::list<CompositedTexture*> mTextures;  // +0x00
};

}  // namespace atn

#endif  // ATN_COMPOSITEDTEXTURE_H
