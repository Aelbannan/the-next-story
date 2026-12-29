#include "atn/ColliUtil.h"

#include <float.h>
#include <math.h>

#include "atn/AABB.h"
#include "atn/Frustum.h"
#include "atn/MatrixUtil.h"

// Distances and tests between the collision shapes, 0x80050900-0x80056DB8. The file name is descriptive. It has
// its own constant pool, and ColliObject calls the small tests here instead of inlining them.
namespace atn {

int FindSegmentContact(Segment& nearest, const Segment& a, const Line& lineA, const Segment& b,
                       const Line& lineB, float radius);
// 0x80052760, name descriptive
bool HitSphereVertices(ColliResult* entry, const Vector3& center, const Vector3& vertex0, const Vector3& vertex1,
                       const Vector3& vertex2, const Vector3& normal, float radius, float distance);
int HitCapsuleVertices(ColliResult* entry, const Vector3& start, const Vector3& end, const Vector3& move,
                       const Vector3& direction, const Vector3& vertex0, const Vector3& vertex1, const Vector3& vertex2,
                       const Vector3& normal, const Vector3& center, float radius);  // 0x80055C40, name descriptive

float GetSquareDistance(const Vector3& point, const Line& line, Vector3* nearest) {
    Vector3 diff = point - line.mOrigin;
    diff -= line.mDirection * line.mDirection.Dot(diff);
    float squareDistance = diff.GetSquareLength();
    if (nearest != 0) {
        *nearest = point - diff;
    }
    return squareDistance;
}

float GetSquareDistance(const Vector3& point, const Segment& segment, Vector3* nearest) {
    Vector3 direction = segment.mEnd - segment.mStart;
    Vector3 fromStart = point - segment.mStart;
    if (direction.Dot(fromStart) < 0.0f) {
        float squareDistance = fromStart.GetSquareLength();
        if (nearest != 0) {
            *nearest = segment.mStart;
        }
        return squareDistance;
    }
    Vector3 back = segment.mStart - segment.mEnd;
    Vector3 fromEnd = point - segment.mEnd;
    back.Normalize();
    float length = back.Dot(fromEnd);
    if (length < 0.0f) {
        float squareDistance = fromEnd.GetSquareLength();
        if (nearest != 0) {
            *nearest = segment.mEnd;
        }
        return squareDistance;
    }
    Vector3 diff = fromEnd - back * length;
    float squareDistance = diff.GetSquareLength();
    if (nearest != 0) {
        *nearest = point - diff;
    }
    return squareDistance;
}

float GetSquareDistance(const Line& a, const Line& b, Segment* nearest) {
    Vector3 diff = b.mOrigin - a.mOrigin;
    float cosine = a.mDirection.Dot(b.mDirection);
    float dotA = diff.Dot(a.mDirection);
    float dotB = diff.Dot(b.mDirection);
    float lengthA;
    float lengthB;
    if (1.0f == cosine || -1.0f == cosine) {
        lengthA = 0.0f;
        lengthB = 0.0f;
    } else {
        float scale = 1.0f / (1.0f - cosine * cosine);
        lengthA = scale * (dotA - cosine * dotB);
        lengthB = scale * (cosine * dotA - dotB);
    }
    Vector3 pointA = a.mOrigin + a.mDirection * lengthA;
    Vector3 pointB = b.mOrigin + b.mDirection * lengthB;
    float squareDistance = (pointA - pointB).GetSquareLength();
    if (nearest != 0) {
        nearest->mStart = pointA;
        nearest->mEnd = pointB;
    }
    return squareDistance;
}

float GetSquareDistance(const Segment& a, const Segment& b, Segment* nearest,
                        Segment* lineNearest) {
    Vector3 directionA = a.mEnd - a.mStart;
    Vector3 directionB = b.mEnd - b.mStart;
    float sizeA = directionA.GetLength();
    float sizeB = directionB.GetLength();
    directionA.Normalize();
    directionB.Normalize();
    Vector3 between = b.mStart - a.mStart;
    float cosine = directionA.Dot(directionB);
    float dotA = between.Dot(directionA);
    float dotB = between.Dot(directionB);
    float lengthA;
    float lengthB;
    int outside = 0;  // 1: the nearest point of line a is not on the segment, 2: that of line b
    if (1.0f == cosine) {
        lengthA = 0.0f;
        lengthB = 0.0f;
        outside = 3;
    } else if (-1.0f == cosine) {
        lengthA = 0.0f;
        lengthB = sizeB;
        outside = 3;
    } else {
        float scale = 1.0f / (1.0f - cosine * cosine);
        lengthA = scale * (dotA - cosine * dotB);
        lengthB = scale * (cosine * dotA - dotB);
    }
    Vector3 pointA = a.mStart + directionA * lengthA;
    Vector3 pointB = b.mStart + directionB * lengthB;
    if (lineNearest != 0) {
        lineNearest->mStart = pointA;
        lineNearest->mEnd = pointB;
    }
    if (lengthA < 0.0f) {
        pointA = a.mStart;
        outside += 1;
    } else if (lengthA > sizeA) {
        pointA = a.mEnd;
        outside += 1;
    }
    if (lengthB < 0.0f) {
        pointB = b.mStart;
        outside += 2;
    } else if (lengthB > sizeB) {
        pointB = b.mEnd;
        outside += 2;
    }
    float squareDistance;
    Vector3 diff;
    if (outside == 0) {
        diff = pointA - pointB;
        squareDistance = diff.GetSquareLength();
    } else if (outside == 1) {
        diff = pointA - b.mStart;
        diff -= directionB * directionB.Dot(diff);
        pointB = pointA - diff;
        squareDistance = diff.GetSquareLength();
    } else if (outside == 2) {
        diff = pointB - a.mStart;
        diff -= directionA * directionA.Dot(diff);
        pointA = pointB - diff;
        squareDistance = diff.GetSquareLength();
    } else {
        Vector3 ends = pointA - pointB;
        float squareDistanceEnds = ends.GetSquareLength();

        Vector3 toB = pointA - b.mStart;
        toB -= directionB * directionB.Dot(toB);
        float squareDistanceB = toB.GetSquareLength();
        Vector3 onB = pointA - toB;
        if ((onB - b.mStart).Dot(onB - b.mEnd) > 0.0f) {
            squareDistanceB = 1e16f;
        }

        Vector3 toA = pointB - a.mStart;
        toA -= directionA * directionA.Dot(toA);
        float squareDistanceA = toA.GetSquareLength();
        Vector3 onA = pointB - toA;
        if ((onA - a.mStart).Dot(onA - a.mEnd) > 0.0f) {
            squareDistanceA = 1e16f;
        }

        if (squareDistanceEnds <= squareDistanceB && squareDistanceEnds <= squareDistanceA) {
            squareDistance = squareDistanceEnds;
        } else if (squareDistanceB <= squareDistanceA) {
            squareDistance = squareDistanceB;
            pointB = onB;
        } else {
            squareDistance = squareDistanceA;
            pointA = onA;
        }
    }
    if (nearest != 0) {
        nearest->mStart = pointA;
        nearest->mEnd = pointB;
    }
    return squareDistance;
}

// Inlined in 0x80054038 and 0x80055C40, the function itself was removed by the linker. It stands here and not in the
// class because FLT_EPSILON (0x80880950) comes behind the constants of 0x80050E18 and before the 1e-5f of 0x80051684.
Vector3 Plane2::GetIntersection(const Vector3& start, const Vector3& end) const {
    Vector3 normal(mNormal.x, mNormal.y, mNormal.z);
    float startSide = normal.Dot(start);
    float endSide = normal.Dot(end);
    float distance = startSide - endSide;
    if (fabsf(distance) < FLT_EPSILON) {
        unsigned int infinity = 0x7F800000;
        return Vector3(*(float*)&infinity, *(float*)&infinity, *(float*)&infinity);
    }
    float scale = 1.0f / distance;
    float side = GetSide(start);
    float rate = side * scale;
    Vector3 move = end - start;
    return move * rate + start;
}

// 0x80051684, name descriptive.
// Moves the nearest point of a back until the distance is the radius. -1: parallel or never that near, otherwise bits
// that tell on which side of the two segments the points are.
int FindSegmentContact(Segment& nearest, const Segment& a, const Line& lineA, const Segment& b,
                       const Line& lineB, float radius) {
    Vector3 directionA = lineA.mDirection;
    Vector3 directionB = lineB.mDirection;
    float cosine = directionA.Dot(directionB);
    if (cosine < 0.0f) {
        directionB = -directionB;
        cosine = -cosine;
    }
    if ((cosine > 0.0f && fabsf(cosine - 1.0f) < 1e-5f) || (cosine < 0.0f && fabsf(1.0f + cosine) < 1e-5f)) {
        return -1;
    }
    Vector3 originA = lineA.mOrigin;
    Vector3 originB = lineB.mOrigin;
    float squareDistance = GetSquareDistance(a, b, &nearest, 0);
    float square = radius * radius;
    if (squareDistance > square) {
        return -1;
    }
    float length = (float)sqrt(square - squareDistance);
    Vector3& start = nearest.mStart;
    Vector3 back = lineA.mDirection * length;
    start -= back;
    int result = 0;

    Vector3 pointA;
    Vector3 pointB;
    Vector3 startA;
    Vector3 endA;
    Vector3 startB;
    Vector3 endB;
    pointA = start;
    pointB = nearest.mEnd;
    startA = a.mStart;
    endA = a.mEnd;
    startB = b.mStart;
    endB = b.mEnd;
    Vector3 startToA = pointA - startA;
    Vector3 endToA = pointA - endA;
    Vector3 moveA = endA - startA;
    // BUG: measured from the ends of a, not from those of b.
    Vector3 startToB = pointB - startA;
    Vector3 endToB = pointB - endA;
    Vector3 moveB = endB - startB;
    float dotA = moveA.Dot(startToA);
    float dotB = moveB.Dot(startToB);
    moveA.Dot(endToA);  // the result is not used
    moveB.Dot(endToB);  // the result is not used
    if (dotA * dotA > 0.0f) {
        if (dotA > 0.0f) {
            result |= 1;
        } else {
            result |= 2;
        }
    }
    if (dotB * dotB > 0.0f) {
        if (dotB > 0.0f) {
            result |= 4;
        } else {
            result |= 8;
        }
    }
    return result;
}

bool IsOverlap(const Sphere& a, const Sphere& b) {
    float squareDistance = (a.mCenter - b.mCenter).GetSquareLength();
    float radius = a.mRadius + b.mRadius;
    return squareDistance <= radius * radius;
}

bool IsOverlap(const Sphere& sphere, const Capsule& capsule) {
    float squareDistance = GetSquareDistance(sphere.mCenter, capsule, 0);
    float radius = sphere.mRadius + capsule.mRadius;
    return squareDistance <= radius * radius;
}

bool IsOverlap(const Segment& segment, const Sphere& sphere) {
    float squareDistance = GetSquareDistance(sphere.mCenter, segment, 0);
    return squareDistance <= sphere.mRadius * sphere.mRadius;
}

bool IsOverlap(const Segment& segment, const Capsule& capsule) {
    float squareDistance = GetSquareDistance(segment, capsule, 0, 0);
    return squareDistance <= capsule.mRadius * capsule.mRadius;
}

bool IsOverlap(const Capsule& capsule, const Sphere& sphere) {
    float squareDistance = GetSquareDistance(sphere.mCenter, capsule, 0);
    float radius = capsule.mRadius + sphere.mRadius;
    return !(squareDistance > radius * radius);
}

bool IsOverlap(const Capsule& a, const Capsule& b) {
    float squareDistance = GetSquareDistance(a, b, 0, 0);
    float radius = a.mRadius + b.mRadius;
    return squareDistance <= radius * radius;
}

bool IsOverlap(const Sphere& sphere, const Box& box) {
    Sphere local;
    local.mRadius = sphere.mRadius;
    local.mCenter = GetInverse(box.mMatrix) * sphere.mCenter;
    AABB bounds;
    bounds.mMin = -box.mHalfSize;
    bounds.mMax = box.mHalfSize;
    if (bounds.mMin.x > local.mCenter.x + local.mRadius) {
        return false;
    }
    if (bounds.mMin.y > local.mCenter.y + local.mRadius) {
        return false;
    }
    if (bounds.mMin.z > local.mCenter.z + local.mRadius) {
        return false;
    }
    if (bounds.mMax.x < local.mCenter.x - local.mRadius) {
        return false;
    }
    if (bounds.mMax.y < local.mCenter.y - local.mRadius) {
        return false;
    }
    if (bounds.mMax.z < local.mCenter.z - local.mRadius) {
        return false;
    }
    return true;
}

bool IsOverlap(const Segment& segment, const Box& box) {
    Segment local;
    local.mStart = GetInverse(box.mMatrix) * segment.mStart;
    local.mEnd = GetInverse(box.mMatrix) * segment.mEnd;
    AABB bounds;
    bounds.mMin = -box.mHalfSize;
    bounds.mMax = box.mHalfSize;
    if (bounds.mMin.x > local.mStart.x && bounds.mMin.x > local.mEnd.x) {
        return false;
    }
    if (bounds.mMin.y > local.mStart.y && bounds.mMin.y > local.mEnd.y) {
        return false;
    }
    if (bounds.mMin.z > local.mStart.z && bounds.mMin.z > local.mEnd.z) {
        return false;
    }
    if (bounds.mMax.x < local.mStart.x && bounds.mMax.x < local.mEnd.x) {
        return false;
    }
    if (bounds.mMax.y < local.mStart.y && bounds.mMax.y < local.mEnd.y) {
        return false;
    }
    if (bounds.mMax.z < local.mStart.z && bounds.mMax.z < local.mEnd.z) {
        return false;
    }
    return true;
}

bool IsOverlap(const Capsule& capsule, const Box& box) {
    Capsule local;
    local.mRadius = capsule.mRadius;
    local.mStart = GetInverse(box.mMatrix) * capsule.mStart;
    local.mEnd = GetInverse(box.mMatrix) * capsule.mEnd;
    AABB bounds;
    bounds.mMin = -box.mHalfSize;
    bounds.mMax = box.mHalfSize;
    if (bounds.mMin.x > local.mStart.x + local.mRadius && bounds.mMin.x > local.mEnd.x + local.mRadius) {
        return false;
    }
    if (bounds.mMin.y > local.mStart.y + local.mRadius && bounds.mMin.y > local.mEnd.y + local.mRadius) {
        return false;
    }
    if (bounds.mMin.z > local.mStart.z + local.mRadius && bounds.mMin.z > local.mEnd.z + local.mRadius) {
        return false;
    }
    if (bounds.mMax.x < local.mStart.x - local.mRadius && bounds.mMax.x < local.mEnd.x - local.mRadius) {
        return false;
    }
    if (bounds.mMax.y < local.mStart.y - local.mRadius && bounds.mMax.y < local.mEnd.y - local.mRadius) {
        return false;
    }
    if (bounds.mMax.z < local.mStart.z - local.mRadius && bounds.mMax.z < local.mEnd.z - local.mRadius) {
        return false;
    }
    return true;
}

bool HitSphereSphere(ColliResult* entry, const Sphere& sphere, const Sphere& other) {
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_NONE;
    }
    Vector3 diff = sphere.mCenter - other.mCenter;
    float squareDistance = diff.GetSquareLength();
    float sphereRadius = sphere.mRadius;
    float otherRadius = other.mRadius;
    float radius = sphereRadius + otherRadius;
    if (squareDistance > radius * radius) {
        return false;
    }
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_FACE;
        if (fabsf(squareDistance) < FLT_EPSILON) {
            diff.y = 0.1f;
        }
        Vector3 normal = diff.GetNormalize();
        Vector3 contact = normal * otherRadius + other.mCenter;
        Vector3 position = normal * sphereRadius + contact;
        // BUG: mNormal is not set, but ColliList::FindSphereHit reads it.
        entry->mContact = contact;
        entry->mPosition = position;
        entry->mContactNormal = normal;
    }
    return true;
}

