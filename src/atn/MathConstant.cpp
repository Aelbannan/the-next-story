// Constants of the vector, quaternion and matrix classes. The name of the file is descriptive; the namespace
// atn::constant is known from LastWorld_tools.rso (VEC3_ZERO__Q23atn8constant).
#include "atn/Matrix3x4.h"
#include "atn/Quaternion.h"
#include "atn/Vector2.h"
#include "atn/Vector3.h"
#include "atn/Vector4.h"
#include "atn/MathConstant.h"

const atn::Vector2 atn::constant::VEC2_ZERO(0.0f, 0.0f);
const atn::Vector3 atn::constant::VEC3_ZERO(0.0f, 0.0f, 0.0f);
const atn::Vector4 atn::constant::VEC4_ZERO(0.0f, 0.0f, 0.0f, 0.0f);
const atn::Quaternion atn::constant::QUAT_IDENTITY(0.0f, 0.0f, 0.0f, 1.0f);
const atn::Matrix3x4 atn::constant::MTX34_IDENTITY(1.0f, 0.0f, 0.0f, 0.0f,
                                                   0.0f, 1.0f, 0.0f, 0.0f,
                                                   0.0f, 0.0f, 1.0f, 0.0f);
