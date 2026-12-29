#pragma once
#ifndef ATN_MATRIXUTIL_H
#define ATN_MATRIXUTIL_H

#include "atn/MathUtil.h"
#include "atn/Matrix3x4.h"
#include "atn/Matrix4x4.h"
#include "atn/Quaternion.h"
#include "atn/Vector2.h"
#include "atn/Vector3.h"
#include "atn/Vector4.h"

#include <float.h>
#include <macros.h>
#include <math.h>
#include <revolution/MTX.h>
#include <revolution/mtx/quat.h>
#include <string.h>

// From nw4r/math/math_triangular.h; an angle of 256 is a full turn.
namespace nw4r {
namespace math {
void SinCosFIdx(float* sin, float* cos, float angle);
}  // namespace math
}  // namespace nw4r

// Math helpers that the game inlines everywhere. None of the names is recovered.
inline float atan2f(float y, float x) { return (float)atan2(y, x); }  // stands in for the math.h function

namespace atn {

inline float Vector3::GetLengthXZ() const {  // 0x801C3910, name descriptive
    return sqrt(GetSquareLengthXZ());
}

inline void Vector3::Transform(const Matrix3x4& matrix) {  // 0x80011410, name descriptive
    PSMTXMultVec(matrix.m, (const Vec*)this, (Vec*)this);
}

inline void Matrix3x4::Invert() {
    PSMTXInverse(m, m);
}

inline void Matrix3x4::Transpose() {
    PSMTXTranspose(m, m);
}

template <typename Matrix>
inline Vector3 Vector3::GetTransformed(const Matrix& matrix) const {  // 0x8010F6FC, name descriptive
    Vector3 result(*this);
    result.Transform(matrix);
    return result;
}

inline Matrix3x4 ScaleMatrix(const Vector3& scale) {
    Matrix3x4 result;
    PSMTXScale(result.m, scale.x, scale.y, scale.z);
    return result;
}

// Inlined in D3AnimeInstance::DrawLayout. The name is descriptive.
inline Matrix3x4 ScaleMatrix(float x, float y, float z) {
    return ScaleMatrix(Vector3(x, y, z));
}

inline Matrix3x4 RotMatrix(char axis, float angle) {
    Matrix3x4 result;
    PSMTXRotRad(result.m, axis, angle);
    return result;
}

// Out of line at 0x800F80A8. The name is descriptive.
inline Matrix3x4 TransMatrix(const Vector3& v) {
    Matrix3x4 result;
    PSMTXTrans(result.m, v.x, v.y, v.z);
    return result;
}

// 0x80323C34. The name is descriptive.
inline Matrix3x4 TransMatrix(float x, float y, float z) {
    return TransMatrix(Vector3(x, y, z));
}

inline Matrix3x4 RotMatrix(const Vector3& axis, float angle) {
    Matrix3x4 result;
    PSMTXRotAxisRad(result.m, (const Vec*)&axis, angle);
    return result;
}

// 0x8013A13C
inline Matrix3x4 RotMatrixY(float angle) {
    Matrix3x4 result;
    PSMTXRotRad(result.m, 'y', angle);
    return result;
}

// 0x8028CFB0
inline Matrix3x4 RotMatrixX(float angle) {
    Matrix3x4 result;
    PSMTXRotRad(result.m, 'x', angle);
    return result;
}

// 0x802A3D64
inline Matrix3x4 RotMatrixZ(float angle) {
    Matrix3x4 result;
    PSMTXRotRad(result.m, 'z', angle);
    return result;
}

// 0x8001336C: the matrix without its translation.
inline Matrix3x4 GetRotationMatrix(const Matrix3x4& matrix) {
    Matrix3x4 result(matrix);
    result.m[0][3] = 0.0f;
    result.m[1][3] = 0.0f;
    result.m[2][3] = 0.0f;
    return result;
}

inline Matrix3x4 operator*(const Matrix3x4& a, const Matrix3x4& b) {
    Matrix3x4 result;
    PSMTXConcat(a.m, b.m, result.m);
    return result;
}

inline Matrix3x4 Matrix3x4::GetPreMultiplied(const Matrix3x4& other) const {  // 0x8008CD50, name descriptive
    Matrix3x4 result;
    PSMTXConcat(other.m, m, result.m);
    return result;
}

// Compares the bytes, inlined in ModelBase::UpdateDrawMatrices.
inline bool operator==(const Matrix3x4& a, const Matrix3x4& b) {
    return memcmp(&a, &b, sizeof(Matrix3x4)) == 0;
}

// Component by component; inlined in ModelBase::GetBoundSphere and atn::BlendMatrices. The operators are descriptive.
inline Matrix3x4 operator*(const Matrix3x4& matrix, float scale) {
    return Matrix3x4(matrix.m[0][0] * scale, matrix.m[0][1] * scale, matrix.m[0][2] * scale, matrix.m[0][3] * scale,
                     matrix.m[1][0] * scale, matrix.m[1][1] * scale, matrix.m[1][2] * scale, matrix.m[1][3] * scale,
                     matrix.m[2][0] * scale, matrix.m[2][1] * scale, matrix.m[2][2] * scale, matrix.m[2][3] * scale);
}

inline Matrix3x4 operator*(float scale, const Matrix3x4& matrix) {  // inlined in atn::BlendMatrices
    return matrix * scale;
}

inline Matrix3x4 operator+(const Matrix3x4& a, const Matrix3x4& b) {
    return Matrix3x4(a.m[0][0] + b.m[0][0], a.m[0][1] + b.m[0][1], a.m[0][2] + b.m[0][2], a.m[0][3] + b.m[0][3],
                     a.m[1][0] + b.m[1][0], a.m[1][1] + b.m[1][1], a.m[1][2] + b.m[1][2], a.m[1][3] + b.m[1][3],
                     a.m[2][0] + b.m[2][0], a.m[2][1] + b.m[2][1], a.m[2][2] + b.m[2][2], a.m[2][3] + b.m[2][3]);
}

inline Matrix3x4& operator+=(Matrix3x4& matrix, const Matrix3x4& other) {
    matrix.m[0][0] += other.m[0][0];
    matrix.m[0][1] += other.m[0][1];
    matrix.m[0][2] += other.m[0][2];
    matrix.m[0][3] += other.m[0][3];
    matrix.m[1][0] += other.m[1][0];
    matrix.m[1][1] += other.m[1][1];
    matrix.m[1][2] += other.m[1][2];
    matrix.m[1][3] += other.m[1][3];
    matrix.m[2][0] += other.m[2][0];
    matrix.m[2][1] += other.m[2][1];
    matrix.m[2][2] += other.m[2][2];
    matrix.m[2][3] += other.m[2][3];
    return matrix;
}

// Inlined in ReplayBuffer::SetFrameModels and PlayHomingBullets.
inline Matrix3x4& operator*=(Matrix3x4& matrix, float scale) {
    matrix.m[0][0] *= scale;
    matrix.m[0][1] *= scale;
    matrix.m[0][2] *= scale;
    matrix.m[0][3] *= scale;
    matrix.m[1][0] *= scale;
    matrix.m[1][1] *= scale;
    matrix.m[1][2] *= scale;
    matrix.m[1][3] *= scale;
    matrix.m[2][0] *= scale;
    matrix.m[2][1] *= scale;
    matrix.m[2][2] *= scale;
    matrix.m[2][3] *= scale;
    return matrix;
}

// Transforms a point.
inline Vector3 operator*(const Matrix3x4& matrix, const Vector3& v) {
    Vector3 result(v);
    PSMTXMultVec(matrix.m, (const Vec*)&result, (Vec*)&result);
    return result;
}

inline Matrix3x4 GetInverse(const Matrix3x4& matrix) {
    Matrix3x4 result(matrix);
    PSMTXInverse(result.m, result.m);
    return result;
}

// Inlined in eff::DrawModelsAndStrips, the name is descriptive.
inline Matrix3x4 GetTranspose(const Matrix3x4& matrix) {
    Matrix3x4 result(matrix);
    PSMTXTranspose(result.m, result.m);
    return result;
}

inline Vector3 operator*(const Vector3& v, const Matrix3x4& matrix) {  // 0x8010F6FC
    Vector3 result = v;
    result.Transform(matrix);
    return result;
}

inline void Matrix3x4::RotateY(float angle) {
    *this = *this * RotMatrix('y', angle);
}

inline Matrix3x4& Matrix3x4::operator*=(const Matrix3x4& other) {
    *this = *this * other;
    return *this;
}

inline void Matrix3x4::RotateX(float angle) {
    *this = *this * RotMatrix('x', angle);
}

inline void Matrix3x4::RotateZ(float angle) {
    *this = *this * RotMatrix('z', angle);
}

inline Matrix3x4& Matrix3x4::PreMultiply(const Matrix3x4& other) {
    PSMTXConcat(other.m, m, m);
    return *this;
}

// Rotation around x, then y, then z.
inline Matrix3x4 EulerMatrix(const Vector3& rotation) {
    Matrix3x4 result;
    result.SetIdentity();
    if (0.0f != rotation.z) {
        result = result * RotMatrix('z', rotation.z);
    }
    if (0.0f != rotation.y) {
        result = result * RotMatrix('y', rotation.y);
    }
    if (0.0f != rotation.x) {
        result = result * RotMatrix('x', rotation.x);
    }
    return result;
}

// The overload is seen in GameCamera::StartRollBack, StartBirdView and ApplySwing.
inline Matrix3x4 EulerMatrix(float x, float y, float z) {
    return EulerMatrix(Vector3(x, y, z));
}

// The name is descriptive, inlined in CharaTask::AttachArms.
inline void Matrix3x4::Translate(float x, float y, float z) {
    *this *= TransMatrix(Vector3(x, y, z));
}

// Multiplies with a scaling from the right. The name is descriptive, seen in
// Em203GreaterDaemon::StartTargetLine and UpdateTargetLines.
inline void Matrix3x4::Scale(float x, float y, float z) {
    Scale(Vector3(x, y, z));
}

inline void Matrix3x4::Translate(const Vector3& translation) {  // 0x8010F67C, name descriptive
    *this = *this * TransMatrix(translation);
}

inline void Matrix3x4::Scale(const Vector3& scale) {
    *this = *this * ScaleMatrix(scale);
}

// Multiplies with a rotation from the right. The name is descriptive, seen in
// Em203GreaterDaemon::StartTargetLine and UpdateTargetLines.
inline void Matrix3x4::Rotate(const Vector3& rotation) {
    Matrix3x4 result;
    PSMTXConcat(m, EulerMatrix(rotation).m, result.m);
    *this = result;
}

inline void Matrix3x4::RotateXYZ(float x, float y, float z) {
    Matrix3x4 result;
    PSMTXConcat(m, EulerMatrix(x, y, z).m, result.m);
    *this = result;
}

// 0x801498D8, name descriptive: the inverse.
inline Quaternion InverseQuaternion(const Quaternion& rotation) {
    Quaternion result(rotation);
    PSQUATInverse((const ::Quaternion*)&result, (::Quaternion*)&result);
    return result;
}

// 0x80147A08, name descriptive.
inline Matrix3x4 QuatMatrix(const Quaternion& rotation) {
    Matrix3x4 result;
    PSMTXQuat(result.m, (const ::Quaternion*)&rotation);
    return result;
}

// Inlined in gmk::Chain::CalcNodeMatrices; the name is descriptive.
inline Quaternion MatrixToQuaternion(const Matrix3x4& matrix) {
    Quaternion result;
    C_QUATMtx((::Quaternion*)&result, matrix.m);
    return result;
}

inline void Quaternion::SetRotation(float angleX, float angleY, float angleZ) {
    float sinZ, sinY, sinX;
    float cosZ, cosY, cosX;
    nw4r::math::SinCosFIdx(&sinX, &cosX, 256.0f / (2.0f * (float)M_PI) * (angleX / 2.0f));
    nw4r::math::SinCosFIdx(&sinY, &cosY, 256.0f / (2.0f * (float)M_PI) * (angleY / 2.0f));
    nw4r::math::SinCosFIdx(&sinZ, &cosZ, 256.0f / (2.0f * (float)M_PI) * (angleZ / 2.0f));
    float cosYZ = cosY * cosZ;
    float sinYZ = sinY * sinZ;
    w = cosX * cosYZ + sinX * sinYZ;
    x = sinX * cosYZ - cosX * sinYZ;
    y = cosZ * (cosX * sinY) + sinZ * (sinX * cosY);
    z = sinZ * (cosX * cosY) - cosZ * (sinX * sinY);
}

// 0x805BB510, name descriptive: rotation around y.
inline Quaternion RotQuaternionY(float angle) {
    Quaternion result;
    Vector3 axis(0.0f, 1.0f, 0.0f);
    C_QUATRotAxisRad((::Quaternion*)&result, (const Vec*)&axis, angle);
    return result;
}

// 0x805BB548, name descriptive: spherical interpolation. Inlined in Event::TurnDirection.
inline Quaternion SlerpQuaternion(const Quaternion& a, const Quaternion& b, float rate) {
    Quaternion result;
    C_QUATSlerp((const ::Quaternion*)&a, (const ::Quaternion*)&b, (::Quaternion*)&result, rate);
    return result;
}

// 0x801498F0, name descriptive: the rotations around x, y and z.
inline Quaternion RotQuaternion(const Vector3& rotation) {
    Quaternion result;
    float x = rotation.x;
    float y = rotation.y;
    float z = rotation.z;
    result.SetRotation(x, y, z);
    return result;
}

// Multiplies with a rotation from the right, like the function of Matrix3x4.
inline void Quaternion::Rotate(const Vector3& rotation) {
    *this = RotQuaternion(rotation) * *this;
}

inline Vector3 GetRow(const Matrix3x4& matrix, int row) {
    return Vector3(matrix.m[row][0], matrix.m[row][1], matrix.m[row][2]);
}

inline Vector3 GetScale(const Matrix3x4& matrix) {
    return Vector3(Vector3(matrix.m[0][0], matrix.m[1][0], matrix.m[2][0]).GetLength(),
                   Vector3(matrix.m[0][1], matrix.m[1][1], matrix.m[2][1]).GetLength(),
                   Vector3(matrix.m[0][2], matrix.m[1][2], matrix.m[2][2]).GetLength());
}

inline Vector3 GetTranslation(const Matrix3x4& matrix) {
    return Vector3(matrix.m[0][3], matrix.m[1][3], matrix.m[2][3]);
}

// Inlined in Scene::SetReflectPlane.
inline void SetRow(Matrix3x4& matrix, int row, const Vector3& v) {
    matrix.m[row][0] = v.x;
    matrix.m[row][1] = v.y;
    matrix.m[row][2] = v.z;
}

inline void SetRow(Matrix4x4& matrix, int row, const Vector3& v) {
    matrix.m[row][0] = v.x;
    matrix.m[row][1] = v.y;
    matrix.m[row][2] = v.z;
}

inline void SetTranslation(Matrix4x4& matrix, const Vector3& v) {
    matrix.m[0][3] = v.x;
    matrix.m[1][3] = v.y;
    matrix.m[2][3] = v.z;
}

// The rows are read with the getters: the weak GetRow2 (0x80551DE0) stands in ActionActor.cpp at the place where
// UpdateActorPosition first needs GetRotationFromDirection.
inline Matrix4x4 ToMatrix4x4(const Matrix3x4& matrix) {
    Matrix4x4 result;
    result.m[0][3] = 0.0f;
    result.m[1][3] = 0.0f;
    result.m[2][3] = 0.0f;
    result.m[3][0] = 0.0f;
    result.m[3][1] = 0.0f;
    result.m[3][2] = 0.0f;
    result.m[3][3] = 1.0f;
    SetRow(result, 0, matrix.GetRow0());
    SetRow(result, 1, matrix.GetRow1());
    SetRow(result, 2, matrix.GetRow2());
    SetTranslation(result, GetTranslation(matrix));
    return result;
}

inline float Abs(float value) {  // 0x80011220, name descriptive: absolute value
    return fabsf(value);
}

inline Vector3 operator*(const Matrix4x4& matrix, const Vector3& v) {
    Vector3 result(v);
    PSMTX44MultVec(matrix.m, (const Vec*)&result, (Vec*)&result);
    return result;
}

// Turns a direction into the rotation around x and y that points along it.
inline void DirectionToRotation(Vector3& v) {
    Vector3 rotation;
    if (Abs(v.z) < FLT_EPSILON) {
        rotation.y = v.x > 0.0f ? M_PI / 2 : -M_PI / 2;
    } else {
        rotation.y = atan2f(v.x, v.z);
    }
    Matrix4x4 matrix = ToMatrix4x4(RotMatrixY(-rotation.y));
    Vector3 direction = matrix * v;
    if (Abs(direction.z) < FLT_EPSILON) {
        rotation.x = -(direction.y > 0.0f ? M_PI / 2 : -M_PI / 2);
    } else {
        rotation.x = -atan2f(direction.y, direction.z);
    }
    rotation.z = 0.0f;
    v = rotation;
}

// Weak function in the game: small functions inline it, large ones call it (0x80011034, name descriptive).
inline Vector3 GetRotationFromDirection(const Vector3& direction) {
    Vector3 rotation(direction);
    DirectionToRotation(rotation);
    return rotation;
}

// The same rotations in the order z, x, y; also out of line at 0x8030CA38, name descriptive.
inline Matrix3x4 RotMatrixZXY(const Vector3& rotation) {
    Matrix3x4 result;
    result.SetIdentity();
    if (0.0f != rotation.z) {
        result = result * RotMatrix('z', rotation.z);
    }
    if (0.0f != rotation.x) {
        result = result * RotMatrix('x', rotation.x);
    }
    if (0.0f != rotation.y) {
        result = result * RotMatrix('y', rotation.y);
    }
    return result;
}

// The overload is seen in Camera::CalcMatrix.
inline Matrix3x4 RotMatrixZXY(float x, float y, float z) {
    return RotMatrixZXY(Vector3(x, y, z));
}

// The same rotations in the order y, x, z; inlined in Em310Gargoyle::UpdateCollision. The name is descriptive.
inline Matrix3x4 EulerMatrixYXZ(const Vector3& rotation) {
    Matrix3x4 result;
    result.SetIdentity();
    if (0.0f != rotation.y) {
        result = result * RotMatrix('y', rotation.y);
    }
    if (0.0f != rotation.x) {
        result = result * RotMatrix('x', rotation.x);
    }
    if (0.0f != rotation.z) {
        result = result * RotMatrix('z', rotation.z);
    }
    return result;
}

// The overload is seen in Em316LaserSphere::SelectAction.
inline Matrix3x4 EulerMatrixYXZ(float x, float y, float z) {
    return EulerMatrixYXZ(Vector3(x, y, z));
}

inline void Matrix3x4::RotateYXZ(const Vector3& rotation) {
    Matrix3x4 result;
    PSMTXConcat(m, EulerMatrixYXZ(rotation).m, result.m);
    *this = result;
}

inline void Matrix3x4::RotateYXZ(float x, float y, float z) {
    Matrix3x4 result;
    PSMTXConcat(m, EulerMatrixYXZ(x, y, z).m, result.m);
    *this = result;
}

// 0x802A7964 and 0x802A7910.
inline float RadToDeg(float angle) {
    return 180.0f / (float)M_PI * angle;
}

inline void Matrix3x4::SetLookAt(const Vector3& position, const Vector3& target, const Vector3& up) {
    Matrix3x4 result;
    C_MTXLookAt(result.m, (const Vec*)&position, (const Vec*)&up, (const Vec*)&target);
    *this = result;
}

inline void Matrix4x4::SetPerspective(float angle, float aspect, float nearClip, float farClip) {
    Matrix4x4 result;
    C_MTXPerspective(result.m, RadToDeg(angle), aspect, nearClip, farClip);
    *this = result;
}

inline void Matrix4x4::SetOrtho(float top, float bottom, float left, float right, float nearClip, float farClip) {
    Matrix4x4 result;
    C_MTXOrtho(result.m, top, bottom, left, right, nearClip, farClip);
    *this = result;
}

// Orthographic projection. The order of the limits is not the one of Matrix4x4::SetOrtho. The name is descriptive.
inline Matrix4x4 OrthoMatrix(float left, float right, float top, float bottom, float nearClip, float farClip) {
    Matrix4x4 result;
    C_MTXOrtho(result.m, top, bottom, left, right, nearClip, farClip);
    return result;
}

// The direction in which something with this rotation looks. The name is descriptive.
inline Vector3 GetFront(const Vector3& rotation) {
    Vector3 front(0.0f, 0.0f, 1.0f);
    front.Transform(RotMatrixY(rotation.y));
    return front;
}

// Brings an angle into -180..180.
inline float NormalizeDegree(float angle) {
    float result = fmod(angle, 360.0);
    if (result > 180.0f) {
        result -= 360.0f;
    }
    if (result < -180.0f) {
        result += 360.0f;
    }
    return result;
}

inline float Fabs(float value) {  // 0x80013404, name descriptive: the same body as Abs
    return fabsf(value);
}

namespace math {

// 0x80122560, name descriptive: the third one with the body of atn::Abs, but another function
inline float Abs(float value) {
    return fabsf(value);
}

inline float DegreeToRadian(float degree) {  // 0x801125F8
    return (float)M_PI / 180.0f * degree;
}

inline float Cos(float angle) {  // 0x801C1060, name descriptive: the same body as cosf, but another function
    return (float)cos(angle);
}

inline float Sin(float angle) {  // 0x803D6E7C, name descriptive: the same body as sinf, but another function
    return (float)sin(angle);
}

}  // namespace math

// Weak at 0x80243EF8, name descriptive: turns the degrees of a rotation into radians.
inline void DegreeToRadian(Vector3& rotation) {
    rotation.x = math::DegreeToRadian(rotation.x);
    rotation.y = math::DegreeToRadian(rotation.y);
    rotation.z = math::DegreeToRadian(rotation.z);
}

// Brings an angle into -pi..pi. Inlined in chr::ControlThrustForCocoon::Execute, also out of line at 0x800133B0.
inline float NormalizeAngle(float angle) {
    angle = fmod(angle, 2 * M_PI);
    if (angle > (float)M_PI) {
        angle -= 2 * (float)M_PI;
    }
    if (angle < -(float)M_PI) {
        angle += 2 * (float)M_PI;
    }
    return angle;
}

// Angle between two angles, the short way round. Inlined; the name and the place are descriptive.
inline float LerpAngle(float from, float to, float rate) {
    float difference = to - from;
    if (difference > (float)M_PI) {
        return rate * (difference - 2 * (float)M_PI) + from;
    } else if (difference < -(float)M_PI) {
        return rate * (2 * (float)M_PI + difference) + from;
    }
    return rate * difference + from;
}

// The point of a segment that is the nearest one to another point. The name is descriptive.
inline Vector3 GetNearestPoint(const Vector3& start, const Vector3& end, const Vector3& point) {
    Vector3 direction = end - start;
    float squareLength = direction.GetSquareLength();
    if (Abs(squareLength) < FLT_EPSILON) {
        return start;
    }
    float rate = -direction.Dot(start - point) / squareLength;
    rate = MIN(MAX(rate, 0.0f), 1.0f);
    return start + direction * rate;
}

// Point of the Catmull-Rom curve through the four points, between b and c. Weak at 0x8028AC70, name descriptive.
inline Vector3 CatmullRom(const Vector3& a, const Vector3& b, const Vector3& c, const Vector3& d, float t) {
    float t2 = t * t;
    float t3 = t2 * t;
    return ((-t3 + 2.0f * t2 - t) * a + (3.0f * t3 - 5.0f * t2 + 2.0f) * b + (-3.0f * t3 + 4.0f * t2 + t) * c +
            (t3 - t2) * d) /
           2.0f;
}

// Inlined in Event::BlendAreaColorMatrix and Event::ActionColorMatrix::Update (0x80561BD4), the name is descriptive.
inline float Blend(float a, float b, float rateA) {
    return a * rateA + b * (1.0f - rateA);
}

}  // namespace atn

#endif  // ATN_MATRIXUTIL_H
