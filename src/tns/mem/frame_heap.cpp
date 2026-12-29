// Frame heaps (mem_frameHeap.h).
//
// A frame heap hands out memory from both of its ends and frees it all at once,
// or back to a recorded state. Its header is at the start of its memory.

#include "heap_common.hpp"

using tns::mem::alignDown;
using tns::mem::alignUp;
using tns::mem::HeapLock;
using tns::mem::hostAlign;
using tns::mem::spaceBetween;

namespace {

constexpr u32 FRAME_HEAP_MAGIC = FOURCC('F', 'R', 'M', 'H');

struct FrameHeap {
    MEMiHeapHead common;
    MEMiFrmHeapHead frame;
};
static_assert(sizeof(FrameHeap) == MEM_FRM_HEAP_MIN_SIZE,
              "the header must match the sizes that the game computes");

MEMiFrmHeapHead& frameOf(MEMiHeapHead* heap) {
    return reinterpret_cast<FrameHeap*>(heap)->frame;
}

void* allocFromHead(MEMiHeapHead* heap, u32 size, u32 align) {
    MEMiFrmHeapHead& frame = frameOf(heap);
    u8* start = alignUp(frame.head, align);
    if (start > frame.tail || size > spaceBetween(start, frame.tail)) {
        return nullptr;
    }

    u8* end = start + size;
    FillAllocMemory(heap, frame.head, static_cast<u32>(spaceBetween(frame.head, end)));
    frame.head = end;
    return start;
}

void* allocFromTail(MEMiHeapHead* heap, u32 size, u32 align) {
    MEMiFrmHeapHead& frame = frameOf(heap);
    if (size > spaceBetween(frame.head, frame.tail)) {
        return nullptr;
    }

    u8* start = alignDown(frame.tail - size, align);
    if (start < frame.head) {
        return nullptr;
    }

    FillAllocMemory(heap, start, static_cast<u32>(spaceBetween(start, frame.tail)));
    frame.tail = start;
    return start;
}

} // namespace

extern "C" {

MEMiHeapHead* MEMCreateFrmHeapEx(void* start, u32 size, u16 opt) {
    // The header has pointers, which the PC wants aligned to 8
    u8* heapStart = alignUp(start, alignof(FrameHeap));
    u8* heapEnd = alignDown(static_cast<u8*>(start) + size, 4);
    if (spaceBetween(heapStart, heapEnd) < sizeof(FrameHeap)) {
        return nullptr;
    }

    MEMiHeapHead* heap = reinterpret_cast<MEMiHeapHead*>(heapStart);
    MEMiInitHeapHead(heap, FRAME_HEAP_MAGIC, heapStart + sizeof(FrameHeap),
                     heapEnd, opt);

    MEMiFrmHeapHead& frame = frameOf(heap);
    frame.head = heap->heapStart;
    frame.tail = heap->heapEnd;
    frame.states = nullptr;
    return heap;
}

MEMiHeapHead* MEMDestroyFrmHeap(MEMiHeapHead* heap) {
    MEMiFinalizeHeap(heap);
    return heap;
}

// A negative alignment allocates from the end.
void* MEMAllocFromFrmHeapEx(MEMiHeapHead* heap, u32 size, s32 align) {
    if (size > ROUND_DOWN(0xFFFFFFFFu, 4)) {
        return nullptr;
    }
    size = ROUND_UP(size != 0 ? size : 1, 4);

    HeapLock lock(heap);
    return align >= 0 ? allocFromHead(heap, size, hostAlign(align))
                      : allocFromTail(heap, size, hostAlign(align));
}

void MEMFreeToFrmHeap(MEMiHeapHead* heap, u32 flags) {
    HeapLock lock(heap);
    MEMiFrmHeapHead& frame = frameOf(heap);

    if (flags & MEM_FRM_HEAP_FREE_TO_HEAD) {
        frame.head = heap->heapStart;
        frame.states = nullptr;
    }
    if (flags & MEM_FRM_HEAP_FREE_TO_TAIL) {
        // The recorded states must not bring the freed blocks back
        for (MEMiFrmHeapState* state = frame.states; state != nullptr;
             state = state->next) {
            state->tail = heap->heapEnd;
        }
        frame.tail = heap->heapEnd;
    }
}

u32 MEMGetAllocatableSizeForFrmHeapEx(MEMiHeapHead* heap, s32 align) {
    HeapLock lock(heap);
    const MEMiFrmHeapHead& frame = frameOf(heap);
    return static_cast<u32>(
        spaceBetween(alignUp(frame.head, hostAlign(align)), frame.tail));
}

// The state is stored in the heap itself, and freeing to it frees it as well.
BOOL MEMRecordStateForFrmHeap(MEMiHeapHead* heap, u32 id) {
    HeapLock lock(heap);
    MEMiFrmHeapHead& frame = frameOf(heap);
    u8* const head = frame.head;

    auto* state = static_cast<MEMiFrmHeapState*>(allocFromHead(
        heap, sizeof(MEMiFrmHeapState), alignof(MEMiFrmHeapState)));
    if (state == nullptr) {
        return FALSE;
    }

    state->id = id;
    state->head = head;
    state->tail = frame.tail;
    state->next = frame.states;
    frame.states = state;
    return TRUE;
}

// ID 0 stands for the last state that was recorded.
BOOL MEMFreeByStateToFrmHeap(MEMiHeapHead* heap, u32 id) {
    HeapLock lock(heap);
    MEMiFrmHeapHead& frame = frameOf(heap);

    MEMiFrmHeapState* state = frame.states;
    if (id != 0) {
        while (state != nullptr && state->id != id) {
            state = state->next;
        }
    }
    if (state == nullptr) {
        return FALSE;
    }

    frame.head = state->head;
    frame.tail = state->tail;
    frame.states = state->next;
    return TRUE;
}

} // extern "C"
