#ifndef RVL_SDK_OS_FAST_CAST_H
#define RVL_SDK_OS_FAST_CAST_H
#include <types.h>
#ifdef __cplusplus
extern "C" {
#endif

#define OS_GQR_TYPE_U8 4
#define OS_GQR_TYPE_U16 5
#define OS_GQR_TYPE_S8 6
#define OS_GQR_TYPE_S16 7

static inline void OSInitFastCast(void) {
#ifdef __MWERKS__
    ASM (
        li r3, 4
        oris r3, r3, 4
        mtgqr2 r3

        li r3, 5
        oris r3, r3, 5
        mtgqr3 r3

        li r3, 6
        oris r3, r3, 6
        mtgqr4 r3
        
        li r3, 7
        oris r3, r3, 7
        mtgqr5 r3
    )
#endif
}

#ifndef __MWERKS__
// Stands for the quantization register 6 of the CPU, which every thread has its own copy of. One for each source file:
// the code that sets it and the code that loads with it are always in the same file.
#if defined(__cplusplus)
static thread_local u32 __OSGQR6 = 0;
#elif defined(_MSC_VER)
static __declspec(thread) u32 __OSGQR6 = 0;
#else
static _Thread_local u32 __OSGQR6 __attribute__((unused)) = 0;
#endif

// Exponent that psq_l divides by: signed, 6 bits
static inline int OSGetGQR6LoadScale(void) {
    int scale = (int)((__OSGQR6 >> 24) & 0x3F);
    return scale >= 32 ? scale - 64 : scale;
}
#endif

static inline void OSSetGQR6(register u32 type, register u32 scale) {
#ifdef __MWERKS__
    register u32 val = ((scale << 8 | type) << 16) | ((scale << 8) | type);

    ASM (
        mtspr 0x396, val
    )
#else
    // A negative scale must not reach the bits of the other fields.
    u32 half = ((scale & 0x3Fu) << 8) | (type & 0x7u);
    __OSGQR6 = (half << 16) | half;
#endif
}

static inline void OSSetGQR7(register u32 type, register u32 scale) {
#ifdef __MWERKS__
    register u32 val = ((scale << 8 | type) << 16) | ((scale << 8) | type);

    ASM (
        mtspr 0x397, val
    )
#else
    (void)type;
    (void)scale;
#endif
}

/******************************************************************************
 *
 * Convert from U8
 *
 ******************************************************************************/
static inline f32 __OSu8tof32(register const u8* in) {
#ifdef __MWERKS__
    register f32 ret;

    ASM (
        psq_l ret, 0(in), 1, 2
    )

    return ret;
#else
    return (f32)(*in);
#endif
}

static inline void OSu8tof32(const u8* in, volatile f32* out) {
    *out = __OSu8tof32(in);
}

/******************************************************************************
 *
 * Convert from U16
 *
 ******************************************************************************/
static inline f32 __OSu16tof32(register const u16* arg) {
#ifdef __MWERKS__
    register f32 ret;

    ASM (
        psq_l ret, 0(arg), 1, 3
    )

    return ret;
#else
    return (f32)(*arg);
#endif
}

static inline void OSu16tof32(const u16* in, volatile f32* out) {
    *out = __OSu16tof32(in);
}

/******************************************************************************
 *
 * Convert from S16
 *
 ******************************************************************************/
static inline f32 __OSs16tof32(register s16* arg) {
#ifdef __MWERKS__
    register f32 ret;

    ASM (
        psq_l ret, 0(arg), 1, 5
    )

    return ret;
#else
    return (f32)(*arg);
#endif
}

static inline void OSs16tof32(s16* in, volatile f32* out) {
    *out = __OSs16tof32(in);
}

/******************************************************************************
 *
 * Convert from F32
 *
 ******************************************************************************/
static inline u8 __OSf32tou8(register f32 arg) {
#ifdef __MWERKS__
    f32 a;
    register f32* ptr = &a;
    u8 r;

    ASM (
        psq_st arg, 0(ptr), 1, 2
    )

    r = *(u8*)ptr;
    return r;
#else
    if (arg != arg) return 0;
    if (arg <= 0.0f) return 0;
    if (arg >= 255.0f) return 255;
    return (u8)arg;
#endif
}

static inline void OSf32tou8(f32* in, volatile u8* out) {
    *out = __OSf32tou8(*in);
}

static inline u16 __OSf32tou16(register f32 arg) {
#ifdef __MWERKS__
    f32 a;
    register f32* ptr = &a;
    u16 r;

    ASM (
        psq_st arg, 0(ptr), 1, 3
    )

    r = *(u16*)ptr;
    return r;
#else
    if (arg != arg) return 0;
    if (arg <= 0.0f) return 0;
    if (arg >= 65535.0f) return 65535;
    return (u16)arg;
#endif
}

static inline void OSf32tou16(f32* in, volatile u16* out) {
    *out = __OSf32tou16(*in);
}

static inline s16 __OSf32tos16(register f32 arg) {
#ifdef __MWERKS__
    f32 a;
    register f32* ptr = &a;
    s16 r;

    ASM (
        psq_st arg, 0(ptr), 1, 5
    )

    r = *(s16*)ptr;
    return r;
#else
    if (arg != arg) return 0;
    if (arg <= -32768.0f) return -32768;
    if (arg >= 32767.0f) return 32767;
    return (s16)arg;
#endif
}

static inline void OSf32tos16(f32* in, volatile s16* out) {
    *out = __OSf32tos16(*in);
}

#ifdef __cplusplus
}
#endif
#endif
