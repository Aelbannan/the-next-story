#pragma once
#ifndef ATN_LENSFLARE_H
#define ATN_LENSFLARE_H

#include "atn/Color.h"
#include "atn/IRender.h"
#include "atn/MindowsScopePtr.h"
#include "atn/SimpleArray.h"
#include "atn/Texture.h"
#include "atn/Vector3.h"

namespace atn {

// Constructor 0x80077160.
// Member names without a source in their comment are descriptive.
class LensFlare : public IRender {
public:
    // One light spot of the flare, sizeof 0x1C, constructor 0x80077418. The name is descriptive.
    struct Element {
        Element() {}

        int mType;        // +0x00, "Type"
        float mSize;      // +0x04, "Size"
        float mPosition;  // +0x08, "Position"
        Color mColor;     // +0x0C, "Color"
    };

    LensFlare(int type, int count, const Vector3& position, float radius);  // 0x80077160
    virtual ~LensFlare();                                                   // slot 0, 0x8007741C
    virtual void Render(RenderManager* render);                             // slot 2, 0x80077548
    virtual int IsShadowVisible(const Matrix3x4* matrix, const Vector3* position, const Frustum* frustum, AABB* box);
    virtual void Prerender(RenderManager* render);

    int IsLoading();  // 0x800774D4, name descriptive
    void Draw();      // 0x80077534, name descriptive: adds it to LAYER_2D_EFFECT

private:
    // 0x8007786C, name descriptive: a quarter of the texture, mirrored to all four sides of the center
    static void DrawFlare(const Vector3& center, const Vector3& axisV, const Vector3& axisU, const Color& color);
    void DrawFlares(float rate);  // 0x80078938, name descriptive

public:
    int mType;                  // +0x04: 1: Render sets mPosition to the direction of the first light
    Vector3 mPosition;          // +0x08
    float mRadius;              // +0x14
    SimpleArray<Element> mFlares;  // +0x18
    Texture mTextures[6];       // +0x20
    MindowsScopePtr mMindows;   // +0x140
};

}  // namespace atn

#endif  // ATN_LENSFLARE_H
