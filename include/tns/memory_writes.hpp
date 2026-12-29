#ifndef TNS_MEMORY_WRITES_HPP
#define TNS_MEMORY_WRITES_HPP

// Which parts of the arena may have new contents.
//
// The game calls GXInvalidateTexAll several times a frame. On the Wii that is nearly
// free. Aurora, though, has to hash the whole image again to find out whether it changed,
// so it needs to know which ones can have.
//
// What reports writes: the cache functions that a CPU has to call for the GPU to see
// its writes (DCFlushRange, DCStoreRange, ...), reads of files, the movie decoder, and
// atn::MemoryManager. The latter because atn::Loader::LoadFromPack copies files without
// a flush: a new block counts as written, and nobody draws it before it is filled.

#include <types.h>

#include <cstddef>

namespace tns {

// For any thread. Ignores memory that is not in the arena. For a write that is over, or for a
// block that nobody draws from yet.
void noteMemoryWrite(const void* data, size_t size);

// Differs from an earlier result for the same range if there was a write since. It can also
// differ without one, as writes are only counted for whole pages of 16 KB.
u64 getMemoryVersion(const void* data, size_t size);

} // namespace tns

#endif
