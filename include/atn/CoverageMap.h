#pragma once
#ifndef ATN_COVERAGEMAP_H
#define ATN_COVERAGEMAP_H

#include "atn/Texture.h"
#include "atn/SimpleArray.h"
#include "atn/Vector2.h"
#include "atn/Vector3.h"

namespace atn {

// Projected texture of a light that moves, turns and changes its picture. sizeof 0x50. The class name is in
// LastWorld_tools.rso (__as__Q23atn11CoverageMapFRCQ23atn11CoverageMap); it is this class by the word COVERAGEMAP of
// the map file, which sets Scene::mCoverageMap. Used by gmk::CharaLight, gmk::RoomLight, gmk::Fireworks and the map
// (0x8047CF7C, 0x8049F4F4). The destructor is always inlined: it only destroys the array.
// Member names without a source in their comment are descriptive.
class CoverageMap {
public:
    // Values of mBlendMode. Names from the texts of the map files.
    enum {
        BLEND_MUL = 0, BLEND_MUL2 = 1, BLEND_MUL4 = 2, BLEND_ADD = 3, BLEND_ADDBIAS = 4, BLEND_SUB = 5,
        BLEND_SUBBIAS = 6
    };
    CoverageMap();                     // 0x800C16C0
    CoverageMap(const char* texture);  // 0x800C1720

    void LoadTexture(const char* texture);  // 0x800C1814, name descriptive: loads one texture
    // 0x800C18BC, name descriptive: adds the two speeds and goes to the next texture
    void Update();
    bool IsLoading();                       // 0x800C1990, name descriptive: is one of the textures loading

    int mBlendMode;               // +0x00, BLEND_
    Vector2 mCenter;              // +0x04, position, moved by mSpeed
    Vector2 mSize;                // +0x0C
    Vector2 mSpeed;               // +0x14, added to mCenter every frame
    float mAngle;                 // +0x1C, angle in degrees, kept from -180 to 180
    float mAngleSpeed;            // +0x20, added to mAngle every frame
    Vector3 mDirection;           // +0x24
    Vector3 mOffset;              // +0x30, copied as a vector by CoverageMap::operator=
    SimpleArray<Texture> mTextures;  // +0x3C
    int mTextureNo;               // +0x44, texture shown now
    int mFrameRate;               // +0x48, frames for one texture, 0 to keep the first
    int mTimer;                   // +0x4C
};

}  // namespace atn

#endif  // ATN_COVERAGEMAP_H
