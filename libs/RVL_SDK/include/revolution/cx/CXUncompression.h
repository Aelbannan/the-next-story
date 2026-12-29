#ifndef RVL_SDK_CX_CX_UNCOMPRESSION_H
#define RVL_SDK_CX_CX_UNCOMPRESSION_H

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

#include <types.h>

#define CX_COMPRESSION_TYPE_MASK 0xF0
#define CX_COMPRESSION_LZ 0x10
#define CX_COMPRESSION_HUFFMAN 0x20
#define CX_COMPRESSION_RL 0x30
#define CX_COMPRESSION_DIFF 0x80

// The header is a little-endian word: the type in the low byte, then the size
static inline u32 CXiConvertEndian32(u32 x) {
    return ((x & 0xFF000000) >> 24) | ((x & 0x00FF0000) >> 8) |
           ((x & 0x0000FF00) << 8) | ((x & 0x000000FF) << 24);
}

static inline u16 CXiConvertEndian16(u16 x) {
    return (u16)(((x & 0xFF00) >> 8) | ((x & 0x00FF) << 8));
}

// Uncompresses data of any type
void CXUncompressAny(const void* src, void* dest);
void CXUncompressRL(const void* src, void* dest);
void CXUncompressLZ(const void* src, void* dest);
void CXUncompressHuffman(const void* src, void* dest);
// Undoes the filter that stores differences of bytes or halfwords
void CXUnfilterDiff(const void* src, void* dest);

#ifdef __cplusplus
}
#endif
#endif
