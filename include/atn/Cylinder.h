#pragma once
#ifndef ATN_CYLINDER_H
#define ATN_CYLINDER_H

#include "atn/Sphere.h"
#include "atn/Vector3.h"

namespace atn {

// Upright cylinder of a map area, sizeof 0x14 (0x80494354). The name of the class is descriptive, from the word
// AREA_CYLINDER of the map file.
class Cylinder {
public:
    // 0x80070D04, name descriptive: whether the sphere touches the cylinder
    bool IsTouching(const Sphere& sphere) const;

    Vector3 mPosition;  // +0x00: center of the bottom
    float mRadius;      // +0x0C
    float mHeight;      // +0x10
};

}  // namespace atn

#endif  // ATN_CYLINDER_H
