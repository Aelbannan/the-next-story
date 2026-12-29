#ifndef NW4HBM_UT_ALGORITHM_H
#define NW4HBM_UT_ALGORITHM_H
#include <nw4hbm/types_nw4hbm.h>

namespace nw4hbm {
namespace ut {
namespace {

/******************************************************************************
 *
 * Value operations
 *
 ******************************************************************************/
template <typename T> inline T Max(T t1, T t2) {
    return (t1 < t2) ? t2 : t1;
}

template <typename T> inline T Min(T t1, T t2) {
    return (t1 > t2) ? t2 : t1;
}

template <typename T> inline T Clamp(T value, T min, T max) {
    return value > max ? max : (value < min ? min : value);
}

template <typename T> inline T Abs(T x) {
    // Static cast needed to break abs optimization
    return x < 0 ? static_cast<T>(-x) : static_cast<T>(x);
}

template <> f32 inline Abs(register f32 x) {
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

/******************************************************************************
 *
 * Bit operations
 *
 ******************************************************************************/
template <typename T> inline T BitExtract(T bits, int pos, int len) {
    T mask = (1 << len) - 1;
    return (bits >> pos) & mask;
}

template <typename T> inline bool TestBit(T t, int pos) {
    return BitExtract<T>(t, sizeof(T), pos);
}

/******************************************************************************
 *
 * Pointer arithmetic
 *
 ******************************************************************************/
inline uintptr_t GetIntPtr(const void* pPtr) {
    return reinterpret_cast<uintptr_t>(pPtr);
}

template <typename T>
inline const void* AddOffsetToPtr(const void* pBase, T offset) {
    return reinterpret_cast<const void*>(GetIntPtr(pBase) + offset);
}
template <typename T> inline void* AddOffsetToPtr(void* pBase, T offset) {
    return reinterpret_cast<void*>(GetIntPtr(pBase) + offset);
}

inline s32 GetOffsetFromPtr(const void* pStart, const void* pEnd) {
    return static_cast<s32>(GetIntPtr(pEnd) - GetIntPtr(pStart));
}

inline int ComparePtr(const void* pPtr1, const void* pPtr2) {
    // Subtracting could lose the sign of a 64-bit difference
    uintptr_t addr1 = GetIntPtr(pPtr1);
    uintptr_t addr2 = GetIntPtr(pPtr2);
    return addr1 < addr2 ? -1 : (addr1 > addr2 ? 1 : 0);
}

/******************************************************************************
 *
 * Rounding
 *
 ******************************************************************************/
template <typename T> inline T RoundUp(T t, unsigned int alignment) {
    // The mask must be as wide as T
    return (static_cast<T>(alignment) + t - 1) & ~(static_cast<T>(alignment) - 1);
}

template <typename T> inline void* RoundUp(T* pPtr, unsigned int alignment) {
    return reinterpret_cast<void*>(RoundUp<uintptr_t>(GetIntPtr(pPtr), alignment));
}

template <typename T> inline T RoundDown(T t, unsigned int alignment) {
    // The mask must be as wide as T
    return t & ~(static_cast<T>(alignment) - 1);
}

template <typename T> inline void* RoundDown(T* pPtr, unsigned int alignment) {
    return reinterpret_cast<void*>(RoundDown<uintptr_t>(GetIntPtr(pPtr), alignment));
}

} // namespace
} // namespace ut
} // namespace nw4hbm

#endif
