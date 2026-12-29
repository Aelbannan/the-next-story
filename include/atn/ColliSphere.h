#pragma once
#ifndef ATN_COLLISPHERE_H
#define ATN_COLLISPHERE_H
#include "atn/ColliBase.h"

namespace atn {
class ColliSphere : public ColliBase {
public:
    ColliSphere() : ColliBase(0) {}
    virtual int CollideSphere(ColliResult* entry, int count, Sphere* query,
                         unsigned int mask, unsigned int attribute);
    virtual int CollideSegment(ColliResult* entry, int count, Segment* query,
                         unsigned int mask, unsigned int attribute);
    virtual int CollideCapsule(ColliResult* entry, int count, Capsule* query,
                         unsigned int mask, unsigned int attribute);
    virtual void Draw(int unused1, int color, int attrColor, int unused2);
    virtual void UpdateGridPos(const ColliVec* vec);

    void Set(const Vector3& center, float radius) {  // inlined in Em002_02SkeltonKing::Query
        mShape.mCenter = center;
        mShape.mRadius = radius;
    }
    void SetShape(const Sphere& shape) { mShape = shape; }
    const Sphere& GetShape() const { return mShape; }
    Sphere& GetShape() { return mShape; }  // gives the debug menu its pointers (0x8041B1D8)
    const Vector3& GetCenter() const { return mShape.mCenter; }
    float GetRadius() const { return mShape.mRadius; }  // 0x805A5150

private:
    Sphere mShape;  // +0x3C
};

}  // namespace atn
#endif  // ATN_COLLISPHERE_H
