#pragma once
#ifndef ATN_SPHERE_H
#define ATN_SPHERE_H

#include "atn/Vector3.h"

namespace atn {

// sizeof 0x10: the frustum test (0x8004FF58) reads the centre and then the radius.
class Sphere {
public:
    Sphere() {}
    Sphere(const Vector3& center, float radius) : mCenter(center), mRadius(radius) {}
    // Inlined in gmk::ChickenManager::Unit::Unit.
    Sphere(float x, float y, float z, float radius) : mCenter(x, y, z), mRadius(radius) {}

    Vector3 mCenter;  // +0x00
    float mRadius;    // +0x0C
};

}  // namespace atn

#endif  // ATN_SPHERE_H
