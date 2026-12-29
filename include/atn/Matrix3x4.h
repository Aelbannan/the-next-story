#pragma once
#ifndef ATN_MATRIX3X4_H
#define ATN_MATRIX3X4_H

#include <string.h>

#include "atn/Vector3.h"

namespace atn {

// sizeof 0x30, row-major with the translation in column 3 (passed to PSMTX*).
class Matrix3x4 {
public:
    Matrix3x4() {}
    // Inline asm like the one of operator=; the game's copies do not go through that function. Both use pointers to
    // float: with pointers to the class every copy counts one instruction more for the scheduler and the registers of
    // the copy loops are swapped (0x80513EC8, 0x80090C58).
    Matrix3x4(const Matrix3x4& other) {
        register const float* src = (const float*)&other;
        register float* dst = (float*)this;
        asm {
            psq_l f1, 0(src), 0, 0
            psq_l f2, 8(src), 0, 0
            psq_l f3, 16(src), 0, 0
            psq_l f4, 24(src), 0, 0
            psq_l f5, 32(src), 0, 0
            psq_l f6, 40(src), 0, 0
            psq_st f1, 0(dst), 0, 0
            psq_st f2, 8(dst), 0, 0
            psq_st f3, 16(dst), 0, 0
            psq_st f4, 24(dst), 0, 0
            psq_st f5, 32(dst), 0, 0
            psq_st f6, 40(dst), 0, 0
        }
    }
    // Inlined in atn::BlendMatrices and ModelBase::GetBoundSphere: the values are calculated from the last to
    // the first, like arguments.
    Matrix3x4(float m00, float m01, float m02, float m03, float m10, float m11, float m12, float m13, float m20,
              float m21, float m22, float m23) {
        m[0][0] = m00;
        m[0][1] = m01;
        m[0][2] = m02;
        m[0][3] = m03;
        m[1][0] = m10;
        m[1][1] = m11;
        m[1][2] = m12;
        m[1][3] = m13;
        m[2][0] = m20;
        m[2][1] = m21;
        m[2][2] = m22;
        m[2][3] = m23;
    }

    // Inline asm: copies in the game use these fixed registers whatever code surrounds them.
    Matrix3x4& operator=(const Matrix3x4& other) {
        register const float* src = (const float*)&other;
        register float* dst = (float*)this;
        asm {
            psq_l f1, 0(src), 0, 0
            psq_l f2, 8(src), 0, 0
            psq_l f3, 16(src), 0, 0
            psq_l f4, 24(src), 0, 0
            psq_l f5, 32(src), 0, 0
            psq_l f6, 40(src), 0, 0
            psq_st f1, 0(dst), 0, 0
            psq_st f2, 8(dst), 0, 0
            psq_st f3, 16(dst), 0, 0
            psq_st f4, 24(dst), 0, 0
            psq_st f5, 32(dst), 0, 0
            psq_st f6, 40(dst), 0, 0
        }
        return *this;
    }

    // Also out of line at 0x8000D0F8; the name is descriptive. Reads the y, x and z of the last column in this order at
    // 0x8019A524, 0x8019EAF0, 0x8019F530 and 0x8019FBE0.
    Vector3 GetTranslation() const { return Vector3(m[0][3], m[1][3], m[2][3]); }

    // 0x801479E4; the name is descriptive.
    void SetTranslation(const Vector3& translation) {
        m[0][3] = translation.x;
        m[1][3] = translation.y;
        m[2][3] = translation.z;
    }

    // Inlined in eff::NB_EFF_DIRECTOR::Emit, where all three values are read before the first is written;
    // the name is descriptive.
    void SetTranslation(float x, float y, float z) {
        m[0][3] = x;
        m[1][3] = y;
        m[2][3] = z;
    }

    // 0x80551E54; the name is descriptive.
    static Matrix3x4 GetIdentity() {
        Matrix3x4 matrix;
        matrix.SetIdentity();
        return matrix;
    }
    // Inlined in AddProjectedShadowStages and Em203GreaterDaemon::TargetLine::Clear, the name is descriptive.
    static Matrix3x4 GetZero() {
        Matrix3x4 matrix;
        memset(&matrix, 0, sizeof(matrix));
        return matrix;
    }
    // One chain for each value: the game stores from the last element to the first (0x800C2EE0).
    void SetIdentity() {
        m[0][1] = m[0][2] = m[0][3] = m[1][0] = m[1][2] = m[1][3] = m[2][0] = m[2][1] = m[2][3] = 0.0f;
        m[0][0] = m[1][1] = m[2][2] = 1.0f;
    }

    // Weak functions in the game, the names are descriptive. The bodies of the first four are in
    // atn/MatrixUtil.h.
    Matrix3x4& PreMultiply(const Matrix3x4& other);  // 0x801495E8, name descriptive: other * this
    void RotateXYZ(float x, float y, float z);       // 0x801496A8, name descriptive: turns it around x, y and z
    void RotateZ(float angle);      // 0x80144ED4, name descriptive: turns it around the z axis
    void RotateX(float angle);      // inlined in gmk::SwingObject::TurnNode, the name is descriptive
    void Rotate(const Vector3& rotation);
    void RotateYXZ(const Vector3& rotation);
    void RotateYXZ(float x, float y, float z);
    void Translate(const Vector3& translation);  // 0x8010F67C, name descriptive: translation from the right
    void Scale(const Vector3& scale);  // 0x80372754, name descriptive: scaling from the right
    void Scale(float x, float y, float z);
    // Inlined in CharaTask::Update (0x80146508); the offset is copied, so it is passed by value.
    // The name is descriptive.
    void AddTranslation(Vector3 offset) { SetTranslation(GetTranslation() + offset); }
    void Translate(float x, float y, float z);
    // Inlined in Camera::CalcMatrix; the name is descriptive.
    void SetLookAt(const Vector3& position, const Vector3& target, const Vector3& up);
    // Weak at 0x8008CD50: first this matrix and then the other one. Probably the real operator* of the game, because
    // the vectors are written in front of the matrix too.
    Matrix3x4 GetPreMultiplied(const Matrix3x4& other) const;  // 0x8008CD50, name descriptive
    Matrix3x4& operator*=(const Matrix3x4& other);
    void RotateY(float angle);      // 0x80149624, name descriptive: turns it around the y axis
    void ClearTranslation() {       // 0x8010F668, name descriptive
        m[0][3] = 0.0f;
        m[1][3] = 0.0f;
        m[2][3] = 0.0f;
    }

    // The first two rows. Inlined in LensFlare::DrawFlares like the last row below; the names are descriptive.
    Vector3 GetRow0() const { return Vector3(m[0][0], m[0][1], m[0][2]); }
    Vector3 GetRow1() const { return Vector3(m[1][0], m[1][1], m[1][2]); }

    // Weak functions in ActionActor.cpp, names descriptive. The body of the first is in atn/MatrixUtil.h.
    void Invert();                  // inlined in GraphicsDevice::SetLight, the name is descriptive
    void Transpose();                                                                    // 0x80551E98
    Vector3 GetRow2() const { return Vector3(m[2][0], m[2][1], m[2][2]); }      // 0x80551DE0: the last row

    float m[3][4];  // +0x00
};

}  // namespace atn

#endif  // ATN_MATRIX3X4_H
