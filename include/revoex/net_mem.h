// Copies and fills memory with whole cache blocks.
#ifndef REVOEX_NET_MEM_H
#define REVOEX_NET_MEM_H

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

void* NETMemCpy(void* dst, const void* src, u32 size);
void* NETMemSet(void* dst, u32 value, u32 size);

#ifdef __cplusplus
}
#endif

#endif