bool HitSphereCapsule(ColliResult* entry, const Sphere& sphere, const Capsule& capsule) {
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_NONE;
    }
    Vector3 nearest;
    float squareDistance = GetSquareDistance(sphere.mCenter, capsule, &nearest);
    float radius = sphere.mRadius + capsule.mRadius;
    if (squareDistance > radius * radius) {
        return false;
    }
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_FACE;
        Vector3 diff = sphere.mCenter - nearest;
        if (!(fabsf(diff.GetSquareLength()) < FLT_EPSILON)) {
            diff.Normalize();
        } else {
            diff.Set(0.0f, 0.0f, 1.0f);
        }
        Vector3 normal;
        normal = diff;
        Vector3 contact = nearest + normal * capsule.mRadius;
        entry->mContact = contact;
        entry->mPosition = nearest + normal * radius;
        entry->mContactNormal = normal;
        entry->mNormal = normal;
    }
    return true;
}

bool HitSphereVertices(ColliResult* entry, const Vector3& center, const Vector3& vertex0, const Vector3& vertex1,
                       const Vector3& vertex2, const Vector3& normal, float radius, float distance) {
    Vector3 foot = center - normal * distance;
    Vector3 edge01 = vertex1 - vertex0;
    Vector3 edge02 = vertex2 - vertex0;
    Vector3 edge12 = vertex2 - vertex1;
    Vector3 edge10 = vertex0 - vertex1;
    Vector3 edge20 = vertex0 - vertex2;
    Vector3 edge21 = vertex1 - vertex2;
    Vector3 foot0 = foot - vertex0;
    Vector3 foot1 = foot - vertex1;
    Vector3 foot2 = foot - vertex2;
    int side = -1;  // edge that the foot is outside of
    Vector3 cross01;
    Vector3 cross12;
    Vector3 cross20;
    PSVECCrossProduct((const Vec*)&foot0, (const Vec*)&foot1, (Vec*)&cross01);
    PSVECCrossProduct((const Vec*)&foot1, (const Vec*)&foot2, (Vec*)&cross12);
    PSVECCrossProduct((const Vec*)&foot2, (const Vec*)&foot0, (Vec*)&cross20);
    if (normal.Dot(cross01) < 0.0f) {
        side = 0;
    }
    if (normal.Dot(cross12) < 0.0f) {
        side = 1;
    }
    if (normal.Dot(cross20) < 0.0f) {
        side = 2;
    }
    if (side < 0) {
        if (entry != 0) {
            entry->mHitType = ColliResult::HIT_TYPE_FACE;
            entry->mContact = foot;
            entry->mPosition = foot + normal * radius;
            entry->mContactNormal = normal;
        }
        return true;
    }

    float squareRadius = radius * radius;
    Vector3 from0 = center - vertex0;
    Vector3 from1 = center - vertex1;
    Vector3 from2 = center - vertex2;
    switch (side) {
    case 0: {
        Vector3 direction = edge01.GetNormalize();
        float length = direction.Dot(from0);
        Vector3 diff = from0 - direction * length;
        if (diff.GetSquareLength() > squareRadius) {
            return false;
        }
        if (length >= 0.0f && edge10.Dot(from1) >= 0.0f) {
            if (entry != 0) {
                entry->mHitType = ColliResult::HIT_TYPE_EDGE;
                Vector3 edgeNormal = diff.GetNormalize();
                Vector3 contact = center - diff;
                Vector3 position = contact + edgeNormal * radius;
                entry->mContact = contact;
                entry->mPosition = position;
                entry->mContactNormal = edgeNormal;
            }
            return true;
        }
        break;
    }
    case 1: {
        Vector3 direction = edge12.GetNormalize();
        float length = direction.Dot(from1);
        Vector3 diff = from1 - direction * length;
        if (diff.GetSquareLength() > squareRadius) {
            return false;
        }
        if (length >= 0.0f && edge21.Dot(from2) >= 0.0f) {
            if (entry != 0) {
                entry->mHitType = ColliResult::HIT_TYPE_EDGE;
                Vector3 edgeNormal = diff.GetNormalize();
                Vector3 contact = center - diff;
                Vector3 position = contact + edgeNormal * radius;
                entry->mContact = contact;
                entry->mPosition = position;
                entry->mContactNormal = edgeNormal;
            }
            return true;
        }
        break;
    }
    case 2: {
        Vector3 direction = edge20.GetNormalize();
        float length = direction.Dot(from2);
        Vector3 diff = from2 - direction * length;
        if (diff.GetSquareLength() > squareRadius) {
            return false;
        }
        if (length >= 0.0f && edge02.Dot(from0) >= 0.0f) {
            if (entry != 0) {
                entry->mHitType = ColliResult::HIT_TYPE_EDGE;
                Vector3 edgeNormal = diff.GetNormalize();
                Vector3 contact = center - diff;
                Vector3 position = contact + edgeNormal * radius;
                entry->mContact = contact;
                entry->mPosition = position;
                entry->mContactNormal = edgeNormal;
            }
            return true;
        }
        break;
    }
    }

    int corner = 0;
    Vector3 vertex;
    Vector3 diff;
    if (side != 1 && from0.GetSquareLength() <= squareRadius) {
        vertex = vertex0;
        diff = from0;
        corner = 1;
    }
    if (side != 2 && from1.GetSquareLength() <= squareRadius) {
        vertex = vertex1;
        diff = from1;
        corner = 2;
    }
    if (side != 0 && from2.GetSquareLength() <= squareRadius) {
        vertex = vertex2;
        diff = from2;
        corner = 3;
    }
    if (corner == 0) {
        return false;
    }
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_CORNER;
        Vector3 cornerNormal = diff.GetNormalize();
        Vector3 position = vertex + cornerNormal * radius;
        entry->mContact = vertex;
        entry->mPosition = position;
        entry->mContactNormal = cornerNormal;
    }
    return true;
}

