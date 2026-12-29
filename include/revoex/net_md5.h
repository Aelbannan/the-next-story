// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
// MD5. The name of the file is descriptive.
#ifndef REVOEX_NET_MD5_H
#define REVOEX_NET_MD5_H

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct NETMD5Context {
    union {
        struct {
            u32 a;
            u32 b;
            u32 c;
            u32 d;
        };
        u32 state[4];
    };           // +0x00
    u64 length;  // +0x10, bytes
    union {
        u32 buffer32[16];
        u8 buffer8[64];
    };  // +0x18
} NETMD5Context;

static inline void NETWriteSwappedBytes32(u8* dst, u32 value) {
    __stwbrx(value, dst, 0);
}

static inline u32 NETSwapBytes32(u32 value) {
    return (value >> 24) | ((value >> 8) & 0xFF00) | ((value << 8) & 0xFF0000) | (value << 24);
}

static inline u32 NETReadSwappedBytes32(u32* src) {
    return __lwbrx(src, 0);
}

void NETMD5Init(NETMD5Context* context);
void NETMD5Update(NETMD5Context* context, const void* data, u32 size);
void NETMD5GetDigest(NETMD5Context* context, u8* digest);

#ifdef __cplusplus
}
#endif

#endif
