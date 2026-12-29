#pragma once
#ifndef ATN_COLLIUTIL_H
#define ATN_COLLIUTIL_H

#include "atn/ColliBase.h"
#include "atn/ColliBox.h"

namespace atn {

// Squared distances. The nearest points are stored if the pointer is not null.
float GetSquareDistance(const Vector3& point, const Line& line, Vector3* nearest);  // 0x80050900, name descriptive
// 0x80050A1C, name descriptive
float GetSquareDistance(const Vector3& point, const Segment& segment, Vector3* nearest);
float GetSquareDistance(const Line& a, const Line& b, Segment* nearest);            // 0x80050C38, name descriptive
// The last pointer gets the nearest points of the two endless lines.
// 0x80050E18, name descriptive
float GetSquareDistance(const Segment& a, const Segment& b, Segment* nearest, Segment* lineNearest);

// Do the two shapes touch.
bool IsOverlap(const Sphere& a, const Sphere& b);  // 0x80051A88, name descriptive
bool IsOverlap(const Sphere& sphere, const Capsule& capsule);  // 0x80051B14, name descriptive
bool IsOverlap(const Segment& segment, const Sphere& sphere);  // 0x80051B70, name descriptive
bool IsOverlap(const Segment& segment, const Capsule& capsule);  // 0x80051BC4, name descriptive
bool IsOverlap(const Capsule& capsule, const Sphere& sphere);              // 0x80051C10, name descriptive
bool IsOverlap(const Capsule& a, const Capsule& b);                        // 0x80051C78, name descriptive
bool IsOverlap(const Sphere& sphere, const Box& box);                      // 0x80051CD8, name descriptive
bool IsOverlap(const Segment& segment, const Box& box);                        // 0x80051E90, name descriptive
bool IsOverlap(const Capsule& capsule, const Box& box);                        // 0x800520F0, name descriptive

// Tests with a result, which may be null. The first shape is the one that moves.
bool HitSphereSphere(ColliResult* entry, const Sphere& sphere, const Sphere& other);  // 0x800523A0, name descriptive
// 0x8005256C, name descriptive
bool HitSphereCapsule(ColliResult* entry, const Sphere& sphere, const Capsule& capsule);
// 0x80053254, name descriptive
bool HitSphereTriangle(ColliResult* entry, const Sphere& sphere, const Triangle& triangle);
bool HitSphereTriangle(ColliResult* entry, const Sphere& sphere, const Triangle& triangle, const Matrix3x4& matrix,
                       float scale);  // 0x8005339C, name descriptive
int HitSegmentSphere(ColliResult* entry, const Segment& segment, const Sphere& sphere);  // 0x8005361C, name descriptive
// 0x80053BD0, name descriptive
int HitSegmentCapsule(ColliResult* entry, const Segment& segment, const Capsule& capsule);
// 0x80054038, name descriptive
bool HitSegmentTriangle(ColliResult* entry, const Segment& segment, const Triangle& triangle);
// 0x8005454C, name descriptive
bool HitSegmentBox(ColliResult* entry, const Segment& segment, const Box& box);
int HitCapsuleSphere(ColliResult* entry, const Capsule& capsule, const Sphere& sphere);  // 0x800551BC, name descriptive
bool HitCapsuleCapsule(ColliResult* entry, const Capsule& a, const Capsule& b);  // 0x80055810, name descriptive
// 0x8005691C, name descriptive
bool HitCapsuleTriangle(ColliResult* entry, const Capsule& capsule, const Triangle& triangle);
bool HitCapsuleTriangle(ColliResult* entry, const Capsule& capsule, const Triangle& triangle,
                        const Matrix3x4& matrix, float scale);  // 0x80056AE8, name descriptive

}  // namespace atn

#endif  // ATN_COLLIUTIL_H
