#pragma once
#ifndef DLMALLOC_H
#define DLMALLOC_H

/*
 * Interface of Doug Lea's malloc 2.8.3 (public domain) as the game uses it: separate heaps ("mspaces") in blocks of
 * memory of the caller. Only the functions that are in the game are declared.
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void* mspace;

/* SVID2/XPG mallinfo, under a name that <malloc.h> of the system does not have */
struct dl_mallinfo {
    size_t arena;    /* +0x00: non-mmapped space allocated from system */
    size_t ordblks;  /* +0x04: number of free chunks */
    size_t smblks;   /* +0x08: always 0 */
    size_t hblks;    /* +0x0C: always 0 */
    size_t hblkhd;   /* +0x10: space in mmapped regions */
    size_t usmblks;  /* +0x14: maximum total allocated space */
    size_t fsmblks;  /* +0x18: always 0 */
    size_t uordblks; /* +0x1C: total allocated space */
    size_t fordblks; /* +0x20: total free space */
    size_t keepcost; /* +0x24: releasable (via malloc_trim) space */
};

mspace create_mspace_with_base(void* base, size_t capacity, int locked);  /* 0x8022AB18 */
size_t destroy_mspace(mspace msp);                                        /* 0x8022ADB8 */
void* mspace_malloc(mspace msp, size_t bytes);                            /* 0x8022ADD4 */
void mspace_free(mspace msp, void* mem);                                  /* 0x8022B114 */
void* mspace_memalign(mspace msp, size_t alignment, size_t bytes);        /* 0x8022B848 */
struct dl_mallinfo mspace_mallinfo(mspace msp);                              /* 0x8022B84C */
size_t mspace_largest_free(mspace msp);                                   /* of the port: in bytes */

#ifdef __cplusplus
}
#endif

#endif /* DLMALLOC_H */