bool HitSphereTriangle(ColliResult* entry, const Sphere& sphere, const Triangle& triangle) {
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_NONE;
    }
    float sphereRadius = sphere.mRadius;
    float triangleRadius = triangle.mRadius;
    Vector3 diff = triangle.mCenter - sphere.mCenter;
    float square = diff.GetSquareLength();
    float radius = sphereRadius + triangleRadius;
    if (square > radius * radius) {
        return false;
    }
    const Vector3& normal = triangle.mNormal;
    float distance = -normal.Dot(diff);
    if (distance * distance > sphereRadius * sphereRadius) {
        return false;
    }
    if (HitSphereVertices(entry, sphere.mCenter, triangle.mVertex0, triangle.mVertex1, triangle.mVertex2, normal,
                          sphereRadius, distance)) {
        if (entry != 0) {
            entry->mNormal = triangle.mNormal;
        }
        return true;
    }
    return false;
}

// The triangle is moved by the matrix, which scales it too.
bool HitSphereTriangle(ColliResult* entry, const Sphere& sphere, const Triangle& triangle, const Matrix3x4& matrix,
                       float scale) {
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_NONE;
    }
    float sphereRadius = sphere.mRadius;
    // Not used, but the game aligns the stack frame to 64 here. None of the used values can have the alignment, that
    // would move them; only an unused local made of several Vector3 gives the same code. So it is the transformed
    // triangle; its name and type are not proven.
    Triangle world __attribute__((aligned(64)));
    Vector3 center = matrix * triangle.mCenter;
    float triangleRadius = triangle.mRadius * scale;
    Vector3 diff = center - sphere.mCenter;
    float square = diff.GetSquareLength();
    float radius = sphereRadius + triangleRadius;
    if (square > radius * radius) {
        return false;
    }
    Matrix3x4 rotation = matrix;
    rotation.m[0][3] = 0.0f;
    rotation.m[1][3] = 0.0f;
    rotation.m[2][3] = 0.0f;
    Vector3 normal = rotation * triangle.mNormal;
    normal.Normalize();
    float distance = normal.Dot(sphere.mCenter - center);
    if (distance * distance > sphereRadius * sphereRadius) {
        return false;
    }
    Vector3 vertex0 = triangle.mVertex0;
    Vector3 vertex1 = triangle.mVertex1;
    Vector3 vertex2 = triangle.mVertex2;
    vertex0.Transform(matrix);
    vertex1.Transform(matrix);
    vertex2.Transform(matrix);
    if (HitSphereVertices(entry, sphere.mCenter, vertex0, vertex1, vertex2, normal, sphereRadius, distance)) {
        if (entry != 0) {
            entry->mNormal = normal;
        }
        return true;
    }
    return false;
}

