#pragma once
#ifndef ATN_COLLICAPSULE_H
#define ATN_COLLICAPSULE_H
#include "atn/ColliBase.h"

namespace atn {
class ColliCapsule : public ColliBase {
public:
    virtual int CollideSphere(ColliResult* entry, int count, Sphere* query,
                         unsigned int mask, unsigned int attribute);
    virtual int CollideSegment(ColliResult* entry, int count, Segment* query,
                         unsigned int mask, unsigned int attribute);
    virtual int CollideCapsule(ColliResult* entry, int count, Capsule* query,
                         unsigned int mask, unsigned int attribute);
    virtual void Draw(int unused1, int color, int attrColor, int unused2);
    virtual void UpdateGridPos(const ColliVec* vec);

    // Inlined, the names are descriptive.
    const Vector3& GetStart() const { return mShape.mStart; }
    const Vector3& GetEnd() const { return mShape.mEnd; }
    const Capsule& GetShape() const { return mShape; }  // 0x80315644, weak
    float GetRadius() const { return mShape.mRadius; }
    void Set(const Vector3& start, const Vector3& end, float radius) {
        mShape.mStart = start;
        mShape.mEnd = end;
        mShape.mRadius = radius;
    }

    // Public: the code of Em205Ogre::UpdateDamageSphere is only the same with a direct access.
    Capsule mShape;  // +0x3C
};
}  // namespace atn
#endif  // ATN_COLLICAPSULE_H
