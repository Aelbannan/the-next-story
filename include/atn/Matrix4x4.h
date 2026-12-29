#pragma once
#ifndef ATN_MATRIX4X4_H
#define ATN_MATRIX4X4_H

#include <string.h>

namespace atn {

// sizeof 0x40, row-major (passed to PSMTX44*).
class Matrix4x4 {
public:
    Matrix4x4() {}
    Matrix4x4(const Matrix4x4& other) = default;

    Matrix4x4& operator=(const Matrix4x4& other) = default;

    // Inlined in Camera::CalcMatrix; the names are descriptive. The angle is in radians.
    void SetPerspective(float angle, float aspect, float nearClip, float farClip);
    void SetOrtho(float top, float bottom, float left, float right, float nearClip, float farClip);

    float m[4][4];  // +0x00
};

}  // namespace atn

#endif  // ATN_MATRIX4X4_H
