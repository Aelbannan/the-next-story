#include <revolution/MEM.h>

static void* AllocatorAllocForExpHeap_(MEMAllocator* allocator, u32 size) {
    return MEMAllocFromExpHeapEx(allocator->pHeap, size, allocator->heapParam1);
}

static void AllocatorFreeForExpHeap_(MEMAllocator* allocator, void* block) {
    MEMFreeToExpHeap(allocator->pHeap, block);
}

void* MEMAllocFromAllocator(MEMAllocator* allocator, u32 size) {
    return allocator->pFunc->allocFunc(allocator, size);
}

void MEMFreeToAllocator(MEMAllocator* allocator, void* block) {
    allocator->pFunc->freeFunc(allocator, block);
}

void MEMInitAllocatorForExpHeap(MEMAllocator* allocator, MEMiHeapHead* heap,
                                s32 align) {
    static const MEMAllocatorFunc sAllocatorFunc = {AllocatorAllocForExpHeap_,
                                                     AllocatorFreeForExpHeap_};
    allocator->pFunc = &sAllocatorFunc;
    allocator->pHeap = heap;
    allocator->heapParam1 = align;
    allocator->heapParam2 = 0;
}
