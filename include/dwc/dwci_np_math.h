// Mathematical functions of the library: random numbers, checksums and digests.
#ifndef DWCI_NP_MATH_H
#define DWCI_NP_MATH_H

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

// Linear congruential generator with 64 bits of state
typedef struct MATHRandContext32 {
    /* 0x00 */ u64 x;
    /* 0x08 */ u64 mul;
    /* 0x10 */ u64 add;
} MATHRandContext32;

static inline void MATH_InitRand32(MATHRandContext32* context, u64 seed) {
    context->x = seed;
    context->mul = 0x5D588B656C078965;
    context->add = 0x269EC3;
}

// Random number below max, or any number if max is 0
static inline u32 MATH_Rand32(MATHRandContext32* context, u32 max) {
    context->x = context->mul * context->x + context->add;

    if (max == 0) {
        return (u32)(context->x >> 32);
    } else {
        return (u32)(((context->x >> 32) * max) >> 32);
    }
}

// Checksums: the first function makes the table for a polynomial.
void MATHi_CRC8InitTable(u8* table, u8 polynomial);
u8 MATH_CalcCRC8(const u8* table, const void* data, u32 size);
void MATHi_CRC32InitTableRev(u32* table, u32 polynomial);
u32 MATH_CalcCRC32(const u32* table, const void* data, u32 size);

// SHA-1 of a buffer; writes the digest of 20 bytes.
void MATH_CalcSHA1(u32* digest, const u8* data, int length);

// MD5 of a buffer; writes the digest of 16 bytes.
void MATH_CalcMD5(u8* digest, const void* data, u32 length);

#ifdef __cplusplus
}
#endif

#endif
