#pragma once
#ifndef ATN_RAIN_H
#define ATN_RAIN_H

#include "atn/AABB.h"
#include "atn/Color.h"
#include "atn/IRender.h"
#include "atn/MathUtil.h"
#include "atn/SimpleVector.h"

namespace atn {

class MindowsFolder;

// Constructor 0x800B1B28.
// Member names without a source in their comment are descriptive.
class Rain : public IRender {
public:
    // One drop, sizeof 0x18, constructor 0x800B23C4 (empty). The name is descriptive.
    struct Drop {
        Drop() {}

        Vector3 mPosition;  // +0x00
        float mSpeed;       // +0x0C
        float mGroundY;     // +0x10
        float mLength;      // +0x14
    };

    Rain();                                      // 0x800B1B28
    virtual ~Rain();                             // slot 0, 0x800B1BAC
    virtual void Render(RenderManager* render);  // slot 2, 0x800B1C30
    virtual int IsShadowVisible(const Matrix3x4* matrix, const Vector3* position, const Frustum* frustum,
                        AABB* box);               // slot 3, 0x800B2E18
    virtual void Prerender(RenderManager* render);  // slot 4, 0x800B2E28
    void Draw();                                  // 0x800B1C1C, name descriptive: adds it to LAYER_3D_ALPHA
    void DrawDrops(RenderManager* render);        // 0x800B1C44, name descriptive
    void CreateDrops();                           // 0x800B2180, name descriptive: creates the drops
    void AddMindows(MindowsFolder* folder);       // 0x800B23C8, name descriptive
    // 0x800B257C, name descriptive: lets a drop begin at the top or anywhere above the ground
    void InitDrop(Drop* drop, bool isRandomHeight);
    void Blend(const Rain* from, const Rain* to, float rate);  // 0x800B28F8, name descriptive
    void Update();  // 0x800B2D2C, name descriptive
    // Inlined in MapPartsRain::SetTask and MapTask::Query; the name is descriptive.
    void SetCount(int count) { mCount = Clamp(count, 0, 0x1000); }

public:
    int mUnk04;                  // +0x04, not set by the constructor, never used
    SimpleVector<Drop> mDrops;   // +0x08
    Vector3 mDirection;          // +0x14
    Color mColor;                // +0x20
    AABB mBox;                   // +0x30, "Area Min" and "Area Max": where the drops fall
    int mCount;                  // +0x48, -1
    float mMinSpd;               // +0x4C, 3
    float mMaxSpd;               // +0x50, 5
    float mSize;                 // +0x54, 2.5
    float mLength;               // +0x58, 2.5
    float mLengthV;              // +0x5C, 1
};

}  // namespace atn

#endif  // ATN_RAIN_H
