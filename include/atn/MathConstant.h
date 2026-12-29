#pragma once
#ifndef ATN_MATHCONSTANT_H
#define ATN_MATHCONSTANT_H

#include "atn/Matrix3x4.h"
#include "atn/Quaternion.h"
#include "atn/Vector2.h"
#include "atn/Vector3.h"
#include "atn/Vector4.h"

// Constants of the mathematics (src/atn/MathConstant.cpp). VEC3_ZERO__Q23atn8constant is in LastWorld_tools.rso; the
// names of the others are descriptive, their namespace is that of VEC3_ZERO, which stands between them.

namespace atn {
namespace constant {

extern const Vector2 VEC2_ZERO;          // 0x807C7028, (0, 0)
extern const Vector3 VEC3_ZERO;          // 0x807C7030, (0, 0, 0)
extern const Vector4 VEC4_ZERO;          // 0x807C7040, (0, 0, 0, 0)
extern const Quaternion QUAT_IDENTITY;   // 0x807C7050, no rotation
extern const Matrix3x4 MTX34_IDENTITY;   // 0x807C7060, identity

}  // namespace constant
}  // namespace atn

#endif  // ATN_MATHCONSTANT_H
