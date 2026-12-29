#pragma once
#ifndef ATN_FRUSTUM_H
#define ATN_FRUSTUM_H

#include <float.h>
#include <math.h>

#include "atn/AABB.h"
#include "atn/Matrix3x4.h"
#include "atn/Vector3.h"

namespace atn {

struct Segment;

// Names from LastWorld_tools.rso: atn::Plane2, atn::Frustum. The member names are descriptive.

// sizeof 0x10.
class Plane2 {
public:
    Plane2() {}
    Plane2(const Vector3& normal, float distance) : mNormal(normal), mDistance(distance) {}  // inlined in Scene::Scene
    Plane2(const Vector3& normal, const Vector3& point) {
        float d = -(point.x * normal.x + point.y * normal.y + point.z * normal.z);
        mNormal.Set(normal.x, normal.y, normal.z);
        mDistance = d;
    }

    // Plane through three points. Inlined in 0x8004F5B8, the name is descriptive.
    void Set(const Vector3& point0, const Vector3& point1, const Vector3& point2) {
        Vector3 edge1 = point1 - point0;
        Vector3 edge2 = point2 - point0;
        Vector3 normal = edge1.Cross(edge2);
        mNormal = normal.GetNormalize();
        mDistance = -mNormal.Dot(point0);
    }

    // Distance of the point from the plane, negative behind it. The name is descriptive.
    float GetSide(const Vector3& point) const {
        return mNormal.x * point.x + mNormal.y * point.y + mNormal.z * point.z + mDistance;
    }

    // Where the line crosses the plane, infinite if it is parallel. The name is descriptive.
    Vector3 GetIntersection(const Vector3& start, const Vector3& end) const;

    Vector3 mNormal;  // +0x00
    float mDistance;  // +0x0C, -(normal . point) (0x8004F87C)
};

// View volume of a camera, sizeof 0xF4. Filled by 0x8004F50C (perspective: matrix, angle, aspect, near, far) and
// 0x8004F5B8 (matrix, orthographic flag, six distances).
class Frustum {
public:
    // Perspective from the full angle in y direction.
    // 0x8004F50C, name descriptive
    void SetPerspective(const Matrix3x4& matrix, float angle, float aspect, float near, float far);
    // The four distances belong to the near plane; farScale is the size of the far plane in relation to it.
    void Set(const Matrix3x4& matrix, int isOrtho, float top, float bottom, float left, float right, float near,
             float far, float farScale);  // 0x8004F5B8, name descriptive
    // Is the shape at least partly inside. TestBox returns 2 if all of the box is inside and 1 for a part.
    int IsInside(const Sphere& sphere) const;     // 0x8004FF58, name descriptive
    int TestBox(const AABB& box) const;           // 0x800500FC, name descriptive
    int IsVisible(const AABB& box) const;         // 0x800502A8, name descriptive
    // 0x80050420, name descriptive: cuts the line at the planes, false if nothing is left of it.
    bool ClipSegment(const Segment& line, Segment* result) const;

    Matrix3x4 mMtx;          // +0x00, view matrix
    int mOrtho;              // +0x30, 0 = perspective
    float mNear;             // +0x34, stored negated
    float mFar;              // +0x38, stored negated
    // +0x3C, side planes in view space (0x8004F738, 0x8004F7DC); the normals point outwards, orthographic inwards
    Plane2 mViewPlanes[4];
    AABB mBounds;            // +0x7C, box around the eight corners in world space (0x8004FAD8)
    Plane2 mWorldPlanes[6];  // +0x94, planes in world space, the normals point outwards
};

}  // namespace atn

#endif  // ATN_FRUSTUM_H
