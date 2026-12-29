#ifndef NW4R_MATH_ARITHMETIC_H
#define NW4R_MATH_ARITHMETIC_H
#include <nw4r/types_nw4r.h>

#include <nw4r/db/db_assert.h>
#include <nw4r/math/math_constant.h>

#include <revolution/OS.h>

#include <cmath>
#include <limits>

namespace nw4r {
namespace math {

/******************************************************************************
 *
 * Implementation details
 *
 ******************************************************************************/
namespace detail {

f32 FExp(f32 x);
f32 FLog(f32 x);

#if !defined(__MWERKS__) || defined(NONMATCHING)
/**
 * Portable version of a quantized store (psq_st): truncates towards zero and
 * saturates to the range of the integer type. NaN saturates by its sign.
 */
template <typename T> inline T QuantizeF32(f32 x) {
    const f32 min = static_cast<f32>(std::numeric_limits<T>::min());
    const f32 max = static_cast<f32>(std::numeric_limits<T>::max());

    if (x != x) {
        return std::signbit(x) ? std::numeric_limits<T>::min()
                               : std::numeric_limits<T>::max();
    }

    if (x <= min) {
        return std::numeric_limits<T>::min();
    }

    if (x >= max) {
        return std::numeric_limits<T>::max();
    }

    return static_cast<T>(x);
}
#endif

} // namespace detail

/******************************************************************************
 *
 * Arithmetic functions
 *
 ******************************************************************************/
f32 FrSqrt(f32 x);

inline f32 FAbs(register f32 x) {
#if defined(__MWERKS__) && !defined(NONMATCHING)
    register f32 ax;

    ASM (
        fabs ax, x
    )

    return ax;
#else
    return __fabsf(x);
#endif
}

inline f32 FCeil(f32 x) {
    return std::ceilf(x);
}

inline f32 FExp(f32 x) {
    return detail::FExp(x);
}

inline f32 FFloor(f32 x) {
    return std::floorf(x);
}

inline f32 FInv(register f32 x) {
#if defined(__MWERKS__) && !defined(NONMATCHING)
    register f32 work0, work1, work2, work3;

    ASM (
        fmr  work1, x     // x
        fres work0, work1 // 1/x

        // Refine estimate
        ps_add   work2, work0, work0        // 2/x
        ps_mul   work3, work0, work0        // 1/x^2
        ps_nmsub work0, work1, work3, work2 // -(x * 1/x^2 - 2/x)
    )

    return work0;
#else
    // One Newton-Raphson step on the reciprocal estimate, as in the asm
    f32 est = __fres(x);
    return -(x * (est * est) - (est + est));
#endif
}

inline f32 FMod(f32 x, f32 y) {
    return std::fmodf(x, y);
}

inline f32 FModf(f32 x, f32* pY) {
    return std::modff(x, pY);
}

inline f32 FSqrt(f32 x) {
#line 627 "arithmetic.h"
    NW4R_DB_ASSERT_WARN(x >= 0.0f, "FSqrt: Input is out of the domain.");

    return x <= 0.0f ? 0.0f : x * FrSqrt(x);
}

inline f32 FLog(f32 x) {
    if (x > 0.0f) {
        return detail::FLog(x);
    }

    return NW4R_MATH_QNAN;
}

inline f32 FSelect(register f32 value, register f32 ge_zero,
                   register f32 lt_zero) {
#if defined(__MWERKS__) && !defined(NONMATCHING)
    register f32 ret;

    ASM (
        fsel ret, value, ge_zero, lt_zero
    )

    return ret;
#else
    return value >= 0.0f ? ge_zero : lt_zero;
#endif
}

/******************************************************************************
 *
 * Fastcast functions
 *
 ******************************************************************************/
#if defined(__MWERKS__) && !defined(NONMATCHING)
inline f32 U16ToF32(register u16 arg) {
    return __OSu16tof32(&arg);
}
inline u16 F32ToU16(register f32 arg) {
    return __OSf32tou16(arg);
}

inline f32 S16ToF32(register s16 arg) {
    return __OSs16tof32(&arg);
}
inline s16 F32ToS16(register f32 arg) {
    return __OSf32tos16(arg);
}

inline u8 F32ToU8(register f32 arg) {
    return __OSf32tou8(arg);
}
#else
inline f32 U16ToF32(u16 arg) {
    return static_cast<f32>(arg);
}
inline u16 F32ToU16(f32 arg) {
    return detail::QuantizeF32<u16>(arg);
}

inline f32 S16ToF32(s16 arg) {
    return static_cast<f32>(arg);
}
inline s16 F32ToS16(f32 arg) {
    return detail::QuantizeF32<s16>(arg);
}

inline u8 F32ToU8(f32 arg) {
    return detail::QuantizeF32<u8>(arg);
}
#endif

inline u32 F32AsU32(f32 arg) {
    return *reinterpret_cast<u32*>(&arg);
}
inline f32 U32AsF32(u32 arg) {
    return *reinterpret_cast<f32*>(&arg);
}

inline s32 FGetExpPart(f32 x) {
    s32 s = F32AsU32(x);
    return ((s >> 23) & 0xFF) - 127;
}
inline f32 FGetMantPart(f32 x) {
    u32 u = F32AsU32(x);
    return U32AsF32((u & 0x807FFFFF) | 0x3F800000);
}

} // namespace math
} // namespace nw4r

#endif
