#pragma once
#ifndef ATN_VECTOR3_H
#define ATN_VECTOR3_H

#include <revolution/MTX.h>

namespace atn {

class Matrix3x4;

// sizeof 0x0C, 4-byte aligned (0x2C-byte node pose holds one at +0x04 and +0x20).
class Vector3 {
public:
    Vector3() {}
    Vector3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    // Inlined in ColliTree::InitGrid: three floats of a file, read in the order x, y, z.
    explicit Vector3(const float* v) : x(v[0]), y(v[1]), z(v[2]) {}
    // Inline asm like the one of operator=; the game's copies do not go through that function.
    Vector3(const Vector3& other) {
        register const float* src = &other.x;
        register float* dst = &x;
        asm {
            psq_l f1, 0(src), 0, 0
            lfs f2, 8(src)
            psq_st f1, 0(dst), 0, 0
            stfs f2, 8(dst)
        }
    }

    // Inline asm: copies in the game use these fixed registers whatever code surrounds them.
    Vector3& operator=(const Vector3& other) {
        register const float* src = &other.x;
        register float* dst = &x;
        asm {
            psq_l f1, 0(src), 0, 0
            lfs f2, 8(src)
            psq_st f1, 0(dst), 0, 0
            stfs f2, 8(dst)
        }
        return *this;
    }

    void Set(float x_, float y_, float z_) {
        x = x_;
        y = y_;
        z = z_;
    }

    Vector3& operator+=(const Vector3& other) {
        x += other.x;
        y += other.y;
        z += other.z;
        return *this;
    }

    Vector3& operator*=(float scale) {
        x *= scale;
        y *= scale;
        z *= scale;
        return *this;
    }

    Vector3& operator-=(const Vector3& other) {
        x -= other.x;
        y -= other.y;
        z -= other.z;
        return *this;
    }

    // Inlined in ColliCapsule::UpdateGridPos.
    Vector3& operator/=(float divisor) {
        float scale = 1.0f / divisor;
        x *= scale;
        y *= scale;
        z *= scale;
        return *this;
    }

    Vector3 operator-() const { return Vector3(-x, -y, -z); }
    Vector3 operator+(const Vector3& other) const { return Vector3(x + other.x, y + other.y, z + other.z); }
    Vector3 operator-(const Vector3& other) const { return Vector3(x - other.x, y - other.y, z - other.z); }
    bool operator==(const Vector3& other) const { return x == other.x && y == other.y && z == other.z; }
    bool operator!=(const Vector3& other) const { return !(*this == other); }  // inlined in eff::UpdateParticle
    Vector3 operator*(float scale) const { return Vector3(x * scale, y * scale, z * scale); }
    // Inlined in eff::NB_EFF::Emit: multiplies every component, as the next one in DrawHelper::DrawCone.
    Vector3 operator*(const Vector3& other) const { return Vector3(x * other.x, y * other.y, z * other.z); }
    Vector3& operator*=(const Vector3& other) {
        x *= other.x;
        y *= other.y;
        z *= other.z;
        return *this;
    }
    Vector3 operator/(float divisor) const {
        float scale = 1.0f / divisor;
        return Vector3(x * scale, y * scale, z * scale);
    }

    Vector3 GetNormalize() const {
        Vector3 result(*this);
        result.Normalize();
        return result;
    }

    // Inlined in ModelBase::UpdateVisible; the name is descriptive.
    float GetDistance(const Vector3& other) const { return (*this - other).GetLength(); }
    // Inlined in atn::HitSegmentCapsule; the name is descriptive.
    bool IsZero() const { return 0.0f == x && 0.0f == y && 0.0f == z; }
    // Inlined in atn::HitSegmentTriangle; the name is descriptive. Is a component infinite (or not a number).
    bool IsInfinite() const { return IsInfinite(x) || IsInfinite(y) || IsInfinite(z); }
    static bool IsInfinite(float value) { return (*(unsigned int*)&value & 0x7F800000) == 0x7F800000; }
    float GetSquareLengthXZ() const { return x * x + z * z; }  // inlined in 0x80149A30, the name is descriptive
    float GetSquareLength() const { return PSVECSquareMag((const Vec*)this); }
    // inlined in gmk::Lemon::CheckHit, descriptive
    float GetSquareDistance(const Vector3& other) const { return (*this - other).GetSquareLength(); }

    // Weak functions in the game: small functions inline them, large ones call them. The names are descriptive.
    float GetLength() const { return PSVECMag((const Vec*)this); }      // 0x8000D3A4, name descriptive
    void Normalize() { PSVECNormalize((const Vec*)this, (Vec*)this); }  // 0x800F7FF0, name descriptive: normalizes
    float Dot(const Vector3& other) const {                             // 0x801A03E8, name descriptive: dot product
        return PSVECDotProduct((const Vec*)this, (const Vec*)&other);
    }

    Vector3 Cross(const Vector3& other) const {  // 0x8013C394, name descriptive: cross product
        Vector3 result;
        PSVECCrossProduct((const Vec*)this, (const Vec*)&other, (Vec*)&result);
        return result;
    }

    // 0x8012A218, name descriptive: applies a function to every component.
    void Apply(float (*function)(float)) {
        x = function(x);
        y = function(y);
        z = function(z);
    }

    // Inlined in the loop of Event::Camera::UpdateShake; the operators are descriptive.
    float& operator[](int index) { return (&x)[index]; }
    const float& operator[](int index) const { return (&x)[index]; }

    float GetLengthXZ() const;  // 0x801C3910: length without y; the body is in atn/MatrixUtil.h
    // 0x8010F6FC: transformed as a point. The game writes it behind the other weak functions of its first user
    // (0x8010F4BC), like the instance of a template; that the parameter is the type of the matrix is an inference.
    template <typename Matrix>
    Vector3 GetTransformed(const Matrix& matrix) const;
    void Transform(const Matrix3x4& matrix);  // 0x80011410: transforms in place as a point (PSMTXMultVec)

    float x;  // +0x00
    float y;  // +0x04
    float z;  // +0x08
};

// Out of line at 0x803FAE8C.
inline Vector3 operator*(float scale, const Vector3& v) {
    return v * scale;
}

}  // namespace atn

#endif  // ATN_VECTOR3_H
