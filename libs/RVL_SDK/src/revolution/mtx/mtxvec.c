#include <revolution/MTX.h>

asm void PSMTXMultVec(const register Mtx mtx, const register Vec* vec,
                      register Vec* out) {
    // clang-format off
    nofralloc

    // Row 0
    psq_l   fp0, Vec.x(vec), 0, 0 // VX, VY
    psq_l   fp2, 0(mtx), 0, 0
    psq_l   fp1, Vec.z(vec), 1, 0 // VZ, 1
    ps_mul  fp4, fp2, fp0
    psq_l   fp3, 8(mtx), 0, 0
    ps_madd fp5, fp3, fp1, fp4
    psq_l   fp8, 16(mtx), 0, 0
    ps_sum0 fp6, fp5, fp6, fp5
    psq_l   fp9, 24(mtx), 0, 0
    ps_mul  fp10, fp8, fp0
    psq_st  fp6, Vec.x(out), 1, 0

    // Row 1
    ps_madd fp11, fp9, fp1, fp10
    psq_l   fp2, 32(mtx), 0, 0
    ps_sum0 fp12, fp11, fp12, fp11
    psq_l   fp3, 40(mtx), 0, 0
    ps_mul  fp4, fp2, fp0
    psq_st  fp12, Vec.y(out), 1, 0

    // Row 2
    ps_madd fp5, fp3, fp1, fp4
    ps_sum0 fp6, fp5, fp6, fp5
    psq_st  fp6, Vec.z(out), 1, 0

    blr
    // clang-format on
}

asm void PSMTXMultVecArray(const register Mtx mtx, const register Vec* src,
                           register Vec* dst, register u32 count) {
    // clang-format off
    nofralloc

    psq_l      fp13, 0(mtx), 0, 0
    psq_l      fp12, 16(mtx), 0, 0
    subi       count, count, 1
    psq_l      fp11, 8(mtx), 0, 0
    ps_merge00 fp0, fp13, fp12 // M00, M10
    subi       dst, dst, 4
    psq_l      fp10, 24(mtx), 0, 0
    ps_merge11 fp1, fp13, fp12 // M01, M11
    mtctr      count
    psq_l      fp4, 32(mtx), 0, 0
    ps_merge00 fp2, fp11, fp10 // M02, M12
    psq_l      fp5, 40(mtx), 0, 0
    ps_merge11 fp3, fp11, fp10 // M03, M13

    // The first vector
    psq_l      fp6, 0(src), 0, 0
    psq_lu     fp7, 8(src), 1, 0
    ps_madds0  fp8, fp0, fp6, fp3
    ps_mul     fp9, fp4, fp6
    ps_madds1  fp8, fp1, fp6, fp8
    ps_madd    fp10, fp5, fp7, fp9

_loop:
    psq_lu     fp6, 4(src), 0, 0
    ps_madds0  fp12, fp2, fp7, fp8
    psq_lu     fp7, 8(src), 1, 0
    ps_sum0    fp13, fp10, fp9, fp10
    ps_madds0  fp8, fp0, fp6, fp3
    ps_mul     fp9, fp4, fp6
    psq_stu    fp12, 4(dst), 0, 0
    ps_madds1  fp8, fp1, fp6, fp8
    psq_stu    fp13, 8(dst), 1, 0
    ps_madd    fp10, fp5, fp7, fp9
    bdnz       _loop

    // The last vector
    ps_madds0  fp12, fp2, fp7, fp8
    ps_sum0    fp13, fp10, fp9, fp10
    psq_stu    fp12, 4(dst), 0, 0
    psq_stu    fp13, 8(dst), 1, 0

    blr
    // clang-format on
}