// Point where the line leaves the sphere. foot is the point of the line next to the center.
inline Vector3 GetSphereSurface(const Vector3& foot, const Vector3& direction, const Vector3& center, float radius) {
    float rest = radius * radius - (foot - center).GetSquareLength();
    if (rest <= 0.0f) {
        return foot;
    }
    return foot + direction * (float)sqrt(rest);
}

int HitSegmentSphere(ColliResult* entry, const Segment& segment, const Sphere& sphere) {
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_NONE;
    }
    float radius = sphere.mRadius;
    if ((sphere.mCenter - segment.mStart).GetSquareLength() <= radius * radius) {
        if (entry != 0) {
            // BUG: mNormal is never set here, but ColliList::FindSegmentHit reads it.
            entry->mHitType = ColliResult::HIT_TYPE_FACE;
            Vector3 start = segment.mStart;
            if (segment.mStart == sphere.mCenter) {
                start = segment.mStart + (segment.mStart - segment.mEnd);
            }
            entry->mContactNormal = (start - sphere.mCenter).GetNormalize();
            entry->mPosition = entry->mContact = sphere.mCenter + entry->mContactNormal * radius;
        }
        return 1;
    }
    Vector3 move = segment.mEnd - segment.mStart;
    Vector3 fromStart = sphere.mCenter - segment.mStart;
    if (move.Dot(fromStart) < 0.0f) {
        return 0;
    }
    Vector3 back = (segment.mStart - segment.mEnd).GetNormalize();
    Vector3 fromEnd = sphere.mCenter - segment.mEnd;
    float length = back.Dot(fromEnd);
    Vector3 diff;
    if (length < 0.0f) {
        if (fromEnd.GetSquareLength() > radius * radius) {
            return 0;
        }
        diff = fromEnd - back * length;
        diff.GetSquareLength();  // the result is not used
    } else {
        diff = fromEnd - back * length;
        if (diff.GetSquareLength() > radius * radius) {
            return 0;
        }
    }
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_FACE;
        Vector3 foot = sphere.mCenter - diff;
        Vector3 hit = GetSphereSurface(foot, back, sphere.mCenter, radius);
        entry->mContactNormal = (hit - sphere.mCenter).GetNormalize();
        entry->mContact = hit;
        entry->mPosition = hit;
    }
    return 1;
}

