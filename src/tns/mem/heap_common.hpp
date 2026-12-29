#ifndef TNS_MEM_HEAP_COMMON_HPP
#define TNS_MEM_HEAP_COMMON_HPP

// Before the SDK, which includes it inside of extern "C"
#include <types.h>

#include <revolution/MEM.h>
#include <revolution/OS.h>

#include <cstddef>

namespace tns {
namespace mem {

// The headers of the heaps and blocks have pointers, and the game puts pointers
// into the blocks: where the console aligns to 4, the PC aligns to this.
constexpr u32 HOST_ALIGN = alignof(void*);

class HeapLock {
public:
    explicit HeapLock(MEMiHeapHead* heap) : mHeap(heap) { LockHeap(mHeap); }
    ~HeapLock() { UnlockHeap(mHeap); }

    HeapLock(const HeapLock&) = delete;
    HeapLock& operator=(const HeapLock&) = delete;

private:
    MEMiHeapHead* mHeap;
};

// The alignment that a caller asked for; its sign is only the direction.
inline u32 hostAlign(s32 align) {
    const u32 size = align < 0 ? 0u - static_cast<u32>(align) : static_cast<u32>(align);
    return size > HOST_ALIGN ? size : HOST_ALIGN;
}

inline u8* alignUp(const void* ptr, u32 align) {
    return static_cast<u8*>(ROUND_UP_PTR(ptr, align));
}

inline u8* alignDown(const void* ptr, u32 align) {
    return static_cast<u8*>(ROUND_DOWN_PTR(ptr, align));
}

// Bytes from one pointer to the next, or 0 if they have passed each other.
inline size_t spaceBetween(const void* start, const void* end) {
    const uintptr_t from = reinterpret_cast<uintptr_t>(start);
    const uintptr_t to = reinterpret_cast<uintptr_t>(end);
    return from < to ? to - from : 0;
}

} // namespace mem
} // namespace tns

#endif
