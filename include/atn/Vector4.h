#pragma once
#ifndef ATN_VECTOR4_H
#define ATN_VECTOR4_H

#include "atn/MathUtil.h"

namespace atn {

// sizeof 0x10, 4-byte aligned.
class Vector4 {
public:
    Vector4() {}
    Vector4(float x, float y, float z, float w) : x(x), y(y), z(z), w(w) {}
    // Inline asm like the one of operator=; the game's copies do not go through that function.
    Vector4(const Vector4& other) {
        register const float* src = &other.x;
        register float* dst = &x;
        asm {
            psq_l f1, 0(src), 0, 0
            psq_l f2, 8(src), 0, 0
            psq_st f1, 0(dst), 0, 0
            psq_st f2, 8(dst), 0, 0
        }
    }

    // Inline asm: copies in the game use these fixed registers whatever code surrounds them.
    Vector4& operator=(const Vector4& other) {
        register const float* src = &other.x;
        register float* dst = &x;
        asm {
            psq_l f1, 0(src), 0, 0
            psq_l f2, 8(src), 0, 0
            psq_st f1, 0(dst), 0, 0
            psq_st f2, 8(dst), 0, 0
        }
        return *this;
    }

    // Inlined at 0x80331A14.
    Vector4 operator+(const Vector4& other) const {
        return Vector4(x + other.x, y + other.y, z + other.z, w + other.w);
    }
    Vector4 operator-(const Vector4& other) const {
        return Vector4(x - other.x, y - other.y, z - other.z, w - other.w);
    }
    Vector4 operator*(float scale) const { return Vector4(x * scale, y * scale, z * scale, w * scale); }

    // Like the one of Vector3; the loop over the four floats at 0x8043F908 needs it.
    float& operator[](int index) { return (&x)[index]; }

    // Like the one of Vector3; MP::SetMenuRenderConfig is only inlined in MP::Manager2::PrepareMenu with it,
    // else it has too many statements.
    void Set(float x_, float y_, float z_, float w_) {
        x = x_;
        y = y_;
        z = z_;
        w = w_;
    }

    float x;  // +0x00
    float y;  // +0x04
    float z;  // +0x08
    float w;  // +0x0C
};

}  // namespace atn

#endif  // ATN_VECTOR4_H
