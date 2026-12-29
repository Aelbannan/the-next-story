// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
// Memory functions inside the DWC library and for the GameSpy SDK.
#ifndef DWCI_MEMFUNC_H
#define DWCI_MEMFUNC_H

#include "dwc/dwc_memfunc.h"

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DWCi_MEMFUNC_SIGNATURE 'DWCM'

// In front of each block. Its size keeps the alignment of the block.
typedef struct DWCi_AllocateHeader {
    /* 0x00 */ u32 magic;
    /* 0x04 */ u32 size;
    /* 0x08 */ u32 _08[6];
} DWCi_AllocateHeader;

DWCi_AllocateHeader* DWCi_GetAllocateHeader(void* block);
void* DWCi_SetAllocateHeader(DWCi_AllocateHeader* header, u32 size);
u32 DWCi_GetAllocateSize(void* block);

void DWCi_SetMemFunc(DWCAllocEx alloc, DWCFreeEx free);

// The same for the GameSpy SDK
void* DWCi_GsMalloc(size_t size);
void* DWCi_GsRealloc(void* block, size_t size);
void DWCi_GsFree(void* block);
void* DWCi_GsMemalign(size_t align, size_t size);

#ifdef __cplusplus
}
#endif

#endif
