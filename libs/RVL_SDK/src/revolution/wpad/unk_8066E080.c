#include <types.h>

#include <string.h>

// Arithmetic on large numbers for the certification of the MotionPlus.
// The name of the original file is unknown. A number is an array of words, the
// least significant first, behind a word that holds their count.

int LINTCmp(u32* a, u32* b) {
    u32 aCount = a[0];
    u32 bCount = b[0];
    u32* aWords = a + 1;
    u32* bWords = b + 1;
    int i;

    if (aCount > bCount) {
        return 1;
    }

    if (aCount < bCount) {
        return -1;
    }

    for (i = aCount - 1; i >= 0; i--) {
        if (aWords[i] > bWords[i]) {
            return 1;
        }

        if (aWords[i] < bWords[i]) {
            return -1;
        }
    }

    return 0;
}

// dst = src << shift
void LINTLshift(u32* dst, u32* src, u32 shift) {
    u32 count = src[0];
    u32* srcWords = src + 1;
    u32* dstWords = dst + 1;
    u32 words = shift / 32;
    u32 bits = shift % 32;
    u64 carry;
    u32 i;

    for (i = 0; i < words; i++) {
        dstWords[i] = 0;
    }

    carry = 0;

    for (i = 0; i < count; i++) {
        carry += (u64)srcWords[i] << bits;
        dstWords[i + words] = carry & 0xFFFFFFFF;
        carry = (carry >> 32) & 0xFFFFFFFF;
    }

    dstWords[i + words] = carry;
    dst[0] = count + words;

    if (carry != 0) {
        dst[0] = count + words + 1;
    }
}

// Number of significant bits
int LINTMsb(u32* a) {
    int i;
    u32 count = a[0];
    int bits = 32;
    u32 top = a[count];

    for (i = 0; i < 32; i++, bits--) {
        if ((0x80000000 >> i) & top) {
            break;
        }
    }

    return bits + (count - 1) * 32;
}

// dst = a - b
void LINTSub(u32* dst, u32* a, u32* b) {
    u32 i;
    u32 aCount = a[0];
    u32 bCount = b[0];
    u32* aWords = a + 1;
    u32* bWords = b + 1;
    u32* dstWords = dst + 1;
    u64 borrow = 0;

    for (i = 0; i < aCount; i++) {
        dstWords[i] = aWords[i] - (u32)borrow;
        borrow = dstWords[i] > 0xFFFFFFFF - borrow;

        if (i < bCount) {
            dstWords[i] -= bWords[i];
        }

        if (dstWords[i] > 0xFFFFFFFF - bWords[i]) {
            borrow++;
        }
    }

    for (i = aCount; i != 0 && dstWords[i] == 0; i--) {
    }

    dst[0] = i + 1;
}

// dst = a * b
// Follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
void LINTMul(u32* dst, u32* a, u32* b) {
    u32 i;
    u32 j;
    u32 aCount = a[0];
    u32 bCount = b[0];
    u32* aWords = a + 1;
    u32* bWords = b + 1;
    u32* dstWords = dst + 1;
    u64 carry = 0;

    dst[0] = 1;
    memset(dstWords, 0, 128);

    if ((a[0] == 1 && a[1] == 0) || (b[0] == 1 && b[1] == 0)) {
        return;
    }

    for (i = 0; i < bCount; i++) {
        carry = 0;

        for (j = 0; j < aCount; j++) {
            carry = (u64)aWords[j] * bWords[i] + dstWords[i + j] + carry;
            dstWords[i + j] = carry & 0xFFFFFFFF;
            // The high word is widened again from 32 bits: the game sets the upper half to zero behind the mask.
            carry = (u32)((carry >> 32) & 0xFFFFFFFF);
        }

        dstWords[i + j] = carry;
    }

    if (carry == 0) {
        dst[0] = aCount + bCount - 1;
    } else {
        dst[0] = aCount + bCount;
    }
}
