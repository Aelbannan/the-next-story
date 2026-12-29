#ifndef RVL_SDK_CX_CX_STREAMING_UNCOMPRESSION_H
#define RVL_SDK_CX_CX_STREAMING_UNCOMPRESSION_H

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

#include <types.h>

// Errors of the CXRead functions
#define CX_ERR_UNSUPPORTED -1
#define CX_ERR_SRC_REMAINDER -3
#define CX_ERR_DEST_OVERRUN -4

typedef struct CXUncompContextLZ {
    u8* destp;          // at 0x0
    s32 destCount;      // at 0x4
    s32 forceDestCount; // at 0x8
    s32 length;         // at 0xC
    u8 lengthFlg;       // at 0x10
    u8 flags;           // at 0x11
    u8 flagIndex;       // at 0x12
    u8 headerSize;      // at 0x13
    u8 exFormat;        // at 0x14
} CXUncompContextLZ;

typedef struct CXUncompContextLH {
    u8* destp;
    s32 destCount;
    s32 forceDestCount;
    u16 huffTable9[1 << (9 + 1)];
    u16 huffTable12[1 << (5 + 1)];
    u16* nodep;
    s32 tableSize9;
    s32 tableSize12;
    u32 tableIdx;
    u32 stream;
    u32 stream_len;
    u16 length;
    s8 offset_bits;
    u8 headerSize;
} CXUncompContextLH;


void CXInitUncompContextLZ(CXUncompContextLZ* context, void* dest);
// Returns the bytes that are still missing, or an error
s32 CXReadUncompLZ(CXUncompContextLZ* context, const void* data, u32 len);
void CXInitUncompContextLH(CXUncompContextLH* context, void* dest);
s32 CXReadUncompLH(CXUncompContextLH* context, const void* data, u32 len);


#ifdef __cplusplus
}
#endif
#endif
