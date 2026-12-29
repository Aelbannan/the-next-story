#pragma once
#ifndef ATN_MATRIX4X4_H
#define ATN_MATRIX4X4_H

namespace atn {

// sizeof 0x40, row-major (passed to PSMTX44*).
class Matrix4x4 {
public:
    Matrix4x4() {}
    // Inline asm like the one of operator=; the game's copies do not go through that function. Both use pointers to
    // float: with pointers to the class every copy counts one instruction more for the scheduler and the registers of
    // the copy loops are swapped (0x80513EC8, 0x80090C58).
    Matrix4x4(const Matrix4x4& other) {
        register const float* src = (const float*)&other;
        register float* dst = (float*)this;
        asm {
            psq_l f1, 0(src), 0, 0
            psq_l f2, 8(src), 0, 0
            psq_l f3, 16(src), 0, 0
            psq_l f4, 24(src), 0, 0
            psq_l f5, 32(src), 0, 0
            psq_l f6, 40(src), 0, 0
            psq_l f7, 48(src), 0, 0
            psq_l f8, 56(src), 0, 0
            psq_st f1, 0(dst), 0, 0
            psq_st f2, 8(dst), 0, 0
            psq_st f3, 16(dst), 0, 0
            psq_st f4, 24(dst), 0, 0
            psq_st f5, 32(dst), 0, 0
            psq_st f6, 40(dst), 0, 0
            psq_st f7, 48(dst), 0, 0
            psq_st f8, 56(dst), 0, 0
        }
    }

    // Inline asm: copies in the game use these fixed registers whatever code surrounds them.
    Matrix4x4& operator=(const Matrix4x4& other) {
        register const float* src = (const float*)&other;
        register float* dst = (float*)this;
        asm {
            psq_l f1, 0(src), 0, 0
            psq_l f2, 8(src), 0, 0
            psq_l f3, 16(src), 0, 0
            psq_l f4, 24(src), 0, 0
            psq_l f5, 32(src), 0, 0
            psq_l f6, 40(src), 0, 0
            psq_l f7, 48(src), 0, 0
            psq_l f8, 56(src), 0, 0
            psq_st f1, 0(dst), 0, 0
            psq_st f2, 8(dst), 0, 0
            psq_st f3, 16(dst), 0, 0
            psq_st f4, 24(dst), 0, 0
            psq_st f5, 32(dst), 0, 0
            psq_st f6, 40(dst), 0, 0
            psq_st f7, 48(dst), 0, 0
            psq_st f8, 56(dst), 0, 0
        }
        return *this;
    }

    // Inlined in Camera::CalcMatrix; the names are descriptive. The angle is in radians.
    void SetPerspective(float angle, float aspect, float nearClip, float farClip);
    void SetOrtho(float top, float bottom, float left, float right, float nearClip, float farClip);

    float m[4][4];  // +0x00
};

}  // namespace atn

#endif  // ATN_MATRIX4X4_H