int HitSegmentCapsule(ColliResult* entry, const Segment& segment, const Capsule& capsule) {
    if ((capsule.mStart - capsule.mEnd).IsZero()) {
        // The end point and the radius of the capsule have the layout of a sphere.
        return HitSegmentSphere(entry, segment, *(const Sphere*)&capsule.mEnd);
    }
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_NONE;
    }
    float radius = capsule.mRadius;
    Vector3 nearest;
    float squareDistance = GetSquareDistance(segment.mStart, capsule, &nearest);
    if (squareDistance < radius * radius) {
        if (entry != 0) {
            // BUG: mNormal is never set here, but ColliList::FindSegmentHit reads it.
            entry->mHitType = ColliResult::HIT_TYPE_FACE;
            if (squareDistance < 1e-7f) {
                entry->mContactNormal.Set(0.0f, 0.0f, 1.0f);
            } else {
                entry->mContactNormal = (segment.mStart - nearest).GetNormalize();
            }
            entry->mPosition = entry->mContact = segment.mStart;
        }
        return 1;
    }
    Segment lineNearest;
    Segment segmentNearest;
    if (GetSquareDistance(segment, capsule, &segmentNearest, &lineNearest) > radius * radius) {
        return 0;
    }
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_FACE;
        Line line;
        Line capsuleLine;
        line.mDirection = (segment.mEnd - segment.mStart).GetNormalize();
        capsuleLine.mDirection = (capsule.mEnd - capsule.mStart).GetNormalize();
        line.mOrigin = segment.mStart;
        capsuleLine.mOrigin = capsule.mStart;
        if (FindSegmentContact(segmentNearest, segment, line, capsule, capsuleLine, radius) != -1) {
            entry->mContact = segmentNearest.mStart;
            entry->mPosition = segmentNearest.mStart;
            entry->mContactNormal = (segmentNearest.mStart - segmentNearest.mEnd).GetNormalize();
            return 1;
        }
        Sphere end;
        if (line.mDirection.Dot(capsuleLine.mDirection) > 0.0f) {
            end.mRadius = capsule.mRadius;
            end.mCenter = capsule.mStart;
            if (HitSegmentSphere(entry, segment, end)) {
                return 1;
            }
            end.mCenter = capsule.mEnd;
            if (HitSegmentSphere(entry, segment, end)) {
                return 1;
            }
        } else {
            end.mRadius = capsule.mRadius;
            end.mCenter = capsule.mEnd;
            if (HitSegmentSphere(entry, segment, end)) {
                return 1;
            }
            end.mCenter = capsule.mStart;
            if (HitSegmentSphere(entry, segment, end)) {
                return 1;
            }
        }
        return 0;
    }
    return 1;
}

bool HitSegmentTriangle(ColliResult* entry, const Segment& segment, const Triangle& triangle) {
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_NONE;
    }
    const Vector3& normal = triangle.mNormal;
    const Vector3& end = segment.mEnd;
    float startSide = normal.Dot(segment.mStart - triangle.mCenter);
    float endSide = normal.Dot(end - triangle.mCenter);
    if (startSide * endSide > 0.0f) {
        return false;
    }
    Vector3 move = end - segment.mStart;
    Vector3 direction = move.GetNormalize();
    float radius = triangle.mRadius;
    Vector3 toCenter = triangle.mCenter - segment.mStart;
    Vector3 diff = toCenter - direction * direction.Dot(toCenter);
    if (diff.GetSquareLength() > radius * radius) {
        return false;
    }
    if (move.Dot(normal) > 0.0f) {
        return false;
    }
    Plane2 plane(normal, triangle.mCenter);
    Vector3 hit = plane.GetIntersection(segment.mStart, end);
    if (hit.IsInfinite()) {
        return false;
    }
    Vector3 from0 = hit - triangle.mVertex0;
    Vector3 from1 = hit - triangle.mVertex1;
    Vector3 from2 = hit - triangle.mVertex2;
    Vector3 cross01;
    Vector3 cross12;
    Vector3 cross20;
    int side = -1;  // edge that the point is outside of
    PSVECCrossProduct((const Vec*)&from0, (const Vec*)&from1, (Vec*)&cross01);
    PSVECCrossProduct((const Vec*)&from1, (const Vec*)&from2, (Vec*)&cross12);
    PSVECCrossProduct((const Vec*)&from2, (const Vec*)&from0, (Vec*)&cross20);
    if (normal.Dot(cross01) < 0.0f) {
        side = 0;
    }
    if (normal.Dot(cross12) < 0.0f) {
        side = 1;
    }
    if (normal.Dot(cross20) < 0.0f) {
        side = 2;
    }
    if (side >= 0) {
        return false;
    }
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_FACE;
        entry->mPosition = entry->mContact = hit;
        entry->mContactNormal = normal;
        entry->mNormal = triangle.mNormal;
    }
    return true;
}

