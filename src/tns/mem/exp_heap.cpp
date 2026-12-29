// Expanded heaps (mem_expHeap.h): blocks of any size that can be freed one by
// one.
//
// The heap is divided into blocks, each behind a header. The free blocks are in
// a list that is sorted by address, so that neighbors can be joined again.

#include "heap_common.hpp"

using tns::mem::alignDown;
using tns::mem::alignUp;
using tns::mem::HeapLock;
using tns::mem::HOST_ALIGN;
using tns::mem::hostAlign;
using tns::mem::spaceBetween;

namespace {

using Block = MEMiExpHeapMBlock;
using BlockList = MEMiExpHeapMBlockList;

constexpr u32 EXP_HEAP_MAGIC = FOURCC('E', 'X', 'P', 'H');
constexpr u16 BLOCK_FREE = TWOCC('F', 'R');
constexpr u16 BLOCK_USED = TWOCC('U', 'D');

// Less than this is not worth a free block of its own.
constexpr size_t MIN_FREE_REGION = sizeof(Block) + HOST_ALIGN;
// Block::align, the unused space in front of a used block, has 7 bits.
constexpr size_t MAX_PADDING = 127;

struct ExpHeap {
    MEMiHeapHead common;
    MEMiExpHeapHead exp;
};
static_assert(sizeof(ExpHeap) == sizeof(MEMiHeapHead) + sizeof(MEMiExpHeapHead),
              "the header must match the sizes that the game computes");
static_assert(sizeof(Block) % HOST_ALIGN == 0,
              "a block behind an aligned header must be aligned");

struct Region {
    u8* start;
    u8* end;
};

MEMiExpHeapHead& expOf(MEMiHeapHead* heap) {
    return reinterpret_cast<ExpHeap*>(heap)->exp;
}

u8* memoryOf(Block* block) {
    return reinterpret_cast<u8*>(block) + sizeof(Block);
}

Block* blockOf(void* memory) {
    return reinterpret_cast<Block*>(static_cast<u8*>(memory) - sizeof(Block));
}

u8* endOf(Block* block) { return memoryOf(block) + block->size; }

// Returns the block in front of the removed one.
Block* removeBlock(BlockList& list, Block* block) {
    (block->prev != nullptr ? block->prev->next : list.head) = block->next;
    (block->next != nullptr ? block->next->prev : list.tail) = block->prev;
    return block->prev;
}

// Inserts a block behind prev, or at the front if that is NULL.
Block* insertBlock(BlockList& list, Block* block, Block* prev) {
    Block* next = prev != nullptr ? prev->next : list.head;
    block->prev = prev;
    block->next = next;
    (prev != nullptr ? prev->next : list.head) = block;
    (next != nullptr ? next->prev : list.tail) = block;
    return block;
}

Block* initBlock(const Region& region, u16 state) {
    Block* block = reinterpret_cast<Block*>(region.start);
    block->state = state;
    block->settings = 0;
    block->size = static_cast<u32>(spaceBetween(memoryOf(block), region.end));
    block->prev = nullptr;
    block->next = nullptr;
    return block;
}

// Turns a part of a free block into a used one. What is left in front of it and
// behind it stays free if it is large enough.
void* useBlock(MEMiHeapHead* heap, Block* freeBlock, u8* memory, u32 size,
               bool fromTail) {
    MEMiExpHeapHead& exp = expOf(heap);
    Region front = {reinterpret_cast<u8*>(freeBlock), memory - sizeof(Block)};
    Region back = {memory + size, endOf(freeBlock)};
    Block* prev = removeBlock(exp.freeMBlocks, freeBlock);

    // Like the SDK, leave the gaps of the alignment to the used block, but not
    // one that Block::align has no room for.
    const size_t frontSize = spaceBetween(front.start, front.end);
    if (frontSize >= MIN_FREE_REGION &&
        (fromTail || exp.useMarginOfAlign || frontSize > MAX_PADDING)) {
        prev = insertBlock(exp.freeMBlocks, initBlock(front, BLOCK_FREE), prev);
    } else {
        front.end = front.start;
    }

    if (spaceBetween(back.start, back.end) >= MIN_FREE_REGION &&
        (!fromTail || exp.useMarginOfAlign)) {
        insertBlock(exp.freeMBlocks, initBlock(back, BLOCK_FREE), prev);
    } else {
        back.start = back.end;
    }

    FillAllocMemory(heap, front.end,
                    static_cast<u32>(spaceBetween(front.end, back.start)));

    Block* used = initBlock({memory - sizeof(Block), back.start}, BLOCK_USED);
    used->allocDir = fromTail ? 1 : 0;
    used->align = static_cast<u16>(
        spaceBetween(front.end, reinterpret_cast<u8*>(used)));
    used->group = static_cast<u8>(exp.group);
    insertBlock(exp.usedMBlocks, used, exp.usedMBlocks.tail);
    return memory;
}

// Where memory of this size would be in a free block, or NULL if it does not fit.
u8* placeInBlock(Block* block, u32 size, u32 align, bool fromTail) {
    u8* const start = memoryOf(block);
    u8* const end = endOf(block);
    if (size > block->size) {
        return nullptr;
    }
    if (fromTail) {
        u8* memory = alignDown(end - size, align);
        return memory >= start ? memory : nullptr;
    }
    u8* memory = alignUp(start, align);
    return spaceBetween(memory, end) >= size ? memory : nullptr;
}

void* allocBlock(MEMiHeapHead* heap, u32 size, u32 align, bool fromTail) {
    MEMiExpHeapHead& exp = expOf(heap);
    const bool takeFirst = exp.allocMode == MEM_EXP_HEAP_ALLOC_FAST;
    Block* best = nullptr;
    u8* bestMemory = nullptr;

    for (Block* it = fromTail ? exp.freeMBlocks.tail : exp.freeMBlocks.head;
         it != nullptr; it = fromTail ? it->prev : it->next) {
        if (best != nullptr && it->size >= best->size) {
            continue;
        }
        if (u8* memory = placeInBlock(it, size, align, fromTail)) {
            best = it;
            bestMemory = memory;
            if (takeFirst || it->size == size) {
                break;
            }
        }
    }

    return best != nullptr ? useBlock(heap, best, bestMemory, size, fromTail)
                           : nullptr;
}

// Makes a region free and joins it with the free blocks next to it.
void recycleRegion(MEMiExpHeapHead& exp, Region region) {
    Block* prev = nullptr;
    Block* next = exp.freeMBlocks.head;
    while (next != nullptr && reinterpret_cast<u8*>(next) < region.start) {
        prev = next;
        next = next->next;
    }

    if (next != nullptr && reinterpret_cast<u8*>(next) == region.end) {
        region.end = endOf(next);
        removeBlock(exp.freeMBlocks, next);
    }
    if (prev != nullptr && endOf(prev) == region.start) {
        region.start = reinterpret_cast<u8*>(prev);
        prev = removeBlock(exp.freeMBlocks, prev);
    }
    // The region was a used block, so there is room for the header
    insertBlock(exp.freeMBlocks, initBlock(region, BLOCK_FREE), prev);
}

} // namespace

