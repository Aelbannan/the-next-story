#ifndef RVL_SDK_OS_ADDRESS_H
#define RVL_SDK_OS_ADDRESS_H
#include <types.h>
#ifdef __cplusplus
extern "C" {
#endif

#ifdef __MWERKS__
static inline void* OSPhysicalToCached(u32 ofs) {
    return (void*)(ofs + 0x80000000);
}

static inline void* OSPhysicalToUncached(u32 ofs) {
    return (void*)(ofs + 0xC0000000);
}

static inline void* OSCachedToPhysical(const void* ofs) {
    return (u8*)ofs - 0x80000000;
}

static inline void* OSUncachedToPhysical(const void* ofs) {
    return (void*)((uintptr_t)ofs & 0x3FFFFFFF);
}
#else
// Of the arena, include/tns/arena.hpp
u32 tnsCachedToPhysical(const void* ptr);
void* tnsPhysicalToCached(u32 addr);

static inline void* OSPhysicalToCached(u32 ofs) {
    return tnsPhysicalToCached(ofs);
}

static inline void* OSPhysicalToUncached(u32 ofs) {
    return tnsPhysicalToCached(ofs);
}

static inline void* OSCachedToPhysical(const void* ofs) {
    return (void*)(uintptr_t)tnsCachedToPhysical(ofs);
}

static inline void* OSUncachedToPhysical(const void* ofs) {
    return (void*)(uintptr_t)tnsCachedToPhysical(ofs);
}
#endif

#ifdef __cplusplus
}
#endif
#endif
