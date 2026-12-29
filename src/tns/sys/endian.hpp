#pragma once

// Readers for on-disc data at any address, on top of <tns/endian.hpp>. They never modify the source.

// First, as the SDK headers include it (and with it C++ headers) inside extern "C".
#include <types.h>

#include <tns/endian.hpp>

namespace tns {

inline u16 readBE16(const void* p) { return be_load<u16>(p); }
inline u32 readBE32(const void* p) { return be_load<u32>(p); }

inline f32 readBEF32(const void* p) {
    const u32 bits = readBE32(p);
    f32 value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

// All hosts are little-endian.
inline u32 readLE32(const void* p) { return load_unaligned<u32>(p); }

} // namespace tns
