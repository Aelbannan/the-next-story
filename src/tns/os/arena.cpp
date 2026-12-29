// The memory arenas of the console (OSArena.h, OSMemory.h), in one block of host
// memory.

#include "tns/arena.hpp"

#include <revolution/OS.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/mman.h>
#endif

namespace tns {
namespace arena {
namespace {

[[noreturn]] void failAllocation() {
    std::fprintf(stderr, "[arena] cannot allocate %u MB\n",
                 TOTAL_SIZE / (1024 * 1024));
    std::abort();
}

// Reserves the whole block and makes MEM1 and MEM2 accessible. The host clears
// the memory and aligns it to a page.
u8* allocate() {
#if defined(_WIN32)
    u8* block = static_cast<u8*>(
        VirtualAlloc(nullptr, TOTAL_SIZE, MEM_RESERVE, PAGE_NOACCESS));
    if (block == nullptr ||
        VirtualAlloc(block, MEM1_SIZE, MEM_COMMIT, PAGE_READWRITE) == nullptr ||
        VirtualAlloc(block + MEM2_OFFSET, MEM2_SIZE, MEM_COMMIT,
                     PAGE_READWRITE) == nullptr) {
        failAllocation();
    }
    return block;
#else
    void* map = mmap(nullptr, TOTAL_SIZE, PROT_NONE,
                     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (map == MAP_FAILED) {
        failAllocation();
    }

    u8* block = static_cast<u8*>(map);
    if (mprotect(block, MEM1_SIZE, PROT_READ | PROT_WRITE) != 0 ||
        mprotect(block + MEM2_OFFSET, MEM2_SIZE, PROT_READ | PROT_WRITE) != 0) {
        failAllocation();
    }
    return block;
#endif
}

struct Bounds {
    std::atomic<u8*> mem1Lo;
    std::atomic<u8*> mem1Hi;
    std::atomic<u8*> mem2Lo;
    std::atomic<u8*> mem2Hi;

    Bounds()
        : mem1Lo(base() + MEM1_RESERVED), mem1Hi(base() + MEM1_SIZE),
          mem2Lo(base() + MEM2_OFFSET), mem2Hi(base() + TOTAL_SIZE) {}
};

Bounds& bounds() {
    static Bounds instance;
    return instance;
}

// Whether there is memory at an offset into the block.
bool isMemoryOffset(uintptr_t offset) {
    return offset < MEM1_SIZE || (offset >= MEM2_OFFSET && offset < TOTAL_SIZE);
}

// The end of a region counts too: it is the end of a range (OSGetMEM1ArenaHi).
bool isRangeOffset(uintptr_t offset) {
    return isMemoryOffset(offset) || offset == MEM1_SIZE || offset == TOTAL_SIZE;
}

// A wrong address tends to come back every frame.
bool shouldReport() {
    static std::atomic<int> count(0);
    return count.fetch_add(1, std::memory_order_relaxed) < 16;
}

} // namespace

u8* base() {
    static u8* const block = allocate();
    return block;
}

bool contains(const void* ptr) {
    // A pointer below the block wraps around to a large offset.
    const uintptr_t offset =
        reinterpret_cast<uintptr_t>(ptr) - reinterpret_cast<uintptr_t>(base());
    return isMemoryOffset(offset);
}

} // namespace arena
} // namespace tns

using namespace tns::arena;

extern "C" {

u32 tnsCachedToPhysical(const void* ptr) {
    if (ptr == nullptr) {
        return 0;
    }

    const uintptr_t offset =
        reinterpret_cast<uintptr_t>(ptr) - reinterpret_cast<uintptr_t>(base());
    if (!isRangeOffset(offset)) {
        if (shouldReport()) {
            OSReport("[arena] %p is not in the arena\n", ptr);
        }
        return 0;
    }
    return static_cast<u32>(offset);
}

void* tnsPhysicalToCached(u32 addr) {
    if (addr == 0) {
        return nullptr;
    }

    // Something is about to be read there, so the end of a region will not do
    if (!isMemoryOffset(addr)) {
        if (shouldReport()) {
            OSReport("[arena] 0x%08x is not a physical address\n", addr);
        }
        return nullptr;
    }
    return base() + addr;
}

void* tnsLockedCacheBase(void) {
    alignas(32) static u8 lockedCache[16 * 1024];
    return lockedCache;
}

void* OSGetMEM1ArenaHi(void) { return bounds().mem1Hi; }
void* OSGetMEM2ArenaHi(void) { return bounds().mem2Hi; }
void* OSGetMEM1ArenaLo(void) { return bounds().mem1Lo; }
void* OSGetMEM2ArenaLo(void) { return bounds().mem2Lo; }

void OSSetMEM1ArenaHi(void* hi) { bounds().mem1Hi = static_cast<u8*>(hi); }
void OSSetMEM2ArenaHi(void* hi) { bounds().mem2Hi = static_cast<u8*>(hi); }
void OSSetMEM1ArenaLo(void* lo) { bounds().mem1Lo = static_cast<u8*>(lo); }
void OSSetMEM2ArenaLo(void* lo) { bounds().mem2Lo = static_cast<u8*>(lo); }

void* OSGetArenaHi(void) { return OSGetMEM1ArenaHi(); }
void* OSGetArenaLo(void) { return OSGetMEM1ArenaLo(); }
void OSSetArenaHi(void* hi) { OSSetMEM1ArenaHi(hi); }
void OSSetArenaLo(void* lo) { OSSetMEM1ArenaLo(lo); }

u32 OSGetPhysicalMem1Size(void) { return MEM1_SIZE; }
u32 OSGetPhysicalMem2Size(void) { return MEM2_SIZE; }
u32 OSGetConsoleSimulatedMem1Size(void) { return MEM1_SIZE; }
u32 OSGetConsoleSimulatedMem2Size(void) { return MEM2_SIZE; }

void* OSAllocFromMEM1ArenaLo(size_t size, u32 align) {
    u8* start = static_cast<u8*>(ROUND_UP_PTR(OSGetMEM1ArenaLo(), align));
    OSSetMEM1ArenaLo(ROUND_UP_PTR(start + size, align));
    return start;
}

} // extern "C"