extern "C" {

MEMiHeapHead* MEMCreateExpHeapEx(void* start, u32 size, u16 opt) {
    u8* heapStart = alignUp(start, HOST_ALIGN);
    u8* heapEnd = alignDown(static_cast<u8*>(start) + size, HOST_ALIGN);
    if (spaceBetween(heapStart, heapEnd) < sizeof(ExpHeap) + MIN_FREE_REGION) {
        return nullptr;
    }

    MEMiHeapHead* heap = reinterpret_cast<MEMiHeapHead*>(heapStart);
    MEMiInitHeapHead(heap, EXP_HEAP_MAGIC, heapStart + sizeof(ExpHeap), heapEnd,
                     opt);

    MEMiExpHeapHead& exp = expOf(heap);
    exp = MEMiExpHeapHead();
    exp.allocMode = MEM_EXP_HEAP_ALLOC_FAST;
    insertBlock(exp.freeMBlocks,
                initBlock({heap->heapStart, heap->heapEnd}, BLOCK_FREE), nullptr);
    return heap;
}

MEMiHeapHead* MEMDestroyExpHeap(MEMiHeapHead* heap) {
    MEMiFinalizeHeap(heap);
    return heap;
}

// A negative alignment allocates from the end.
void* MEMAllocFromExpHeapEx(MEMiHeapHead* heap, u32 size, s32 align) {
    if (size > ROUND_DOWN(0xFFFFFFFFu, HOST_ALIGN)) {
        return nullptr;
    }
    size = ROUND_UP(size != 0 ? size : 1, HOST_ALIGN);

    HeapLock lock(heap);
    return allocBlock(heap, size, hostAlign(align), align < 0);
}

void MEMFreeToExpHeap(MEMiHeapHead* heap, void* memBlock) {
    if (memBlock == nullptr) {
        return;
    }

    HeapLock lock(heap);
    MEMiExpHeapHead& exp = expOf(heap);
    Block* block = blockOf(memBlock);
    const Region region = {reinterpret_cast<u8*>(block) - block->align,
                           endOf(block)};
    removeBlock(exp.usedMBlocks, block);
    recycleRegion(exp, region);
}

u32 MEMGetAllocatableSizeForExpHeapEx(MEMiHeapHead* heap, s32 align) {
    const u32 alignment = hostAlign(align);

    HeapLock lock(heap);
    size_t largest = 0;
    for (Block* it = expOf(heap).freeMBlocks.head; it != nullptr; it = it->next) {
        const size_t size =
            spaceBetween(alignUp(memoryOf(it), alignment), endOf(it));
        if (size > largest) {
            largest = size;
        }
    }
    return static_cast<u32>(largest);
}

// Marks the blocks that are allocated from now on.
u16 MEMSetGroupIDForExpHeap(MEMiHeapHead* heap, u16 groupID) {
    HeapLock lock(heap);
    MEMiExpHeapHead& exp = expOf(heap);
    const u16 old = exp.group;
    exp.group = groupID;
    return old;
}

} // extern "C"