// Both functions are inlined in atn::HitSegmentBox, the names are descriptive.
inline bool IsSegmentInAABB(const Segment& segment, const AABB& bounds) {
    if (bounds.mMin.x > segment.mStart.x && bounds.mMin.x > segment.mEnd.x) {
        return false;
    }
    if (bounds.mMin.y > segment.mStart.y && bounds.mMin.y > segment.mEnd.y) {
        return false;
    }
    if (bounds.mMin.z > segment.mStart.z && bounds.mMin.z > segment.mEnd.z) {
        return false;
    }
    if (bounds.mMax.x < segment.mStart.x && bounds.mMax.x < segment.mEnd.x) {
        return false;
    }
    if (bounds.mMax.y < segment.mStart.y && bounds.mMax.y < segment.mEnd.y) {
        return false;
    }
    if (bounds.mMax.z < segment.mStart.z && bounds.mMax.z < segment.mEnd.z) {
        return false;
    }
    return true;
}

inline float IntersectAxisPlane(const Line& line, int axis, float pos, float sign, Vector3* hit) {
    Vector3 normal(axis == 0 ? sign : 0.0f, axis == 1 ? sign : 0.0f, axis == 2 ? sign : 0.0f);
    float dot = -line.mDirection.Dot(normal);
    if (dot <= 0.0f) {
        return -1.0f;
    }
    float dist = fabsf(line.mOrigin[axis] - pos);
    if (hit != 0) {
        *hit = line.mDirection * (dist / dot) + line.mOrigin;
    }
    return dist;
}

bool HitSegmentBox(ColliResult* entry, const Segment& segment, const Box& box) {
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_NONE;
    }
    Matrix3x4 inv = GetInverse(box.mMatrix);
    Segment local;
    local.mStart = inv * segment.mStart;
    local.mEnd = inv * segment.mEnd;
    AABB bounds;
    bounds.mMin = -box.mHalfSize;
    bounds.mMax = box.mHalfSize;
    if (!IsSegmentInAABB(local, bounds)) {
        return false;
    }
    Vector3 direction = local.mEnd - local.mStart;
    direction.Normalize();
    Line line;
    line.mOrigin = local.mStart;
    line.mDirection = direction;
    Vector3 hit;
    if (direction.x > 0.0f && local.mStart.x < bounds.mMin.x && local.mEnd.x > bounds.mMin.x) {
        IntersectAxisPlane(line, 0, bounds.mMin.x, -1.0f, &hit);
        if (hit.y > bounds.mMin.y && hit.y < bounds.mMax.y && hit.z > bounds.mMin.z && hit.z < bounds.mMax.z) {
            if (entry != 0) {
                hit.Transform(box.mMatrix);
                // BUG: the matrix also adds the position of the box, here and below.
                Vector3 normal = box.mMatrix * Vector3(-1.0f, 0.0f, 0.0f);
                entry->mHitType = ColliResult::HIT_TYPE_FACE;
                entry->mContactNormal = normal;
                entry->mContact = hit;
                entry->mPosition = hit;
            }
            return true;
        }
    }
    if (direction.x < 0.0f && local.mStart.x > bounds.mMax.x && local.mEnd.x < bounds.mMax.x) {
        IntersectAxisPlane(line, 0, bounds.mMax.x, 1.0f, &hit);
        if (hit.y > bounds.mMin.y && hit.y < bounds.mMax.y && hit.z > bounds.mMin.z && hit.z < bounds.mMax.z) {
            if (entry != 0) {
                hit.Transform(box.mMatrix);
                Vector3 normal = box.mMatrix * Vector3(1.0f, 0.0f, 0.0f);
                entry->mHitType = ColliResult::HIT_TYPE_FACE;
                entry->mContactNormal = normal;
                entry->mContact = hit;
                entry->mPosition = hit;
            }
            return true;
        }
    }
    if (direction.y > 0.0f && local.mStart.y < bounds.mMin.y && local.mEnd.y > bounds.mMin.y) {
        IntersectAxisPlane(line, 1, bounds.mMin.y, -1.0f, &hit);
        if (hit.x > bounds.mMin.x && hit.x < bounds.mMax.x && hit.z > bounds.mMin.z && hit.z < bounds.mMax.z) {
            if (entry != 0) {
                hit.Transform(box.mMatrix);
                Vector3 normal = box.mMatrix * Vector3(0.0f, -1.0f, 0.0f);
                entry->mHitType = ColliResult::HIT_TYPE_FACE;
                entry->mContactNormal = normal;
                entry->mContact = hit;
                entry->mPosition = hit;
            }
            return true;
        }
    }
    if (direction.y < 0.0f && local.mStart.y > bounds.mMax.y && local.mEnd.y < bounds.mMax.y) {
        IntersectAxisPlane(line, 1, bounds.mMax.y, 1.0f, &hit);
        if (hit.x > bounds.mMin.x && hit.x < bounds.mMax.x && hit.z > bounds.mMin.z && hit.z < bounds.mMax.z) {
            if (entry != 0) {
                hit.Transform(box.mMatrix);
                Vector3 normal = box.mMatrix * Vector3(0.0f, 1.0f, 0.0f);
                entry->mHitType = ColliResult::HIT_TYPE_FACE;
                entry->mContactNormal = normal;
                entry->mContact = hit;
                entry->mPosition = hit;
            }
            return true;
        }
    }
    if (direction.z > 0.0f && local.mStart.z < bounds.mMin.z && local.mEnd.z > bounds.mMin.z) {
        IntersectAxisPlane(line, 2, bounds.mMin.z, -1.0f, &hit);
        if (hit.y > bounds.mMin.y && hit.y < bounds.mMax.y && hit.x > bounds.mMin.x && hit.x < bounds.mMax.x) {
            if (entry != 0) {
                hit.Transform(box.mMatrix);
                Vector3 normal = box.mMatrix * Vector3(0.0f, 0.0f, -1.0f);
                entry->mHitType = ColliResult::HIT_TYPE_FACE;
                entry->mContactNormal = normal;
                entry->mContact = hit;
                entry->mPosition = hit;
            }
            return true;
        }
    }
    if (direction.z < 0.0f && local.mStart.z > bounds.mMax.z && local.mEnd.z < bounds.mMax.z) {
        IntersectAxisPlane(line, 2, bounds.mMax.z, 1.0f, &hit);
        if (hit.y > bounds.mMin.y && hit.y < bounds.mMax.y && hit.x > bounds.mMin.x && hit.x < bounds.mMax.x) {
            if (entry != 0) {
                hit.Transform(box.mMatrix);
                Vector3 normal = box.mMatrix * Vector3(0.0f, 0.0f, 1.0f);
                entry->mHitType = ColliResult::HIT_TYPE_FACE;
                entry->mContactNormal = normal;
                entry->mContact = hit;
                entry->mPosition = hit;
            }
            return true;
        }
    }
    return false;
}

