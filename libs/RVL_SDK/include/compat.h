/**
 * Compatibility macros and portable intrinsics for non-MWCC (PC/macOS/Linux/Android) builds.
 */

#ifndef COMPAT_H
#define COMPAT_H

#if defined(__MWERKS__)

// Keep inline assembly
#define ASM asm
#define ASM_VOLATILE asm volatile

// decltype
#define DECLTYPE(x) __decltype__(x)

// Place a symbol at a specific address
#define DECL_ADDRESS(addr) : addr

// Allow flexible arrays
#define FLEXIBLE_ARRAY(NAME) NAME[]

#else // Non-MWCC: Clang, GCC, MSVC (PC / macOS / Linux / Android)

#ifdef __cplusplus
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#else
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#endif

// C++17 removed the `register` storage class specifier.
#ifdef __cplusplus
#define register
#endif

#define ASM(...)
#define ASM_VOLATILE(...)

#ifdef __cplusplus
#define DECLTYPE(x) decltype(x)
#else
#define DECLTYPE(x) __typeof__(x)
#endif

#define DECL_ADDRESS(...)
#define FLEXIBLE_ARRAY(NAME) NAME[]

#if !defined(_MSC_VER)
#define __declspec(...)
#endif

// Two floats in one register, see nw4r/math/math_triangular.cpp
typedef struct __vec2x32float__ {
    float ps0;
    float ps1;
} __vec2x32float__;

// Memory / allocation intrinsics
#if defined(_MSC_VER)
#include <malloc.h>
#include <intrin.h>
#define __alloca _alloca
#else
#define __alloca __builtin_alloca
#endif

#define __memclr(var, size) memset((var), 0, (size))

// Portable PowerPC math / bit intrinsics
static inline double __tns_fabs(double x) { return fabs(x); }
static inline float __tns_fabsf(float x) { return fabsf(x); }
static inline int __tns_abs(int x) { return abs(x); }
static inline long __tns_labs(long x) { return labs(x); }

static inline uint32_t __tns_cntlzw(uint32_t x) {
    if (x == 0) return 32;
#if defined(_MSC_VER)
    unsigned long idx;
    _BitScanReverse(&idx, x);
    return 31u - (uint32_t)idx;
#else
    return (uint32_t)__builtin_clz(x);
#endif
}

static inline double __tns_fsel(double a, double b, double c) {
    return a >= 0.0 ? b : c;
}

static inline double __tns_frsqrte(double x) {
    return 1.0 / sqrt(x);
}

static inline float __tns_fres(float x) {
    return 1.0f / x;
}

static inline uint32_t __tns_rotl32(uint32_t v, unsigned int sh) {
    sh &= 31u;
    return sh == 0 ? v : ((v << sh) | (v >> (32u - sh)));
}

static inline uint32_t __tns_ppc_mask(unsigned int mb, unsigned int me) {
    uint32_t m1 = 0xFFFFFFFFu >> mb;
    uint32_t m2 = 0xFFFFFFFFu << (31u - me);
    return (mb <= me) ? (m1 & m2) : (m1 | m2);
}

static inline uint32_t __tns_rlwinm(uint32_t v, unsigned int sh, unsigned int mb, unsigned int me) {
    return __tns_rotl32(v, sh) & __tns_ppc_mask(mb, me);
}

static inline uint32_t __tns_rlwimi(uint32_t dst, uint32_t src, unsigned int sh, unsigned int mb, unsigned int me) {
    uint32_t mask = __tns_ppc_mask(mb, me);
    return (dst & ~mask) | (__tns_rotl32(src, sh) & mask);
}

static inline uint16_t __tns_bswap16(uint16_t x) {
#if defined(_MSC_VER)
    return _byteswap_ushort(x);
#else
    return __builtin_bswap16(x);
#endif
}

static inline uint32_t __tns_bswap32(uint32_t x) {
#if defined(_MSC_VER)
    return _byteswap_ulong(x);
#else
    return __builtin_bswap32(x);
#endif
}

static inline uint16_t __tns_lhbrx(const void* base, intptr_t offset) {
    uint16_t v;
    memcpy(&v, (const uint8_t*)base + offset, sizeof(v));
    return __tns_bswap16(v);
}

