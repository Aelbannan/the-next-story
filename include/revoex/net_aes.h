// AES. NETAESCreateEx is named in a string of the game; the other names are descriptive.
#ifndef REVOEX_NET_AES_H
#define REVOEX_NET_AES_H

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

struct AESContext;

typedef void (*AESBlockFunc)(struct AESContext* context, u32* out, const u32* in);

// Way to link the blocks. A function may be missing.
typedef struct AESMode {
    AESBlockFunc encrypt;  // +0x00
    AESBlockFunc decrypt;  // +0x04
} AESMode;

typedef struct AESContext {
    u32 iv[4];            // +0x000
    u32 key[15 * 4];      // +0x010, round keys
    u32 rounds : 8;       // +0x100
    u32 isEncryptKey : 1;  // the round keys are not yet prepared for decryption
    u32 : 23;
    const AESMode* mode;  // +0x104
} AESContext;

BOOL NETAESCreateEx(AESContext* context, const void* key, u32 keySize, const void* iv, const AESMode* mode);
BOOL NETAESCreate(AESContext* context, const void* key, u32 keySize, const void* iv);
void NETAESDelete(AESContext* context);
BOOL NETAESEncrypt(AESContext* context, u32* out, const u32* in, u32 size);  // the size is a multiple of 16
BOOL NETAESDecrypt(AESContext* context, u32* out, const u32* in, u32 size);

#ifdef __cplusplus
}
#endif

#endif
