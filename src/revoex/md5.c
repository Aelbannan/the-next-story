// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "revoex/net_md5.h"

#include <revolution/OS.h>
#include <string.h>

void ProcessBlock(NETMD5Context* context);

#define F(x, y, z) (((x) & (y)) | ((z) & ~(x)))
#define G(x, y, z) (((x) & (z)) | ((y) & ~(z)))
#define H(x, y, z) ((x) ^ (y) ^ (z))
#define I(x, y, z) ((y) ^ ((x) | ~(z)))
#define ROTATE_LEFT(x, n) (((x) << (n)) | ((x) >> (32 - (n))))


static u8 padding = 0x80;

static u32 t[64] = {
    0xD76AA478, 0xE8C7B756, 0x242070DB, 0xC1BDCEEE, 0xF57C0FAF, 0x4787C62A, 0xA8304613, 0xFD469501,
    0x698098D8, 0x8B44F7AF, 0xFFFF5BB1, 0x895CD7BE, 0x6B901122, 0xFD987193, 0xA679438E, 0x49B40821,
    0xF61E2562, 0xC040B340, 0x265E5A51, 0xE9B6C7AA, 0xD62F105D, 0x02441453, 0xD8A1E681, 0xE7D3FBC8,
    0x21E1CDE6, 0xC33707D6, 0xF4D50D87, 0x455A14ED, 0xA9E3E905, 0xFCEFA3F8, 0x676F02D9, 0x8D2A4C8A,
    0xFFFA3942, 0x8771F681, 0x6D9D6122, 0xFDE5380C, 0xA4BEEA44, 0x4BDECFA9, 0xF6BB4B60, 0xBEBFBC70,
    0x289B7EC6, 0xEAA127FA, 0xD4EF3085, 0x04881D05, 0xD9D4D039, 0xE6DB99E5, 0x1FA27CF8, 0xC4AC5665,
    0xF4292244, 0x432AFF97, 0xAB9423A7, 0xFC93A039, 0x655B59C3, 0x8F0CCC92, 0xFFEFF47D, 0x85845DD1,
    0x6FA87E4F, 0xFE2CE6E0, 0xA3014314, 0x4E0811A1, 0xF7537E82, 0xBD3AF235, 0x2AD7D2BB, 0xEB86D391,
};

static int k[48] = {
    1, 6, 11, 0, 5, 10, 15, 4, 9, 14, 3, 8, 13, 2, 7, 12,
    5, 8, 11, 14, 1, 4, 7, 10, 13, 0, 3, 6, 9, 12, 15, 2,
    0, 7, 14, 5, 12, 3, 10, 1, 8, 15, 6, 13, 4, 11, 2, 9,
};

// 0x80698EF0
void NETMD5Init(NETMD5Context* context) {
    context->a = 0x67452301;
    context->b = 0xEFCDAB89;
    context->c = 0x98BADCFE;
    context->d = 0x10325476;
    context->length = 0;
}

// 0x80698F30
void NETMD5Update(NETMD5Context* context, const void* data, u32 size) {
    u32 used;
    u32 rest;
    s32 blocks;
    const u8* p = data;

    used = (u32)context->length & 63;
    context->length += size;
    rest = 64 - used;
    if (rest > size) {
        if (size != 0) {
            memcpy(context->buffer8 + used, p, size);
        }
        return;
    }
    memcpy(context->buffer8 + used, p, rest);
    ProcessBlock(context);
    size -= rest;
    p += rest;
    for (blocks = size >> 6; blocks > 0; blocks--) {
        memcpy(context->buffer8, p, 64);
        p += 64;
        ProcessBlock(context);
    }
    size &= 63;
    if (size != 0) {
        memcpy(context->buffer8, p, size);
    }
}

// 0x80699020
void NETMD5GetDigest(NETMD5Context* context, u8* digest) {
    u64 bits = context->length << 3;
    u32 used;
    u32 rest;

    NETMD5Update(context, &padding, 1);
    used = (u32)context->length & 63;
    rest = 64 - used;
    if (rest < 8) {
        memset(context->buffer8 + used, 0, rest);
        ProcessBlock(context);
        used = 0;
        rest = 64;
    }
    if (rest > 8) {
        memset(context->buffer8 + used, 0, rest - 8);
    }
    context->buffer32[14] = NETSwapBytes32((u32)bits);
    context->buffer32[15] = NETSwapBytes32((u32)(bits >> 32));
    ProcessBlock(context);
    NETWriteSwappedBytes32(digest, context->state[0]);
    NETWriteSwappedBytes32(digest + 4, context->state[1]);
    NETWriteSwappedBytes32(digest + 8, context->state[2]);
    NETWriteSwappedBytes32(digest + 12, context->state[3]);
    memset(context, 0, sizeof(*context));
}

static inline u32 CalcRound1(u32 a, u32 b, u32 c, u32 d, u32* p, int s, u32 t) {
    return b + ROTATE_LEFT(a + F(b, c, d) + NETReadSwappedBytes32(p) + t, s);
}

static inline u32 CalcRound2(u32 a, u32 b, u32 c, u32 d, u32* p, int s, u32 t) {
    return b + ROTATE_LEFT(a + G(b, c, d) + NETReadSwappedBytes32(p) + t, s);
}

static inline u32 CalcRound3(u32 a, u32 b, u32 c, u32 d, u32* p, int s, u32 t) {
    return b + ROTATE_LEFT(a + H(b, c, d) + NETReadSwappedBytes32(p) + t, s);
}

static inline u32 CalcRound4(u32 a, u32 b, u32 c, u32 d, u32* p, int s, u32 t) {
    return b + ROTATE_LEFT(a + I(b, c, d) + NETReadSwappedBytes32(p) + t, s);
}

// 0x80699148: one block
void ProcessBlock(NETMD5Context* context) {
    int i;
    int* index;
    u32 a = context->a;
    u32 b = context->b;
    u32 c = context->c;
    u32 d = context->d;
    u32* words = context->buffer32;
    u32* word = words;
    u32* sine = t;

    for (i = 0; i < 4; i++) {
        a = CalcRound1(a, b, c, d, word++, 7, *sine++);
        d = CalcRound1(d, a, b, c, word++, 12, *sine++);
        c = CalcRound1(c, d, a, b, word++, 17, *sine++);
        b = CalcRound1(b, c, d, a, word++, 22, *sine++);
    }
    index = k;
    for (i = 0; i < 4; i++) {
        a = CalcRound2(a, b, c, d, &words[*index++], 5, *sine++);
        d = CalcRound2(d, a, b, c, &words[*index++], 9, *sine++);
        c = CalcRound2(c, d, a, b, &words[*index++], 14, *sine++);
        b = CalcRound2(b, c, d, a, &words[*index++], 20, *sine++);
    }
    for (i = 0; i < 4; i++) {
        a = CalcRound3(a, b, c, d, &words[*index++], 4, *sine++);
        d = CalcRound3(d, a, b, c, &words[*index++], 11, *sine++);
        c = CalcRound3(c, d, a, b, &words[*index++], 16, *sine++);
        b = CalcRound3(b, c, d, a, &words[*index++], 23, *sine++);
    }
    for (i = 0; i < 4; i++) {
        a = CalcRound4(a, b, c, d, &words[*index++], 6, *sine++);
        d = CalcRound4(d, a, b, c, &words[*index++], 10, *sine++);
        c = CalcRound4(c, d, a, b, &words[*index++], 15, *sine++);
        b = CalcRound4(b, c, d, a, &words[*index++], 21, *sine++);
    }
    context->a += a;
    context->b += b;
    context->c += c;
    context->d += d;
}
