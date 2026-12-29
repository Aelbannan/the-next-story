#pragma once
#ifndef ATN_COLLIBOX_H
#define ATN_COLLIBOX_H
#include "atn/ColliBase.h"
#include "atn/Matrix3x4.h"

namespace atn {
// Box with any position and rotation, sizeof 0x3C. The twelve triangles of ColliBox are its sides.
struct Box {
    Vector3 mHalfSize;  // +0x00
    Matrix3x4 mMatrix;  // +0x0C
};
// sizeof 0x40, filled by ColliBox::SetTriangle.
struct Triangle {
    Vector3 mVertex0;    // +0x00
    Vector3 mVertex1;    // +0x0C
    Vector3 mVertex2;    // +0x18
    Vector3 mNormal;     // +0x24, length 1
    Vector3 mCenter;     // +0x30
    float mRadius;       // +0x3C, distance of the center from the first vertex
};

class ColliBox : public ColliBase {
public:
    ColliBox() : ColliBase(2) {}
    virtual int CollideSphere(ColliResult* entry, int count, Sphere* query,
                         unsigned int mask, unsigned int attribute);
    virtual int CollideSegment(ColliResult* entry, int count, Segment* query,
                         unsigned int mask, unsigned int attribute);
    virtual int CollideCapsule(ColliResult* entry, int count, Capsule* query,
                         unsigned int mask, unsigned int attribute);
    virtual void Draw(int unused1, int color, int attrColor, int unused2);
    virtual void UpdateGridPos(const ColliVec* vec);

    // 0x800575BC, name descriptive
    void SetBox(const Vector3& position, const Vector3& rotation, const Vector3& halfSize);
    void CreateTriangles();  // 0x800577D8, name descriptive: makes the triangles from the box
    void SetTriangle(Triangle* triangle, const Vector3& vertex0, const Vector3& vertex1,
                     const Vector3& vertex2);  // 0x80057A78, name descriptive

    // Inlined in gmk::OnOff::UpdateCollision; the name is descriptive.
    void SetShape(const Box& shape) {
        mShape = shape;
        CreateTriangles();
    }
    // Inlined in 0x8042C780; the name is descriptive.
    const Box& GetShape() const { return mShape; }

private:
    Box mShape;           // +0x3C
    Triangle mParts[12];  // +0x78
};
}  // namespace atn
#endif  // ATN_COLLIBOX_H
