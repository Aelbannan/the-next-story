#pragma once
#ifndef ATN_QUATERNION_H
#define ATN_QUATERNION_H

#include "atn/Vector3.h"

#include <nw4r/math/math_triangular.h>
#include <revolution/MTX.h>

namespace atn {

// sizeof 0x10: MotionBuffer keeps one between two Vector3 (0x800A08E0). The name is from the RSO.
class Quaternion {
public:
    Quaternion() {}  // 0x80149884
    Quaternion(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
    Quaternion(const Quaternion& other) { *this = other; }

    // 0x80149888. Inline asm: copies in the game use these fixed registers whatever code surrounds them.
    Quaternion& operator=(const Quaternion& other) {
        register const Quaternion* src = &other;
        register Quaternion* dst = this;
        asm {
            psq_l f1, 0(src), 0, 0
            psq_l f2, 8(src), 0, 0
            psq_st f1, 0(dst), 0, 0
            psq_st f2, 8(dst), 0, 0
        }
        return *this;
    }

    // Turns by q after this. Weak at 0x8014989C, inlined at 0x805687D8.
    Quaternion& operator*=(const Quaternion& q) {
        PSQUATMultiply((const ::Quaternion*)&q, (const ::Quaternion*)this, (::Quaternion*)this);
        return *this;
    }
    // The bodies are in atn/MatrixUtil.h.
    void SetRotation(float angleX, float angleY, float angleZ);  // inlined in 0x801498F0, the name is descriptive
    void Rotate(const Vector3& rotation);                       // inlined in 0x8011D844, the name is descriptive

    float x;  // +0x00
    float y;  // +0x04
    float z;  // +0x08
    float w;  // +0x0C
};

// The next two are inlined in Event::Camera::UpdateFirstPerson; the names are descriptive. The product turns
// by a first and then by b.
inline Quaternion operator*(const Quaternion& a, const Quaternion& b) {
    Quaternion result;
    PSQUATMultiply((const ::Quaternion*)&b, (const ::Quaternion*)&a, (::Quaternion*)&result);
    return result;
}

inline Quaternion RotQuaternion(const Vector3& axis, float angle) {
    Quaternion result;
    C_QUATRotAxisRad((::Quaternion*)&result, (const Vec*)&axis, angle);
    return result;
}

// Rotation around x (inlined at 0x805687C4). The name is descriptive.
inline Quaternion RotQuaternionX(float angle) {
    Quaternion result;
    Vector3 axis(1.0f, 0.0f, 0.0f);
    C_QUATRotAxisRad((::Quaternion*)&result, (const Vec*)&axis, angle);
    return result;
}

// The same rotation as EulerMatrix (inlined twice in Event::TurnDirection). The name is descriptive.
inline Quaternion EulerQuaternion(float x, float y, float z) {
    float sinZ, sinY, sinX;
    float cosZ, cosY, cosX;
    nw4r::math::SinCosRad(&sinX, &cosX, x / 2.0f);
    nw4r::math::SinCosRad(&sinY, &cosY, y / 2.0f);
    nw4r::math::SinCosRad(&sinZ, &cosZ, z / 2.0f);
    Quaternion result;
    float cosYZ = cosY * cosZ;
    float sinYZ = sinY * sinZ;
    result.w = cosX * cosYZ + sinX * sinYZ;
    result.x = sinX * cosYZ - cosX * sinYZ;
    result.y = cosZ * (cosX * sinY) + sinZ * (sinX * cosY);
    result.z = sinZ * (cosX * cosY) - cosZ * (sinX * sinY);
    return result;
}

inline Quaternion EulerQuaternion(const Vector3& rotation) {
    return EulerQuaternion(rotation.x, rotation.y, rotation.z);
}

}  // namespace atn

#endif  // ATN_QUATERNION_H
