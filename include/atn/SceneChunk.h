#ifndef ATN_SCENECHUNK_H
#define ATN_SCENECHUNK_H

#include "atn/ChunkFile.h"
#include "atn/AnimationChunk.h"
#include "atn/Light.h"

namespace atn {

// Parts of a scene file with values over the time.
// LightChunk is in LastWorld_tools.rso, the other names are descriptive.
struct CameraChunk {
    ChunkHeader mHeader;      // +0x00
    tns::OffsetPtr<const char> mName;        // +0x10
    tns::BE<int> mHasTarget;           // +0x14: 1 with a target and a roll, otherwise a rotation (0x80477A80)
    tns::BE<int> mIsPerspective;       // +0x18: 1 for a perspective camera (0x80477B74)
    tns::BE<int> mUnk1C;               // +0x1C, never used
    AnimationCurve mCurves[15];  // +0x20
};

struct LightChunk {
    ChunkHeader mHeader;      // +0x00
    tns::OffsetPtr<const char> mName;        // +0x10
    tns::BE<LightType> mType;          // +0x14: Light::mType (0x800790AC)
    // Never used. Not an array: a GXSpotFn and a GXDistAttnFn are among them, in this order (they stand behind
    // LightType in the debug symbols of LastWorld_tools.rso); which two is open.
    tns::BE<int> mUnk18;               // +0x18
    tns::BE<int> mUnk1C;               // +0x1C
    tns::BE<int> mUnk20;               // +0x20
    tns::BE<int> mUnk24;               // +0x24
    AnimationCurve mCurves[17];  // +0x28
};

// Read by Scene::InitFromFile.
struct AmbientLightChunk {
    ChunkHeader mHeader;     // +0x00
    tns::OffsetPtr<const char> mName;       // +0x10
    tns::BE<int> mUnk14;              // +0x14, never used
    AnimationCurve mCurves[4];  // +0x18: red, green, blue and alpha from 0 to 255 (0x800C22FC)
};

// Content of a scene file. The names are descriptive.
struct SceneChunk {
    ChunkHeader mHeader;    // +0x00
    tns::BE<int> mCameraNum;         // +0x10
    tns::OffsetPtr<tns::OffsetPtr<CameraChunk>> mCameras;  // +0x14
    tns::BE<int> mAmbientLightNum;   // +0x18
    tns::OffsetPtr<tns::OffsetPtr<AmbientLightChunk>> mAmbientLights;  // +0x1C
    tns::BE<int> mLightNum;          // +0x20
    tns::OffsetPtr<tns::OffsetPtr<LightChunk>> mLights;   // +0x24
};

static_assert(sizeof(CameraChunk) == 0xD4, "layout of the file");
static_assert(sizeof(LightChunk) == 0xF4, "layout of the file");
static_assert(sizeof(AmbientLightChunk) == 0x48, "layout of the file");
static_assert(sizeof(SceneChunk) == 0x28, "layout of the file");

} // namespace atn

#endif // ATN_SCENECHUNK_H
