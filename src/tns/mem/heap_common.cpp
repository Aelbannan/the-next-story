// What all heaps have in common (mem_heapCommon.h).

#include "heap_common.hpp"

#include <cstring>

extern "C" {

// The SDK also keeps a list of all heaps, for MEMFindContainHeap. The game does
// not use that function, so there is no list here.
void MEMiInitHeapHead(MEMiHeapHead* heap, u32 magic, void* start, void* end,
                      u16 opt) {
    std::memset(heap, 0, sizeof(MEMiHeapHead));
    heap->signature = magic;
    heap->childList.offset = offsetof(MEMiHeapHead, link);
    heap->heapStart = static_cast<u8*>(start);
    heap->heapEnd = static_cast<u8*>(end);
    SetOptForHeap(heap, opt);
    OSInitMutex(&heap->mutex);
}

void MEMiFinalizeHeap(MEMiHeapHead* heap) { heap->signature = 0; }

} // extern "C"
