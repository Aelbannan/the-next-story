#include <revolution/MTX.h>

asm void PSMTX44MultVec(const register Mtx44 mtx, const register Vec* vec,
                        register Vec* out) {
    // clang-format off
    nofralloc

    psq_l      fp0, 0(vec), 0, 0
    psq_l      fp2, 48(mtx), 0, 0
    psq_l      fp1, 8(vec), 1, 0
    ps_mul     fp4, fp0, fp2
    psq_l      fp3, 56(mtx), 0, 0
    ps_madd    fp5, fp1, fp3, fp4
    ps_merge11 fp12, fp1, fp1
    ps_sum0    fp13, fp5, fp5, fp5
    psq_l      fp4, 0(mtx), 0, 0
    ps_merge00 fp13, fp13, fp13
    psq_l      fp5, 8(mtx), 0, 0
    ps_div     fp13, fp12, fp13
    psq_l      fp6, 16(mtx), 0, 0
    psq_l      fp7, 24(mtx), 0, 0
    psq_l      fp8, 32(mtx), 0, 0
    psq_l      fp9, 40(mtx), 0, 0
    ps_mul     fp4, fp0, fp4
    ps_madd    fp2, fp1, fp5, fp4
    ps_mul     fp6, fp0, fp6
    ps_madd    fp3, fp1, fp7, fp6
    ps_mul     fp8, fp0, fp8
    ps_sum0    fp2, fp2, fp2, fp2
    ps_madd    fp9, fp1, fp9, fp8
    ps_sum1    fp2, fp3, fp2, fp3
    ps_sum0    fp3, fp9, fp9, fp9
    ps_mul     fp2, fp2, fp13
    psq_st     fp2, 0(out), 0, 0
    ps_mul     fp3, fp3, fp13
    psq_st     fp3, 8(out), 1, 0
    blr
    // clang-format on
}

asm void PSMTX44MultVecArray(const register Mtx44 mtx, const register Vec* src,
                             register Vec* dst, register u32 count) {
    // clang-format off
    nofralloc

    stwu       r1, -24(r1)
    subi       count, count, 1
    psq_l      fp6, 48(mtx), 0, 0
    mtctr      count
    psq_l      fp8, 0(src), 0, 0
    subi       dst, dst, 4
    stfd       fp14, 8(r1)
    psq_l      fp7, 56(mtx), 0, 0
    psq_lu     fp9, 8(src), 1, 0
    ps_mul     fp13, fp6, fp8
    psq_l      fp0, 0(mtx), 0, 0
    psq_st     fp14, 16(r1), 0, 0
    ps_madd    fp13, fp7, fp9, fp13
    psq_l      fp2, 16(mtx), 0, 0
    ps_merge11 fp14, fp9, fp9
    ps_mul     fp10, fp0, fp8
    psq_l      fp4, 32(mtx), 0, 0
    ps_mul     fp11, fp2, fp8
    psq_l      fp1, 8(mtx), 0, 0
    ps_mul     fp12, fp4, fp8
    psq_l      fp3, 24(mtx), 0, 0
    ps_sum0    fp13, fp13, fp13, fp13
    psq_l      fp5, 40(mtx), 0, 0
_loop:
    ps_madd    fp10, fp1, fp9, fp10
    ps_madd    fp11, fp3, fp9, fp11
    ps_madd    fp12, fp5, fp9, fp12
    ps_sum0    fp10, fp10, fp10, fp10
    ps_sum0    fp11, fp11, fp11, fp11
    ps_sum0    fp12, fp12, fp12, fp12
    ps_div     fp13, fp14, fp13
    psq_lu     fp8, 4(src), 0, 0
    psq_lu     fp9, 8(src), 1, 0
    ps_mul     fp10, fp10, fp13
    psq_stu    fp10, 4(dst), 1, 0
    ps_mul     fp11, fp11, fp13
    psq_stu    fp11, 4(dst), 1, 0
    ps_mul     fp12, fp12, fp13
    psq_stu    fp12, 4(dst), 1, 0
    ps_mul     fp13, fp6, fp8
    ps_mul     fp10, fp0, fp8
    ps_mul     fp11, fp2, fp8
    ps_madd    fp13, fp7, fp9, fp13
    ps_mul     fp12, fp4, fp8
    ps_sum0    fp13, fp13, fp13, fp13
    bdnz       _loop
    ps_madd    fp10, fp1, fp9, fp10
    ps_madd    fp11, fp3, fp9, fp11
    ps_madd    fp12, fp5, fp9, fp12
    ps_sum0    fp10, fp10, fp10, fp10
    ps_sum0    fp11, fp11, fp11, fp11
    ps_sum0    fp12, fp12, fp12, fp12
    ps_div     fp13, fp14, fp13
    ps_mul     fp10, fp10, fp13
    psq_st     fp10, 4(dst), 1, 0
    ps_mul     fp11, fp11, fp13
    psq_st     fp11, 8(dst), 1, 0
    ps_mul     fp12, fp12, fp13
    psq_st     fp12, 12(dst), 1, 0
    psq_l      fp14, 16(r1), 0, 0
    lfd        fp14, 8(r1)
    addi       r1, r1, 24
    blr
    // clang-format on
}
