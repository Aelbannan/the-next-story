#include "atn/AABB.h"

#include "atn/ColliUtil.h"
#include "atn/Cylinder.h"
#include "atn/DrawHelper.h"
#include "atn/Frustum.h"
#include "atn/GraphicsDevice.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"

#include <float.h>
#include <math.h>

namespace atn {

// The inlined functions of this file have descriptive names.

inline bool IsInside(const AABB& box, const Vector3& point) {
    return box.mMin.x <= point.x && box.mMax.x >= point.x && box.mMin.y <= point.y && box.mMax.y >= point.y &&
           box.mMin.z <= point.z && box.mMax.z >= point.z;
}

// Box around the projected corners.
inline AABB Project(const AABB& box, const Matrix4x4& matrix) {
    Vector3 corners[8];
    corners[0] = box.GetCorner(0);
    corners[1] = box.GetCorner(1);
    corners[2] = box.GetCorner(2);
    corners[3] = box.GetCorner(3);
    corners[4] = box.GetCorner(4);
    corners[5] = box.GetCorner(5);
    corners[6] = box.GetCorner(6);
    corners[7] = box.GetCorner(7);
    PSMTX44MultVecArray(matrix.m, (const Vec*)corners, (Vec*)corners, 8);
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

bool AABB::HitRay(float* distance, const Vector3& origin, const Vector3& direction) const {
    struct Plane {
        Vector3 mNormal;
        float mDistance;
    };
    Plane planes[6] = {
        {Vector3(1.0f, 0.0f, 0.0f), -mMin.x}, {Vector3(-1.0f, 0.0f, 0.0f), mMax.x},
        {Vector3(0.0f, 1.0f, 0.0f), -mMin.y}, {Vector3(0.0f, -1.0f, 0.0f), mMax.y},
        {Vector3(0.0f, 0.0f, 1.0f), -mMin.z}, {Vector3(0.0f, 0.0f, -1.0f), mMax.z},
    };
    *distance = 0.0f;
    Vector3 point = origin;
    bool found = false;
    for (int i = 0; i < 6 && !found; i++) {
        float slope = planes[i].mNormal.Dot(direction);
        float side = planes[i].mDistance + planes[i].mNormal.Dot(origin);
        // BUG: the origin is only on the plane of the side then, it can be beside the box.
        if (fabsf(side) < FLT_EPSILON) {
            return true;
        }
        if (!(fabsf(slope) < FLT_EPSILON)) {
            *distance = -side / slope;
            if (!(*distance < 0.0f)) {
                point = *distance * direction + origin;
                found = true;
                for (int j = 0; j < 6 && found; j++) {
                    if (j != i) {
                        found = 0.00015 + (planes[j].mDistance + planes[j].mNormal.Dot(point)) >= 0.0;
                    }
                }
            }
        }
    }
    return found;
}

float AABB::GetVolume() const {
    float width = mMax.x - mMin.x;
    float height = mMax.y - mMin.y;
    float depth = mMax.z - mMin.z;
    return width * height * depth;
}

void AABB::DrawEdges(unsigned int color) const {
    Vector3 center = (mMax + mMin) * 0.5f;
    Vector3 size = (mMax - mMin) * 0.5f;
    DrawHelper::instance_->DrawBox(center, size, 0.0f, color, 0);
}

AABB AABB::ProjectWorldToScreen() const {
    Matrix4x4 matrix = ToMatrix4x4(RenderManager::instance_->GetCamera().mViewMtx);
    Matrix4x4 projection;
    PSMTX44Concat(RenderManager::instance_->GetCamera().GetProjectionMtx().m, matrix.m, projection.m);
    AABB box = Project(*this, projection);
    float width = 0.5f * GraphicsDevice::instance_->GetWidth();
    float height = 0.5f * GraphicsDevice::instance_->GetHeight();
    AABB screen;
    screen.mMax.x = box.mMax.x * width + width;
    screen.mMin.x = box.mMin.x * width + width;
    screen.mMin.y = -box.mMax.y * height + height;
    screen.mMax.y = -box.mMin.y * height + height;
    screen.mMax.z = 1.0f + box.mMax.z;
    screen.mMin.z = 1.0f + box.mMin.z;
    AABB result = screen;  // the game makes this copy too
    return result;
}

AABB AABB::ProjectViewToScreen() const {
    AABB box = Project(*this, RenderManager::instance_->GetCamera().GetProjectionMtx());
    float width = 0.5f * GraphicsDevice::instance_->GetWidth();
    float height = 0.5f * GraphicsDevice::instance_->GetHeight();
    AABB result;
    result.mMax.x = box.mMax.x * width + width;
    result.mMin.x = box.mMin.x * width + width;
    result.mMin.y = -box.mMax.y * height + height;
    result.mMax.y = -box.mMin.y * height + height;
    result.mMax.z = 1.0f + box.mMax.z;
    result.mMin.z = 1.0f + box.mMin.z;
    return result;
}

bool AABB::IsCenterInside(const Sphere& sphere) const { return IsInside(*this, sphere.mCenter); }

bool AABB::IsCornerInside(const AABB& box) const {
    for (int i = 0; i < 8; i++) {
        Vector3 corner(i & 1 ? box.mMin.x : box.mMax.x, i & 2 ? box.mMin.y : box.mMax.y,
                       i & 4 ? box.mMin.z : box.mMax.z);
        if (IsInside(*this, corner)) {
            return true;
        }
    }
    return false;
}

AABB AABB::GetScaled(float scale) const {
    Vector3 center = GetCenter();
    AABB result;
    result.mMax = mMax - center;
    result.mMin = mMin - center;
    result.mMax *= scale;
    result.mMin *= scale;
    result.mMax += center;
    result.mMin += center;
    return result;
}

AABB AABB::GetUnion(const AABB& box) const {
    AABB result;
    MinVector(&result.mMin, &mMin, &box.mMin);
    MaxVector(&result.mMax, &mMax, &box.mMax);
    return result;
}

bool Cylinder::IsTouching(const Sphere& sphere) const {
    if (sphere.mCenter.y + sphere.mRadius >= mPosition.y &&
        sphere.mCenter.y - sphere.mRadius <= mPosition.y + mHeight) {
        Segment segment;
        segment.mStart = mPosition;
        segment.mEnd = mPosition + Vector3(0.0f, 1.0f, 0.0f) * mHeight;
        float squareDistance = GetSquareDistance(sphere.mCenter, segment, 0);
        float radius = mRadius + sphere.mRadius;
        return squareDistance <= radius * radius;
    }
    return false;
}

}  // namespace atn
