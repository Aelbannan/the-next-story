// Allocators (mem_allocator.h): a heap behind two functions.

#include "heap_common.hpp"

namespace {

void* allocFromExpHeap(MEMAllocator* allocator, u32 size) {
    return MEMAllocFromExpHeapEx(allocator->pHeap, size,
                                 static_cast<s32>(allocator->heapParam1));
}

void freeToExpHeap(MEMAllocator* allocator, void* block) {
    MEMFreeToExpHeap(allocator->pHeap, block);
}

void* allocFromFrmHeap(MEMAllocator* allocator, u32 size) {
    return MEMAllocFromFrmHeapEx(allocator->pHeap, size,
                                 static_cast<s32>(allocator->heapParam1));
}

// A frame heap only frees everything at once.
void freeToFrmHeap(MEMAllocator*, void*) {}

void initAllocator(MEMAllocator* allocator, const MEMAllocatorFunc* funcs,
                   MEMiHeapHead* heap, s32 align) {
    allocator->pFunc = funcs;
    allocator->pHeap = heap;
    allocator->heapParam1 = static_cast<u32>(align);
    allocator->heapParam2 = 0;
}

} // namespace

extern "C" {

void* MEMAllocFromAllocator(MEMAllocator* allocator, u32 size) {
    return allocator->pFunc->allocFunc(allocator, size);
}

void MEMFreeToAllocator(MEMAllocator* allocator, void* block) {
    allocator->pFunc->freeFunc(allocator, block);
}

void MEMInitAllocatorForExpHeap(MEMAllocator* allocator, MEMiHeapHead* heap,
                                s32 align) {
    static const MEMAllocatorFunc funcs = {allocFromExpHeap, freeToExpHeap};
    initAllocator(allocator, &funcs, heap, align);
}

void MEMInitAllocatorForFrmHeap(MEMAllocator* allocator, MEMiHeapHead* heap,
                                s32 align) {
    static const MEMAllocatorFunc funcs = {allocFromFrmHeap, freeToFrmHeap};
    initAllocator(allocator, &funcs, heap, align);
}

} // extern "C"