int HitCapsuleSphere(ColliResult* entry, const Capsule& capsule, const Sphere& sphere) {
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_NONE;
    }
    float sphereRadius = sphere.mRadius;
    float capsuleRadius = capsule.mRadius;
    float radius = sphereRadius + capsuleRadius;
    Vector3 start = capsule.mStart;
    if ((sphere.mCenter - start).GetSquareLength() <= radius * radius) {
        if (entry != 0) {
            entry->mHitType = ColliResult::HIT_TYPE_FACE;
            if (start == sphere.mCenter) {
                start += start - capsule.mEnd;
            }
            entry->mContactNormal = (start - sphere.mCenter).GetNormalize();
            entry->mContact = sphere.mCenter + entry->mContactNormal * sphereRadius;
            entry->mPosition = sphere.mCenter + entry->mContactNormal * radius;
        }
        return 1;
    }
    Vector3 move = capsule.mEnd - start;
    Vector3 toCenter = sphere.mCenter - start;
    if (move.Dot(toCenter) < 0.0f) {
        return 0;
    }
    Vector3 back = (start - capsule.mEnd).GetNormalize();
    Vector3 fromEnd = sphere.mCenter - capsule.mEnd;
    float length = back.Dot(fromEnd);
    Vector3 diff;
    if (length < 0.0f) {
        if (fromEnd.GetSquareLength() > radius * radius) {
            return 0;
        }
        diff = fromEnd - back * length;
        diff.GetSquareLength();  // the result is not used
    } else {
        diff = fromEnd - back * length;
        if (diff.GetSquareLength() > radius * radius) {
            return 0;
        }
    }
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_FACE;
        Vector3 foot = sphere.mCenter - diff;
        Vector3 hit = GetSphereSurface(foot, back, sphere.mCenter, radius);
        Vector3 normal = (hit - sphere.mCenter).GetNormalize();
        // BUG: away from the sphere. Its surface is at hit - normal * capsuleRadius, as above.
        Vector3 contact = hit - normal * -capsuleRadius;
        entry->mContact = contact;
        entry->mPosition = hit;
        entry->mContactNormal = normal;
    }
    return 1;
}

bool HitCapsuleCapsule(ColliResult* entry, const Capsule& a, const Capsule& b) {
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_NONE;
    }
    float radius = a.mRadius + b.mRadius;
    Segment lineNearest;
    if (GetSquareDistance(a, b, 0, &lineNearest) > radius * radius) {
        return false;
    }
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_FACE;
        Vector3 nearest;
        if (GetSquareDistance(a.mStart, b, &nearest) <= radius * radius) {
            entry->mHitType = ColliResult::HIT_TYPE_FACE;
            entry->mContactNormal = (a.mStart - nearest).GetNormalize();
            entry->mContact = nearest + entry->mContactNormal * b.mRadius;
            entry->mPosition = nearest + entry->mContactNormal * radius;
            return true;
        }
        Line lineA;
        Line lineB;
        lineA.mDirection = (a.mStart - a.mEnd).GetNormalize();
        lineB.mDirection = (b.mStart - b.mEnd).GetNormalize();
        lineA.mOrigin = lineNearest.mStart;
        lineB.mOrigin = lineNearest.mEnd;
        Segment hit;
        if (FindSegmentContact(hit, a, lineA, b, lineB, radius) != -1) {
            entry->mHitType = ColliResult::HIT_TYPE_FACE;
            entry->mPosition = hit.mStart;
            entry->mContactNormal = (hit.mStart - hit.mEnd).GetNormalize();
            entry->mContact = hit.mEnd + entry->mContactNormal * b.mRadius;
            return true;
        }
        Sphere end;
        end.mRadius = b.mRadius;
        end.mCenter = b.mStart;
        if (HitCapsuleSphere(entry, a, end)) {
            return true;
        }
        end.mCenter = b.mEnd;
        return HitCapsuleSphere(entry, a, end);
    }
    return true;
}

