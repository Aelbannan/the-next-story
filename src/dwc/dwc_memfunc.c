// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "dwc/dwci_memfunc.h"

#include "dwc/dwc_common.h"
#include "dwc/dwc_nonport.h"
#include "dwc/dwc_report.h"

static DWCAllocEx s_alloc;
static DWCFreeEx s_free;

// The next three functions, DWC_Realloc and DWC_ReallocEx are only in the game where they are inlined.

DWCi_AllocateHeader* DWCi_GetAllocateHeader(void* block) {
    return (DWCi_AllocateHeader*)block - 1;
}

void* DWCi_SetAllocateHeader(DWCi_AllocateHeader* header, u32 size) {
    header->magic = DWCi_MEMFUNC_SIGNATURE;
    header->size = size;
    return header + 1;
}

u32 DWCi_GetAllocateSize(void* block) {
    DWCi_AllocateHeader* header = DWCi_GetAllocateHeader(block);

    return header->size;
}

void DWCi_SetMemFunc(DWCAllocEx alloc, DWCFreeEx free) {
    s_alloc = alloc;
    s_free = free;
}

void* DWC_Alloc(int name, u32 size) {
    return DWC_AllocEx(name, size, 32);
}

void* DWC_AllocEx(int name, u32 size, int align) {
    void* block = s_alloc(name, size + sizeof(DWCi_AllocateHeader), align);

    if (block == NULL) {
        DWC_Printf(DWC_REPORTFLAG_WARNING,
                   "Failed to alloc memory. Original requested size: %d, Required size: %d, align: %d.\n",
                    size, size + sizeof(DWCi_AllocateHeader), align);
        return NULL;
    }

    return DWCi_SetAllocateHeader(block, size);
}

void DWC_Free(int name, void* block, u32 size) {
    if (block != NULL) {
        s_free(name, DWCi_GetAllocateHeader(block), size);
    }
}

void* DWC_Realloc(int name, void* block, u32 oldSize, u32 newSize) {
    return DWC_ReallocEx(name, block, oldSize, newSize, 32);
}

void* DWC_ReallocEx(int name, void* block, u32 oldSize, u32 newSize, int align) {
    void* newBlock = DWC_AllocEx(name, newSize, align);
    u32 size;

    if (newBlock == NULL) {
        return NULL;
    }

    if (block != NULL) {
        size = DWCi_GetAllocateSize(block);
        DWCi_Np_CPUCopyFast(newBlock, block, size > newSize ? newSize : size);
        DWC_Free(name, block, size);
    }

    return newBlock;
}

void* DWCi_GsMalloc(size_t size) {
    return DWC_Alloc(DWC_ALLOCTYPE_GS, (u32)size);
}

void* DWCi_GsRealloc(void* block, size_t size) {
    return DWC_Realloc(DWC_ALLOCTYPE_GS, block, (u32)size, (u32)size);
}

void DWCi_GsFree(void* block) {
    DWC_Free(DWC_ALLOCTYPE_GS, block, 0);
}

void* DWCi_GsMemalign(size_t align, size_t size) {
    return DWC_AllocEx(DWC_ALLOCTYPE_GS, (u32)size, align);
}
