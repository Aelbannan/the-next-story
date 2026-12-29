// The caches (OSCache.h) and the CPU (PPCArch.h). The caches of the host are
// coherent, so only the functions that also move data do anything, except that a flush
// tells that the CPU has written something for the GPU.

// Before the SDK, which includes it inside of extern "C"
#include <types.h>

#include <revolution/BASE.h>
#include <revolution/OS.h>

#include <tns/memory_writes.hpp>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

constexpr u32 BLOCK_SIZE = 32;

// The register for the length holds 7 bits, and 0 stands for 128.
size_t blockBytes(u32 blocks) {
    return static_cast<size_t>(blocks != 0 ? blocks : 128) * BLOCK_SIZE;
}

} // namespace

extern "C" {

void DCInvalidateRange(const void*, u32) {}
void DCFlushRange(const void* buf, u32 len) { tns::noteMemoryWrite(buf, len); }
void DCStoreRange(const void* buf, u32 len) { tns::noteMemoryWrite(buf, len); }
void DCFlushRangeNoSync(const void* buf, u32 len) { tns::noteMemoryWrite(buf, len); }
void DCStoreRangeNoSync(const void* buf, u32 len) { tns::noteMemoryWrite(buf, len); }

void DCZeroRange(const void* buf, u32 len) {
    std::memset(const_cast<void*>(buf), 0, len);
    tns::noteMemoryWrite(buf, len);
}

void LCEnable(void) {}
void LCDisable(void) {}

void LCLoadBlocks(void* dst, const void* src, u32 blocks) {
    std::memcpy(dst, src, blockBytes(blocks));
}

void LCStoreBlocks(void* dst, const void* src, u32 blocks) {
    std::memcpy(dst, src, blockBytes(blocks));
    tns::noteMemoryWrite(dst, blockBytes(blocks));
}

// These two return the number of transfers, of up to 128 blocks each.

// Loads whole blocks, as the console does: BlendReader (ModelCalcMatrix.cpp)
// rounds the source down to a block, and its data may end in the last one.
u32 LCLoadData(void* dst, const void* src, u32 len) {
    const u32 blocks = len / BLOCK_SIZE + (len % BLOCK_SIZE != 0 ? 1 : 0);
    std::memcpy(dst, src, static_cast<size_t>(blocks) * BLOCK_SIZE);
    return (blocks + 127) / 128;
}

// Does not write behind the end of the data, unlike the console.
u32 LCStoreData(void* dst, const void* src, u32 len) {
    std::memcpy(dst, src, len);
    tns::noteMemoryWrite(dst, len);
    const u32 blocks = len / BLOCK_SIZE + (len % BLOCK_SIZE != 0 ? 1 : 0);
    return (blocks + 127) / 128;
}

// The transfers above are done when they return.
u32 LCQueueLength(void) { return 0; }
void LCQueueWait(u32) {}

void PPCSync(void) { std::atomic_thread_fence(std::memory_order_seq_cst); }

// The console hangs here. The PC stops, so that a debugger or a crash report
// shows where.
void PPCHalt(void) {
    std::fflush(nullptr);
    std::abort();
}

} // extern "C"
