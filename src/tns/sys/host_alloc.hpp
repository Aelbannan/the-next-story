#pragma once

// Memory of the host for the platform layer.
//
// The game replaces the global operator new with atn::MemoryManager. That one hands out the
// console's memory, needs OSInit, and is not safe to use on other threads. So nothing in here may
// use operator new, and neither may the standard library on our behalf: containers take
// HostAllocator, and std::filesystem, std::thread, std::function and the like are out.

// First, as the SDK headers include it (and with it C++ headers) inside extern "C".
#include <types.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string>
#include <vector>

namespace tns {

template <typename T>
struct HostAllocator {
    using value_type = T;

    HostAllocator() = default;
    template <typename U>
    HostAllocator(const HostAllocator<U>&) {}

    T* allocate(std::size_t count) {
        static_assert(alignof(T) <= alignof(std::max_align_t), "malloc aligns less than that");
        void* memory = count <= SIZE_MAX / sizeof(T) ? std::malloc(count * sizeof(T)) : nullptr;
        if (memory == nullptr) {
            std::fprintf(stderr, "[host] out of memory\n");
            std::abort();
        }
        return static_cast<T*>(memory);
    }
    void deallocate(T* memory, std::size_t) { std::free(memory); }

    template <typename U>
    bool operator==(const HostAllocator<U>&) const { return true; }
    template <typename U>
    bool operator!=(const HostAllocator<U>&) const { return false; }
};

using HostString = std::basic_string<char, std::char_traits<char>, HostAllocator<char>>;
template <typename T>
using HostVector = std::vector<T, HostAllocator<T>>;

// An object in static storage that is never destroyed: other threads may still use it while the
// process exits. Meant for static variables of functions, which are made on first use.
template <typename T>
class NeverDestroyed {
public:
    NeverDestroyed() { ::new (static_cast<void*>(mStorage)) T(); }
    NeverDestroyed(const NeverDestroyed&) = delete;
    NeverDestroyed& operator=(const NeverDestroyed&) = delete;

    T& get() { return *std::launder(reinterpret_cast<T*>(mStorage)); }

private:
    alignas(T) unsigned char mStorage[sizeof(T)];
};

} // namespace tns