static inline uint32_t __tns_lwbrx(const void* base, intptr_t offset) {
    uint32_t v;
    memcpy(&v, (const uint8_t*)base + offset, sizeof(v));
    return __tns_bswap32(v);
}

static inline void __tns_sthbrx(uint16_t val, void* base, intptr_t offset) {
    uint16_t v = __tns_bswap16(val);
    memcpy((uint8_t*)base + offset, &v, sizeof(v));
}

static inline void __tns_stwbrx(uint32_t val, void* base, intptr_t offset) {
    uint32_t v = __tns_bswap32(val);
    memcpy((uint8_t*)base + offset, &v, sizeof(v));
}

static inline int32_t __tns_mulhw(int32_t a, int32_t b) {
    return (int32_t)(((int64_t)a * (int64_t)b) >> 32);
}

static inline uint32_t __tns_mulhwu(uint32_t a, uint32_t b) {
    return (uint32_t)(((uint64_t)a * (uint64_t)b) >> 32);
}

// Clears the whole 32-byte block that the address is in
static inline void __tns_dcbz(void* base, intptr_t offset) {
    memset((void*)(((uintptr_t)base + (uintptr_t)offset) & ~(uintptr_t)31), 0, 32);
}

#define __abs(x) __tns_abs(x)
#define __labs(x) __tns_labs(x)
#define __fabs(x) __tns_fabs(x)
#define __fabsf(x) __tns_fabsf(x)
#define __fnabs(x) (-__tns_fabs(x))
#define __fnabsf(x) (-__tns_fabsf(x))
#define __cntlzw(x) __tns_cntlzw(x)
#define __fsel(a, b, c) __tns_fsel((a), (b), (c))
#define __frsqrte(x) __tns_frsqrte(x)
#define __fres(x) __tns_fres(x)
#define __fmadd(a, b, c) ((a) * (b) + (c))
#define __fmadds(a, b, c) ((float)((a) * (b) + (c)))
#define __fmsub(a, b, c) ((a) * (b) - (c))
#define __fmsubs(a, b, c) ((float)((a) * (b) - (c)))
#define __fnmadd(a, b, c) (-((a) * (b) + (c)))
#define __fnmadds(a, b, c) ((float)(-((a) * (b) + (c))))
#define __fnmsub(a, b, c) (-((a) * (b) - (c)))
#define __fnmsubs(a, b, c) ((float)(-((a) * (b) - (c))))
#define __rlwinm(v, sh, mb, me) __tns_rlwinm((v), (sh), (mb), (me))
#define __rlwimi(dst, src, sh, mb, me) __tns_rlwimi((dst), (src), (sh), (mb), (me))
#define __rlwnm(v, sh, mb, me) __tns_rlwinm((v), (sh), (mb), (me))
#define __lhbrx(base, off) __tns_lhbrx((base), (off))
#define __lwbrx(base, off) __tns_lwbrx((base), (off))
#define __sthbrx(val, base, off) __tns_sthbrx((val), (base), (off))
#define __stwbrx(val, base, off) __tns_stwbrx((val), (base), (off))
#define __dcbf(base, off) ((void)(base), (void)(off))
#define __dcbst(base, off) ((void)(base), (void)(off))
#define __dcbt(base, off) ((void)(base), (void)(off))
#define __dcbtst(base, off) ((void)(base), (void)(off))
#define __dcbz(base, off) __tns_dcbz((base), (off))
#define __divw(a, b) ((int32_t)(a) / (int32_t)(b))
#define __divwu(a, b) ((uint32_t)(a) / (uint32_t)(b))
#define __mulhw(a, b) __tns_mulhw((a), (b))
#define __mulhwu(a, b) __tns_mulhwu((a), (b))
#define __mffs() (0.0)
#define __setflm(x) ((void)(x))
#define __sync() ((void)0)
#define __isync() ((void)0)
#define __eieio() ((void)0)
#define __strcpy(dst, src) strcpy((dst), (src))

#endif // __MWERKS__

#endif // COMPAT_H
