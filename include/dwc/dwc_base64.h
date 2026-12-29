// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#ifndef DWC_BASE64_H
#define DWC_BASE64_H

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

// Base 64: length of the encoded text or -1.
int DWC_Base64Encode(const void* src, u32 srcSize, char* dst, u32 dstSize);
int DWC_Base64Decode(const char* src, int srcSize, void* dst, u32 dstSize);

#ifdef __cplusplus
}
#endif

#endif
