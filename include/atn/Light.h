#pragma once
#ifndef ATN_LIGHT_H
#define ATN_LIGHT_H

#include <revolution/GX.h>

#include "atn/Color.h"
#include "atn/Vector3.h"

namespace atn {

class Matrix3x4;
class MindowsFolder;
struct LightChunk;

// Kind of a light. The name is in LastWorld_tools.rso, whose debug symbols have it behind LightChunk; the names of the
// constants are descriptive from the functions that set them.
enum LightType {
    LIGHT_TYPE_DIRECTIONAL = 1,
    LIGHT_TYPE_SPOT = 2,
    LIGHT_TYPE_POINT = 3,
    LIGHT_TYPE_NONE = 4
};

// Light of a scene, sizeof 0x44. The class, the constructor and the four accessors are in LastWorld_tools.rso.
// Member names without a source in their comment are descriptive.
class Light {
public:
    Light();  // 0x80079044: black, direction (0, 1, 0), LIGHT_TYPE_NONE
    explicit Light(LightChunk* chunk);  // 0x80079090: takes the values at frame 0 (0x80477C94)

    // Makes it a LIGHT_TYPE_DIRECTIONAL; the position becomes -9999 times the direction. The name is descriptive.
    void SetDirectional(const Vector3& direction, const Color& color);  // 0x800790D0

    // 0x800791B4, name descriptive: point light
    void SetPoint(const Vector3& position, float radius, const Color& color);
    void SetSpot(const Vector3& position, const Vector3& direction, float radius, float angle,
                 const Color& color);  // 0x80079210, name descriptive: spot light
    void SetFrame(float frame);  // 0x80079280, name descriptive: takes the values at a frame from the scene file

    const Vector3& GetDirection() const { return mDirection; }                    // 0x8047CDFC
    void SetDirection(const Vector3& direction) { mDirection = direction; }       // 0x8047CDE8
    const Color& GetColor() const { return mColor; }                              // 0x8047CE28
    void SetColor(const Color& color) { mColor = color; }                         // 0x8047CE04
    void DrawDebug();  // 0x800795DC, name descriptive: draws it for the debug menu
    // 0x800798D8, name descriptive: coefficients for the distance, the same as in GXInitLightDistAttn.
    void CalcAttenuation(float* a0, float* a1, float* a2) const;
    // Removed by the linker, see the source.
    void CalcSpotAttenuation(int spotFn, float* a0, float* a1, float* a2) const;
    // 0x80079994, name descriptive: makes the light object of GX
    void CreateLightObj(GXLightObj* object, const Matrix3x4& view) const;
    float GetRadius() const { return mRadius; }  // inlined in Light::DrawDebug
    void AddMindows(MindowsFolder* folder);  // 0x80079BC8, name descriptive: adds the values to a debug folder

    LightChunk* mChunk;  // +0x00: 0 if the light is not from a scene file
    LightType mType;     // +0x04
    Vector3 mPosition;   // +0x08
    Vector3 mDirection;  // +0x14
    GXDistAttnFn mDistAttnFn;  // +0x20
    float mRadius;       // +0x24: "Radius" or "Length" in the debug menu
    // Copied one by one at 0x8052E984; the default constructor does not set these three.
    float mRadius2;      // +0x28: "Radius2" or "Length2" in the debug menu, reference distance of GXInitLightDistAttn
    float mRefBrightness;  // +0x2C: reference brightness of GXInitLightDistAttn
    float mAngle;        // +0x30: "Angle" in the debug menu, in degrees
    Color mColor;        // +0x34
};

}  // namespace atn

#endif  // ATN_LIGHT_H