int HitCapsuleVertices(ColliResult* entry, const Vector3& start, const Vector3& end, const Vector3& move,
                       const Vector3& direction, const Vector3& vertex0, const Vector3& vertex1, const Vector3& vertex2,
                       const Vector3& normal, const Vector3& center, float radius) {
    float dist = normal.Dot(start - center);
    if (dist * dist <= radius * radius) {
        if (HitSphereVertices(entry, start, vertex0, vertex1, vertex2, normal, radius, dist)) {
            return 1;
        }
    }
    float startSide = normal.Dot(start - center);
    float endSide = normal.Dot(end - center);
    if (startSide * endSide > 0.0f) {
        if (startSide > radius && endSide > radius) {
            return 0;
        }
        if (startSide < -radius && endSide < -radius) {
            return 0;
        }
    }
    if (startSide != endSide) {
        Plane2 plane(normal, center);
        Vector3 hit = plane.GetIntersection(start, end);
        if (!hit.IsInfinite()) {
            Vector3 pos = hit + direction * (radius / normal.Dot(direction));
            Vector3 fromStart = pos - start;
            Vector3 fromEnd = pos - end;
            if (fromStart.Dot(fromEnd) > 0.0f) {
                return 0;
            }
            Vector3 foot = pos - normal * radius;
            Vector3 foot0 = foot - vertex0;
            Vector3 foot1 = foot - vertex1;
            Vector3 foot2 = foot - vertex2;
            Vector3 cross01;
            Vector3 cross12;
            Vector3 cross20;
            int side = -1;
            PSVECCrossProduct((const Vec*)&foot0, (const Vec*)&foot1, (Vec*)&cross01);
            PSVECCrossProduct((const Vec*)&foot1, (const Vec*)&foot2, (Vec*)&cross12);
            PSVECCrossProduct((const Vec*)&foot2, (const Vec*)&foot0, (Vec*)&cross20);
            if (normal.Dot(cross01) < 0.0f) {
                side = 0;
            }
            if (normal.Dot(cross12) < 0.0f) {
                side = 1;
            }
            if (normal.Dot(cross20) < 0.0f) {
                side = 2;
            }
            if (side < 0) {
                if (entry != 0) {
                    entry->mHitType = ColliResult::HIT_TYPE_FACE;
                    entry->mContact = pos - normal * radius;
                    entry->mPosition = pos;
                    entry->mContactNormal = normal;
                }
                return 1;
            }
        }
    }

    Segment hits[3];
    Segment edges[3];
    edges[0].mStart = vertex0;
    edges[0].mEnd = vertex1;
    edges[1].mStart = vertex1;
    edges[1].mEnd = vertex2;
    edges[2].mStart = vertex2;
    edges[2].mEnd = vertex0;
    Vector3 cornerNearest[3][2];
    Segment capsuleSeg;
    capsuleSeg.mStart = start;
    capsuleSeg.mEnd = end;
    Segment lineNearest;
    Line lineA;
    Line lineB;
    Segment bestHit;
    float cornerDist[3][2];
    int edgeResult[3] = { -1, -1, -1 };
    Vector3 edgeVec0 = vertex1 - vertex0;
    Vector3 edgeVec1 = vertex2 - vertex1;
    Vector3 edgeVec2 = vertex0 - vertex2;
    Vector3 backDir = direction * -1.0f;
    Vector3 edgeDir;
    int hitAny = 0;
    for (int i = 0; i < 3; i++) {
        switch (i) {
        case 0:
            edgeDir = edgeVec0;
            break;
        case 1:
            edgeDir = edgeVec1;
            break;
        case 2:
            edgeDir = edgeVec2;
            break;
        }
        // BUG: compares the square of the distance with the radius.
        if (GetSquareDistance(capsuleSeg, edges[i], 0, &lineNearest) <= radius) {
            hitAny = 1;
            lineA.mOrigin = lineNearest.mStart;
            lineB.mOrigin = lineNearest.mEnd;
            lineA.mDirection = backDir;
            lineB.mDirection = edgeDir.GetNormalize();
            edgeResult[i] = FindSegmentContact(hits[i], capsuleSeg, lineA, edges[i], lineB, radius);
        }
    }
    if (!hitAny) {
        return 0;
    }

    float bestDist = 1e16f;
    int bestIndex = -1;
    for (int i = 0; i < 3; i++) {
        if (edgeResult[i] == 0) {
            float squareDistance = (hits[i].mStart - start).GetSquareLength();
            if (bestDist > squareDistance) {
                bestDist = squareDistance;
                bestIndex = i;
                bestHit = hits[i];
            }
        }
    }
    if (bestIndex >= 0) {
        if (entry != 0) {
            entry->mPosition = bestHit.mStart;
            entry->mContact = bestHit.mEnd;
            entry->mHitType = ColliResult::HIT_TYPE_EDGE;
            entry->mContactNormal = (entry->mPosition - entry->mContact).GetNormalize();
        }
        return 1;
    }

    for (int i = 0; i < 3; i++) {
        cornerDist[i][0] = GetSquareDistance(edges[i].mStart, capsuleSeg, &cornerNearest[i][0]);
        cornerDist[i][1] = GetSquareDistance(edges[i].mEnd, capsuleSeg, &cornerNearest[i][1]);
    }
    float minDist = 1e16f;
    int minI = -1;
    int minJ = -1;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 2; j++) {
            if (minDist > cornerDist[i][j]) {
                minDist = cornerDist[i][j];
                minI = i;
                minJ = j;
            }
        }
    }
    // BUG: minDist is the square of the distance here too.
    if (minDist < radius) {
        Vector3 vertex;
        switch ((minI + minJ) % 3) {
        case 0:
            vertex = vertex0;
            break;
        case 1:
            vertex = vertex1;
            break;
        case 2:
            vertex = vertex2;
            break;
        }
        if (entry != 0) {
            entry->mHitType = ColliResult::HIT_TYPE_CORNER;
            Vector3 hit = GetSphereSurface(cornerNearest[minI][minJ], backDir, vertex, radius);
            entry->mContactNormal = (hit - vertex).GetNormalize();
            entry->mContact = vertex;
            entry->mPosition = hit;
        }
        return 1;
    }
    return 0;
}

bool HitCapsuleTriangle(ColliResult* entry, const Capsule& capsule, const Triangle& triangle) {
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_NONE;
    }
    float capsuleRadius = capsule.mRadius;
    float triangleRadius = triangle.mRadius;
    const Vector3& end = capsule.mEnd;
    const Vector3& center = triangle.mCenter;
    Vector3 move = end - capsule.mStart;
    Vector3 direction = move.GetNormalize();
    Vector3 toCenter = center - capsule.mStart;
    Vector3 diff = toCenter - direction * direction.Dot(toCenter);
    float square = diff.GetSquareLength();
    float radius = capsuleRadius + triangleRadius;
    if (square > radius * radius) {
        return false;
    }
    if (HitCapsuleVertices(entry, capsule.mStart, end, move, direction, triangle.mVertex0, triangle.mVertex1,
                           triangle.mVertex2, triangle.mNormal, center, capsuleRadius)) {
        if (entry != 0) {
            entry->mNormal = triangle.mNormal;
        }
        return true;
    }
    return false;
}

// The triangle is moved by the matrix, which scales it too.
bool HitCapsuleTriangle(ColliResult* entry, const Capsule& capsule, const Triangle& triangle,
                        const Matrix3x4& matrix, float scale) {
    if (entry != 0) {
        entry->mHitType = ColliResult::HIT_TYPE_NONE;
    }
    float capsuleRadius = capsule.mRadius;
    const Vector3& end = capsule.mEnd;
    Vector3 center = matrix * triangle.mCenter;
    float triangleRadius = triangle.mRadius * scale;
    Vector3 move = end - capsule.mStart;
    Vector3 direction = move.GetNormalize();
    Vector3 toCenter = center - capsule.mStart;
    Vector3 diff = toCenter - direction * direction.Dot(toCenter);
    float square = diff.GetSquareLength();
    float radius = capsuleRadius + triangleRadius;
    if (square > radius * radius) {
        return false;
    }
    Matrix3x4 rotation = matrix;
    rotation.m[0][3] = 0.0f;
    rotation.m[1][3] = 0.0f;
    rotation.m[2][3] = 0.0f;
    Vector3 normal = rotation * triangle.mNormal;
    normal.Normalize();
    Vector3 vertex0 = matrix * triangle.mVertex0;
    Vector3 vertex1 = matrix * triangle.mVertex1;
    Vector3 vertex2 = matrix * triangle.mVertex2;
    if (HitCapsuleVertices(entry, capsule.mStart, end, move, direction, vertex0, vertex1, vertex2, normal, center,
                           capsuleRadius)) {
        if (entry != 0) {
            entry->mNormal = normal;
        }
        return true;
    }
    return false;
}

} // namespace atn
