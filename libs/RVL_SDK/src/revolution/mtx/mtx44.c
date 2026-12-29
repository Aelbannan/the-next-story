#include <math.h>
#include <revolution/MTX.h>

void C_MTXFrustum(Mtx44 mtx, f32 t, f32 b, f32 l, f32 r, f32 n, f32 f) {
    f32 invrange;

    invrange = 1.0f / (r - l);
    mtx[0][0] = 2.0f * n * invrange;
    mtx[0][1] = 0.0f;
    mtx[0][2] = invrange * (r + l);
    mtx[0][3] = 0.0f;

    invrange = 1.0f / (t - b);
    mtx[1][0] = 0.0f;
    mtx[1][1] = 2.0f * n * invrange;
    mtx[1][2] = invrange * (t + b);
    mtx[1][3] = 0.0f;

    invrange = 1.0f / (f - n);
    mtx[2][0] = 0.0f;
    mtx[2][1] = 0.0f;
    mtx[2][2] = -n * invrange;
    mtx[2][3] = invrange * -(f * n);

    mtx[3][0] = 0.0f;
    mtx[3][1] = 0.0f;
    mtx[3][2] = -1.0f;
    mtx[3][3] = 0.0f;
}

void C_MTXPerspective(Mtx44 mtx, f32 fovy, f32 aspect, f32 n, f32 f) {
    f32 rad, cot;
    f32 invrange;

    // Split so the retail .sdata2 pool order (0.5f before pi/180) is
    // reproduced: the 0.5f literal must be created before the folded
    // pi/180 constant.
    rad = 0.5f * fovy;
    rad = rad * (M_PI / 180.0f);
    cot = 1.0f / tanf(rad);

    mtx[0][0] = cot / aspect;
    mtx[0][1] = 0.0f;
    mtx[0][2] = 0.0f;
    mtx[0][3] = 0.0f;

    mtx[1][0] = 0.0f;
    mtx[1][1] = cot;
    mtx[1][2] = 0.0f;
    mtx[1][3] = 0.0f;

    invrange = 1.0f / (f - n);
    mtx[2][0] = 0.0f;
    mtx[2][1] = 0.0f;
    mtx[2][2] = -n * invrange;
    mtx[2][3] = invrange * -(f * n);

    mtx[3][0] = 0.0f;
    mtx[3][1] = 0.0f;
    mtx[3][2] = -1.0f;
    mtx[3][3] = 0.0f;
}

void C_MTXOrtho(Mtx44 mtx, f32 t, f32 b, f32 l, f32 r, f32 n, f32 f) {
    f32 invrange;

    invrange = 1.0f / (r - l);
    mtx[0][0] = 2.0f * invrange;
    mtx[0][1] = 0.0f;
    mtx[0][2] = 0.0f;
    mtx[0][3] = invrange * -(r + l);

    invrange = 1.0f / (t - b);
    mtx[1][0] = 0.0f;
    mtx[1][1] = 2.0f * invrange;
    mtx[1][2] = 0.0f;
    mtx[1][3] = invrange * -(t + b);

    invrange = 1.0f / (f - n);
    mtx[2][0] = 0.0f;
    mtx[2][1] = 0.0f;
    mtx[2][2] = -1.0f * invrange;
    mtx[2][3] = -f * invrange;

    mtx[3][0] = 0.0f;
    mtx[3][1] = 0.0f;
    mtx[3][2] = 0.0f;
    mtx[3][3] = 1.0f;
}

asm void PSMTX44Concat(const register Mtx44 mA, const register Mtx44 mB,
                       register Mtx44 mAB) {
    // clang-format off
    nofralloc

    psq_l      fp0, 0(mA), 0, 0
    psq_l      fp2, 0(mB), 0, 0
    ps_muls0   fp6, fp2, fp0
    psq_l      fp3, 16(mB), 0, 0
    psq_l      fp4, 32(mB), 0, 0
    ps_madds1  fp6, fp3, fp0, fp6
    psq_l      fp1, 8(mA), 0, 0
    psq_l      fp5, 48(mB), 0, 0
    ps_madds0  fp6, fp4, fp1, fp6
    psq_l      fp0, 16(mA), 0, 0
    ps_madds1  fp6, fp5, fp1, fp6
    psq_l      fp1, 24(mA), 0, 0
    ps_muls0   fp8, fp2, fp0
    ps_madds1  fp8, fp3, fp0, fp8
    psq_l      fp0, 32(mA), 0, 0
    ps_madds0  fp8, fp4, fp1, fp8
    ps_madds1  fp8, fp5, fp1, fp8
    psq_l      fp1, 40(mA), 0, 0
    ps_muls0   fp10, fp2, fp0
    ps_madds1  fp10, fp3, fp0, fp10
    psq_l      fp0, 48(mA), 0, 0
    ps_madds0  fp10, fp4, fp1, fp10
    ps_madds1  fp10, fp5, fp1, fp10
    psq_l      fp1, 56(mA), 0, 0
    ps_muls0   fp12, fp2, fp0
    psq_l      fp2, 8(mB), 0, 0
    ps_madds1  fp12, fp3, fp0, fp12
    psq_l      fp0, 0(mA), 0, 0
    ps_madds0  fp12, fp4, fp1, fp12
    psq_l      fp3, 24(mB), 0, 0
    ps_madds1  fp12, fp5, fp1, fp12
    psq_l      fp1, 8(mA), 0, 0
    ps_muls0   fp7, fp2, fp0
    psq_l      fp4, 40(mB), 0, 0
    ps_madds1  fp7, fp3, fp0, fp7
    psq_l      fp5, 56(mB), 0, 0
    ps_madds0  fp7, fp4, fp1, fp7
    psq_l      fp0, 16(mA), 0, 0
    ps_madds1  fp7, fp5, fp1, fp7
    psq_l      fp1, 24(mA), 0, 0
    ps_muls0   fp9, fp2, fp0
    psq_st     fp6, 0(mAB), 0, 0
    ps_madds1  fp9, fp3, fp0, fp9
    psq_l      fp0, 32(mA), 0, 0
    ps_madds0  fp9, fp4, fp1, fp9
    psq_st     fp8, 16(mAB), 0, 0
    ps_madds1  fp9, fp5, fp1, fp9
    psq_l      fp1, 40(mA), 0, 0
    ps_muls0   fp11, fp2, fp0
    psq_st     fp10, 32(mAB), 0, 0
    ps_madds1  fp11, fp3, fp0, fp11
    psq_l      fp0, 48(mA), 0, 0
    ps_madds0  fp11, fp4, fp1, fp11
    psq_st     fp12, 48(mAB), 0, 0
    ps_madds1  fp11, fp5, fp1, fp11
    psq_l      fp1, 56(mA), 0, 0
    ps_muls0   fp13, fp2, fp0
    psq_st     fp7, 8(mAB), 0, 0
    ps_madds1  fp13, fp3, fp0, fp13
    psq_st     fp9, 24(mAB), 0, 0
    ps_madds0  fp13, fp4, fp1, fp13
    psq_st     fp11, 40(mAB), 0, 0
    ps_madds1  fp13, fp5, fp1, fp13
    psq_st     fp13, 56(mAB), 0, 0
    blr
    // clang-format on
}
