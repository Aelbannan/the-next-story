#ifndef TNS_ARENA_HPP
#define TNS_ARENA_HPP

// The console's memory as one block of host memory.
//
// An offset into the block is the console's physical address: MEM1 is at 0 and
// MEM2 at 0x10000000. Offsets therefore fit the 32-bit fields of the console's
// data, wherever the host puts the block. The hole between the two regions is
// reserved but not accessible.
//
// OSAddress.h defines OSCachedToPhysical / OSPhysicalToCached as inline
// functions, so they cannot be replaced at link time: on the PC they have to
// forward to the two C functions below. Code that uses OS_CACHE_BASE has to use
// tnsLockedCacheBase() instead.

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

// Physical address of a pointer into the arena. NULL gives 0. A pointer that
// is not in the arena has no physical address: it is reported and gives 0.
u32 tnsCachedToPhysical(const void* ptr);

// Pointer to a physical address. 0 gives NULL, and so does an address outside
// of MEM1 and MEM2, which is also reported.
void* tnsPhysicalToCached(u32 addr);

// The 16 KB that stand in for the locked cache at 0xE0000000.
void* tnsLockedCacheBase(void);

#ifdef __cplusplus
}

namespace tns {
namespace arena {

constexpr u32 MEM1_SIZE = 128u * 1024 * 1024;
constexpr u32 MEM2_OFFSET = 0x10000000;
constexpr u32 MEM2_SIZE = 256u * 1024 * 1024;
constexpr u32 TOTAL_SIZE = MEM2_OFFSET + MEM2_SIZE;

// atn::MemoryManager::Init takes more than 64 MB of MEM2 for a console for
// development, and splits off 65 MB: a heap for its debug menus (2 MB) and a spare
// one. The PC wants that. Without the first heap the operator new of the menus
// returns NULL, and only some compilers check that before they call the constructor.
// Between 64 and 65 MB the size of the main heap would wrap around.
static_assert(MEM2_SIZE >= 2 * 0x4100000u, "MemoryManager needs more of MEM2");

// The console keeps the globals of its OS here. Because the space is reserved,
// offset 0 is never handed out and can mean NULL.
constexpr u32 MEM1_RESERVED = 0x4000;

// Start of the block. The first call allocates it.
u8* base();

// Whether the pointer is into MEM1 or MEM2.
bool contains(const void* ptr);

inline u32 toPhysical(const void* ptr) { return tnsCachedToPhysical(ptr); }

template <typename T = void>
inline T* toCached(u32 addr) {
    return static_cast<T*>(tnsPhysicalToCached(addr));
}

} // namespace arena
} // namespace tns
#endif

#endif
