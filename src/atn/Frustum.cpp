#include "atn/Frustum.h"

#include <math.h>

#include "atn/AABB.h"
#include "atn/ColliUtil.h"
#include "atn/MatrixUtil.h"
#include "tns/widescreen.hpp"

// The view volume of a camera. It has its own constant pool (0x80880930-0x80880940), which starts again with constants
// that ColliList already has.
namespace atn {

void AABB::SetPoints(const Vector3* points, int num) {
    mMin = points[0];
    mMax = points[0];
    for (int i = 1; i < num; i++) {
        if (points[i].x < mMin.x) {
            mMin.x = points[i].x;
        } else if (points[i].x > mMax.x) {
            mMax.x = points[i].x;
        }
        if (points[i].y < mMin.y) {
            mMin.y = points[i].y;
        } else if (points[i].y > mMax.y) {
            mMax.y = points[i].y;
        }
        if (points[i].z < mMin.z) {
            mMin.z = points[i].z;
        } else if (points[i].z > mMax.z) {
            mMax.z = points[i].z;
        }
    }
}

void Frustum::SetPerspective(const Matrix3x4& matrix, float angle, float aspect, float near, float far) {
    float slope = (float)tan(0.5f * angle);
    float top = slope * near;
    float right = top * aspect;
    // As C_MTXPerspective
    const tns::config::ViewExtent extent = tns::config::getViewExtent();
    right *= extent.x;
    top *= extent.y;
    Set(matrix, 0, top, -top, -right, right, near, far, far / near);
}

void Frustum::Set(const Matrix3x4& matrix, int isOrtho, float top, float bottom, float left, float right,
                  float near, float far, float farScale) {
    Matrix3x4 inverse = GetInverse(matrix);
    mMtx = matrix;
    Vector3 origin(0.0f, 0.0f, 0.0f);
    Vector3 corners[8];
    corners[0].Set(left, top, -near);
    corners[1].Set(right, top, -near);
    corners[2].Set(right, bottom, -near);
    corners[3].Set(left, bottom, -near);
    corners[4].Set(farScale * left, farScale * top, -far);
    corners[5].Set(farScale * right, farScale * top, -far);
    corners[6].Set(farScale * right, farScale * bottom, -far);
    corners[7].Set(farScale * left, farScale * bottom, -far);
    mNear = -near;
    mFar = -far;
    mOrtho = isOrtho;
    if (isOrtho) {
        mViewPlanes[0].mNormal = Vector3(1.0f, 0.0f, 0.0f);
        mViewPlanes[0].mDistance = -left;
        mViewPlanes[1].mNormal = Vector3(-1.0f, 0.0f, 0.0f);
        mViewPlanes[1].mDistance = right;
        mViewPlanes[2].mNormal = Vector3(0.0f, -1.0f, 0.0f);
        mViewPlanes[2].mDistance = top;
        mViewPlanes[3].mNormal = Vector3(0.0f, 1.0f, 0.0f);
        mViewPlanes[3].mDistance = -bottom;
    } else {
        mViewPlanes[0].Set(origin, corners[0], corners[3]);
        mViewPlanes[1].Set(origin, corners[2], corners[1]);
        mViewPlanes[2].Set(origin, corners[1], corners[0]);
        mViewPlanes[3].Set(origin, corners[3], corners[2]);
    }
    for (int i = 0; i < 8; i++) {
        corners[i].Transform(inverse);
    }
    origin.Transform(inverse);
    mBounds.SetPoints(corners, 8);
    // BUG: the sides go through the origin in the orthographic case too, where they have to be parallel.
    mWorldPlanes[0].Set(origin, corners[0], corners[3]);
    mWorldPlanes[1].Set(origin, corners[2], corners[1]);
    mWorldPlanes[2].Set(corners[0], corners[2], corners[1]);
    mWorldPlanes[3].Set(corners[4], corners[6], corners[7]);
    mWorldPlanes[4].Set(origin, corners[1], corners[0]);
    mWorldPlanes[5].Set(origin, corners[3], corners[2]);
}

int Frustum::IsInside(const Sphere& sphere) const {
    Vector3 center = sphere.mCenter;
    center.Transform(mMtx);
    if (center.z - sphere.mRadius > mNear) {
        return 0;
    }
    if (center.z + sphere.mRadius < mFar) {
        return 0;
    }
    if (mOrtho) {
        if (sphere.mRadius + (center.x + mViewPlanes[0].mDistance) < 0.0f) {
            return 0;
        }
        if (sphere.mRadius + (-center.x + mViewPlanes[1].mDistance) < 0.0f) {
            return 0;
        }
        // BUG: y has the wrong sign here and in the next test, which is only right if bottom is -top.
        if (sphere.mRadius + (center.y + mViewPlanes[2].mDistance) < 0.0f) {
            return 0;
        }
        if (sphere.mRadius + (-center.y + mViewPlanes[3].mDistance) < 0.0f) {
            return 0;
        }
    } else {
        if (center.x * mViewPlanes[0].mNormal.x + center.z * mViewPlanes[0].mNormal.z > sphere.mRadius) {
            return 0;
        }
        if (center.x * mViewPlanes[1].mNormal.x + center.z * mViewPlanes[1].mNormal.z > sphere.mRadius) {
            return 0;
        }
        if (center.y * mViewPlanes[2].mNormal.y + center.z * mViewPlanes[2].mNormal.z > sphere.mRadius) {
            return 0;
        }
        if (center.y * mViewPlanes[3].mNormal.y + center.z * mViewPlanes[3].mNormal.z > sphere.mRadius) {
            return 0;
        }
    }
    return 1;
}

int Frustum::TestBox(const AABB& box) const {
    int result = 2;
    if (!mBounds.IsCrossing(box)) {
        return 0;
    }
    for (int i = 0; i < 6; i++) {
        int inside = 0;
        int outside = 0;
        for (int j = 0; j < 8 && (inside == 0 || outside == 0); j++) {
            Vector3 corner((j & 1) ? box.mMin.x : box.mMax.x, (j & 2) ? box.mMin.y : box.mMax.y,
                           (j & 4) ? box.mMin.z : box.mMax.z);
            bool isOutside = mWorldPlanes[i].mNormal.Dot(corner) + mWorldPlanes[i].mDistance > 0.0f;
            if (isOutside) {
                outside++;
            } else {
                inside++;
            }
        }
        if (inside == 0) {
            return 0;
        }
        if (outside != 0) {
            result = 1;
        }
    }
    return result;
}

int Frustum::IsVisible(const AABB& box) const {
    if (!mBounds.IsCrossing(box)) {
        return 0;
    }
    for (int i = 0; i < 6; i++) {
        // The corner that is farthest inside.
        Vector3 corner;
        corner.x = mWorldPlanes[i].mNormal.x >= 0.0f ? box.mMin.x : box.mMax.x;
        corner.y = mWorldPlanes[i].mNormal.y >= 0.0f ? box.mMin.y : box.mMax.y;
        corner.z = mWorldPlanes[i].mNormal.z >= 0.0f ? box.mMin.z : box.mMax.z;
        if (mWorldPlanes[i].mNormal.Dot(corner) + mWorldPlanes[i].mDistance > 0.0f) {
            return 0;
        }
    }
    return 1;
}

// Can the line touch the box. Inlined in Frustum::ClipSegment, the name is descriptive.
static inline bool IsNear(const AABB& box, const Segment& line) {
    if (box.mMin.x > line.mStart.x && box.mMin.x > line.mEnd.x) {
        return false;
    }
    if (box.mMin.y > line.mStart.y && box.mMin.y > line.mEnd.y) {
        return false;
    }
    if (box.mMin.z > line.mStart.z && box.mMin.z > line.mEnd.z) {
        return false;
    }
    if (box.mMax.x < line.mStart.x && box.mMax.x < line.mEnd.x) {
        return false;
    }
    if (box.mMax.y < line.mStart.y && box.mMax.y < line.mEnd.y) {
        return false;
    }
    if (box.mMax.z < line.mStart.z && box.mMax.z < line.mEnd.z) {
        return false;
    }
    return true;
}

// The part of the line behind the plane, false if there is none. Inlined in Frustum::ClipSegment,
// the name is descriptive.
static inline bool CutLine(const Plane2& plane, const Segment& line, Segment* result) {
    const Vector3* points[2] = {&line.mStart, &line.mEnd};
    float sides[2];
    for (int i = 0; i < 2; i++) {
        sides[i] = points[i]->Dot(plane.mNormal) + plane.mDistance;
    }
    bool isStartOutside = sides[0] > 0.0f;
    bool isEndOutside = sides[1] > 0.0f;
    bool isVisible;
    if (isStartOutside && isEndOutside) {
        result->mStart = *points[0];
        result->mEnd = *points[1];
        isVisible = false;
    } else if (isStartOutside) {
        float rate = sides[0] / (sides[0] - sides[1]);
        Vector3 point = *points[0] + (*points[1] - *points[0]) * rate;
        result->mStart = point;
        result->mEnd = *points[1];
        isVisible = true;
    } else if (isEndOutside) {
        result->mStart = *points[0];
        float rate = sides[0] / (sides[0] - sides[1]);
        Vector3 point = *points[0] + (*points[1] - *points[0]) * rate;
        result->mEnd = point;
        isVisible = true;
    } else {
        result->mStart = *points[0];
        result->mEnd = *points[1];
        isVisible = true;
    }
    return isVisible;
}

bool Frustum::ClipSegment(const Segment& line, Segment* result) const {
    *result = line;
    if (!IsNear(mBounds, line)) {
        return false;
    }
    bool isInside = false;
    for (int i = 0; i < 6; i++) {
        Segment part;
        // BUG: a line outside of one plane is not outside for this, it has to be outside of all six.
        if (CutLine(mWorldPlanes[i], line, &part)) {
            isInside = true;
            if ((result->mStart - line.mStart).GetSquareLength() < (part.mStart - line.mStart).GetSquareLength()) {
                result->mStart = part.mStart;
            }
            if ((result->mEnd - line.mEnd).GetSquareLength() < (part.mEnd - line.mEnd).GetSquareLength()) {
                result->mEnd = part.mEnd;
            }
        }
    }
    return isInside;
}

}  // namespace atn
