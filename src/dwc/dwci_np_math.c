#include "dwc/dwci_np_math.h"

#include "revoex/net_md5.h"

#include "tns/endian_c.h"

#include <string.h>

#define BLOCK_SIZE 64

#define ROTL(x, n) (((x) << (n)) | ((x) >> (32 - (n))))

#define F1(b, c, d) (((b) & (c)) | (~(b) & (d)))
#define F2(b, c, d) ((b) ^ (c) ^ (d))
#define F3(b, c, d) (((b) & (c)) | ((b) & (d)) | ((c) & (d)))

#define STEP(func, k)        \
    f = func(b, c, d);       \
    temp = ROTL(a, 5);       \
    temp += f + e + k + *p++; \
    e = d;                   \
    d = c;                   \
    c = ROTL(b, 30);         \
    b = a;                   \
    a = temp

#define STEP5(func, k) \
    STEP(func, k);     \
    STEP(func, k);     \
    STEP(func, k);     \
    STEP(func, k);     \
    STEP(func, k)

#define STEP20(func, k) \
    STEP5(func, k);     \
    STEP5(func, k);     \
    STEP5(func, k);     \
    STEP5(func, k)

// SHA-1
void MATH_CalcSHA1(u32* digest, const u8* data, int length) {
    u8 tail[BLOCK_SIZE * 2];
    u32 w[80];
    u32 h0 = 0x67452301;
    u32 h1 = 0xEFCDAB89;
    u32 h2 = 0x98BADCFE;
    u32 h3 = 0x10325476;
    u32 h4 = 0xC3D2E1F0;
    u32 a, b, c, d, e, f, temp;
    const u32* block;
    u32* p;
    int rest;
    int i;

    // the end of the message with its padding and its length in bits
    rest = length & (BLOCK_SIZE - 1);
    if (rest > 0) {
        memcpy(tail, data + (length - rest), rest);
    }
    tail[rest++] = 0x80;
    if (rest <= 56) {
        memset(tail + rest, 0, 56 - rest);
        rest = 56;
    } else {
        memset(tail + rest, 0, 120 - rest);
        rest = 120;
    }
    tail[rest++] = 0;
    tail[rest++] = 0;
    tail[rest++] = 0;
    tail[rest++] = 0;
    tail[rest++] = (length >> 21) & 0xFF;
    tail[rest++] = (length >> 13) & 0xFF;
    tail[rest++] = (length >> 5) & 0xFF;
    tail[rest++] = (u8)(length << 3);

    // from here on the bytes of the whole message that are still to do,
    // one less than a multiple of the block size if the end is one block only
    if (rest == BLOCK_SIZE) {
        rest = (length + 8) | (BLOCK_SIZE - 1);
    } else {
        rest = ((length + 8) | (BLOCK_SIZE - 1)) + 1;
    }

    while (rest > 0) {
        switch (rest) {
            case BLOCK_SIZE - 1:
                block = (const u32*)tail;
                break;
            case BLOCK_SIZE:
                block = (const u32*)tail + BLOCK_SIZE / sizeof(u32);
                break;
            case BLOCK_SIZE * 2:
                block = (const u32*)tail;
                break;
            default:
                block = (const u32*)data;
                data += BLOCK_SIZE;
                break;
        }

        p = w;
        for (i = 0; i < 16; i++) {
            *p++ = tns_load_be32(block++);
        }
        for (i = 16; i < 80; i++) {
            u32 word = p[-3] ^ p[-8] ^ p[-14] ^ p[-16];
            *p++ = ROTL(word, 1);
        }

        a = h0;
        b = h1;
        c = h2;
        d = h3;
        e = h4;
        p = w;
        STEP20(F1, 0x5A827999);
        STEP20(F2, 0x6ED9EBA1);
        STEP20(F3, 0x8F1BBCDC);
        STEP20(F2, 0xCA62C1D6);

        h0 += a;
        h1 += b;
        h2 += c;
        h3 += d;
        h4 += e;
        rest -= BLOCK_SIZE;
    }

    tns_store_be32(&digest[0], h0);
    tns_store_be32(&digest[1], h1);
    tns_store_be32(&digest[2], h2);
    tns_store_be32(&digest[3], h3);
    tns_store_be32(&digest[4], h4);
}

void MATH_CalcMD5(u8* digest, const void* data, u32 length) {
    NETMD5Context context;

    NETMD5Init(&context);
    NETMD5Update(&context, data, length);
    NETMD5GetDigest(&context, digest);
}
