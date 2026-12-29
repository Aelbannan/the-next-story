#include "tns/memory_writes.hpp"

#include "tns/arena.hpp"

#include <algorithm>
#include <atomic>

namespace {

constexpr size_t kPageSize = 16 * 1024;

// The number of writes to each page. Zero before any constructor runs.
std::atomic<u32> s_writes[tns::arena::TOTAL_SIZE / kPageSize];

template <typename Function>
void forEachPage(const void* data, size_t size, Function&& function) {
    if (data == nullptr || size == 0 || !tns::arena::contains(data)) {
        return;
    }
    const size_t begin = static_cast<const u8*>(data) - tns::arena::base();
    const size_t end = begin + std::min<size_t>(size, tns::arena::TOTAL_SIZE - begin);
    for (size_t page = begin / kPageSize; page <= (end - 1) / kPageSize; page++) {
        function(s_writes[page]);
    }
}

} // namespace

void tns::noteMemoryWrite(const void* data, size_t size) {
    forEachPage(data, size, [](std::atomic<u32>& writes) {
        writes.fetch_add(1, std::memory_order_release);
    });
}

// The counters only grow, so their sum changes with each of them.
u64 tns::getMemoryVersion(const void* data, size_t size) {
    u64 version = 0;
    forEachPage(data, size, [&version](std::atomic<u32>& writes) {
        version += writes.load(std::memory_order_acquire);
    });
    return version;
}
