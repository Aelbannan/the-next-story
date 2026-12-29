#pragma once
#ifndef ATN_AABB_H
#define ATN_AABB_H

#include "atn/Matrix3x4.h"
#include "atn/Sphere.h"
#include "atn/Vector3.h"

#include <revolution/MTX.h>

namespace atn {

// Smaller and larger components of v and of a box so far. The name is descriptive.
inline void MinMax(register Vector3* outMin, register Vector3* outMax,
                   register const Vector3* src, register const Vector3* min,
                   register const Vector3* max) {
    // Everything is read before the first write, because the arguments may be the same objects.
    const Vector3 v(*src);
    const Vector3 lo(*min);
    const Vector3 hi(*max);
    outMin->Set(v.x >= lo.x ? lo.x : v.x, v.y >= lo.y ? lo.y : v.y, v.z >= lo.z ? lo.z : v.z);
    outMax->Set(v.x >= hi.x ? v.x : hi.x, v.y >= hi.y ? v.y : hi.y, v.z >= hi.z ? v.z : hi.z);
}

// Smaller and larger components of two vectors.
inline void MinVector(register Vector3* out, register const Vector3* a, register const Vector3* b) {
    out->Set(a->x >= b->x ? b->x : a->x, a->y >= b->y ? b->y : a->y, a->z >= b->z ? b->z : a->z);
}

inline void MaxVector(register Vector3* out, register const Vector3* a, register const Vector3* b) {
    out->Set(a->x >= b->x ? a->x : b->x, a->y >= b->y ? a->y : b->y, a->z >= b->z ? a->z : b->z);
}

// sizeof 0x18 (AABBTree node 0x80045D7C, union 0x80070C98, volume 0x8006FDD8).
class AABB {
public:
    AABB() {}
    AABB(const AABB& other) { *this = other; }  // inlined in MiniMapTask::ParseTable

    // Do the two boxes touch. Inlined in Frustum::TestBox, the name is descriptive.
    bool IsCrossing(const AABB& box) const {
        if (box.mMin.x > mMax.x || mMin.x > box.mMax.x || box.mMin.y > mMax.y || mMin.y > box.mMax.y ||
            box.mMin.z > mMax.z || mMin.z > box.mMax.z) {
            return false;
        }
        return true;
    }

    Vector3 GetCenter() const { return (mMax - mMin) * 0.5f + mMin; }  // inlined in GetScaled, the name is descriptive

    void SetPoints(const Vector3* points, int num);  // 0x8004F45C, name descriptive: box around the points
    // 0x8006FAB0, name descriptive: does the line cross the box in front of its origin. distance is measured in lengths
    // of the direction.
    bool HitRay(float* distance, const Vector3& origin, const Vector3& direction) const;
    float GetVolume() const;                       // 0x8006FDD8, name descriptive
    void DrawEdges(unsigned int color) const;      // 0x8006FE08, name descriptive
    // 0x8006FEBC, name descriptive: box in world space to box on the screen
    AABB ProjectWorldToScreen() const;
    AABB ProjectViewToScreen() const;              // 0x800704DC, name descriptive: the same from view space
    // 0x800709F4, name descriptive: whether the center of the sphere is in the box
    bool IsCenterInside(const Sphere& sphere) const;
    // 0x80070A70, name descriptive: whether a corner of the other box is in this one
    bool IsCornerInside(const AABB& box) const;
    AABB GetScaled(float scale) const;             // 0x80070B60, name descriptive: scaled around its center
    AABB GetUnion(const AABB& box) const;          // 0x80070C98, name descriptive: box around both
    // weak at 0x8008F5F8, name descriptive: box around the transformed box
    AABB GetTransformed(const Matrix3x4& matrix) const;

    // Inlined eight times in AABB::GetTransformed; the numbers of the corners give the order of its table.
    // The name is descriptive.
    Vector3 GetCorner(int no) const {
        return Vector3(no & 1 ? mMin.x : mMax.x, no & 2 ? mMin.y : mMax.y, no & 4 ? mMin.z : mMax.z);
    }
    Vector3 mMin;  // +0x00
    Vector3 mMax;  // +0x0C
};

inline AABB AABB::GetTransformed(const Matrix3x4& matrix) const {
    Vector3 corners[8];
    corners[0] = GetCorner(0);
    corners[1] = GetCorner(1);
    corners[2] = GetCorner(2);
    corners[3] = GetCorner(3);
    corners[4] = GetCorner(4);
    corners[5] = GetCorner(5);
    corners[6] = GetCorner(6);
    corners[7] = GetCorner(7);
    PSMTXMultVecArray(matrix.m, (const Vec*)corners, (Vec*)corners, 8);
    Vector3 max = corners[0];
    Vector3 min = corners[0];
    MinMax(&min, &max, &corners[1], &min, &max);
    MinMax(&min, &max, &corners[2], &min, &max);
    MinMax(&min, &max, &corners[3], &min, &max);
    MinMax(&min, &max, &corners[4], &min, &max);
    MinMax(&min, &max, &corners[5], &min, &max);
    MinMax(&min, &max, &corners[6], &min, &max);
    MinMax(&min, &max, &corners[7], &min, &max);
    AABB result;
    result.mMin = min;
    result.mMax = max;
    return result;
}

}  // namespace atn

#endif  // ATN_AABB_H
