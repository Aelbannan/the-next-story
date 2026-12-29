// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
// Memory of the DWC library, from functions of the game.
#ifndef DWC_MEMFUNC_H
#define DWC_MEMFUNC_H

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

// User of a block, the first argument of the functions
typedef enum DWCAllocType {
    DWC_ALLOCTYPE_AUTH = 0,
    DWC_ALLOCTYPE_AC = 1,
    DWC_ALLOCTYPE_BM = 2,
    DWC_ALLOCTYPE_UTIL = 3,
    DWC_ALLOCTYPE_BASE = 4,
    DWC_ALLOCTYPE_LANMATCH = 5,
    DWC_ALLOCTYPE_GHTTP = 6,
    DWC_ALLOCTYPE_RANKING = 7,
    DWC_ALLOCTYPE_ENC = 8,
    DWC_ALLOCTYPE_GS = 9,
    DWC_ALLOCTYPE_ND = 10,
    DWC_ALLOCTYPE_OPTION_CF = 12,
    DWC_ALLOCTYPE_NHTTP = 13
} DWCAllocType;

typedef void* (*DWCAllocEx)(int name, u32 size, int align);
typedef void (*DWCFreeEx)(int name, void* block, u32 size);
typedef void* (*DWCAllocFunc)(int name, u32 size);
typedef void (*DWCFreeFunc)(int name, void* block, u32 size);

void* DWC_Alloc(int name, u32 size);
void* DWC_AllocEx(int name, u32 size, int align);
void DWC_Free(int name, void* block, u32 size);
void* DWC_Realloc(int name, void* block, u32 oldSize, u32 newSize);
void* DWC_ReallocEx(int name, void* block, u32 oldSize, u32 newSize, int align);

#ifdef __cplusplus
}
#endif

#endif
