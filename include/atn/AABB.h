#pragma once
#ifndef ATN_AABB_H
#define ATN_AABB_H

#include "atn/Matrix3x4.h"
#include "atn/Sphere.h"
#include "atn/Vector3.h"

#include <revolution/MTX.h>

namespace atn {

// Smaller and larger components of v and of a box so far. Inline asm: the seven copies in AABB::GetTransformed use
// these fixed registers. The name is descriptive.
inline void MinMax(register Vector3* outMin, register Vector3* outMax,
                   register const Vector3* src, register const Vector3* min,
                   register const Vector3* max) {
    asm {
        psq_lu f0, 0(src), 0, 0
        lfs f1, 8(src)
        psq_lu f2, 0(min), 0, 0
        lfs f3, 8(min)
        psq_lu f4, 0(max), 0, 0
        lfs f5, 8(max)
        ps_sub f6, f0, f2
        fsub f7, f1, f3
        ps_sub f8, f0, f4
        fsub f9, f1, f5
        ps_sel f6, f6, f2, f0
        fsel f7, f7, f3, f1
        ps_sel f8, f8, f0, f4
        fsel f9, f9, f1, f5
        psq_stu f6, 0(outMin), 0, 0
        stfs f7, 8(outMin)
        psq_stu f8, 0(outMax), 0, 0
        stfs f9, 8(outMax)
    }
}

// Smaller and larger components of two vectors. Inline asm: the copies of MinMax in the game use fixed registers too.
inline void MinVector(register Vector3* out, register const Vector3* a, register const Vector3* b) {
    asm {
        psq_lu f0, 0(a), 0, 0
        lfs f1, 8(a)
        psq_lu f2, 0(b), 0, 0
        lfs f3, 8(b)
        ps_sub f4, f0, f2
        fsub f5, f1, f3
        ps_sel f6, f4, f2, f0
        fsel f7, f5, f3, f1
        psq_stu f6, 0(out), 0, 0
        stfs f7, 8(out)
    }
}

inline void MaxVector(register Vector3* out, register const Vector3* a, register const Vector3* b) {
    asm {
        psq_lu f0, 0(a), 0, 0
        lfs f1, 8(a)
        psq_lu f2, 0(b), 0, 0
        lfs f3, 8(b)
        ps_sub f4, f0, f2
        fsub f5, f1, f3
        ps_sel f6, f4, f0, f2
        fsel f7, f5, f1, f3
        psq_stu f6, 0(out), 0, 0
        stfs f7, 8(out)
    }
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
