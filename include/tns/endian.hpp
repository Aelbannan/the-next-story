#pragma once

/**
 * Big-endian disk types and 32-bit self-relative offset pointers for LP64 portability.
 */

#include <types.h>
#include <compat.h>

#ifdef __cplusplus
#include <bit>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace tns {

inline u16 bswap16(u16 v) { return __tns_bswap16(v); }
inline u32 bswap32(u32 v) { return __tns_bswap32(v); }
inline u64 bswap64(u64 v) {
#if defined(_MSC_VER)
    return _byteswap_uint64(v);
#else
    return __builtin_bswap64(v);
#endif
}

template <typename T>
inline T be_swap(T v) {
    static_assert(std::is_trivially_copyable_v<T>, "BE<T> requires trivially copyable type");
    if constexpr (sizeof(T) == 1) {
        return v;
    } else if constexpr (sizeof(T) == 2) {
        u16 raw;
        std::memcpy(&raw, &v, sizeof(raw));
        raw = bswap16(raw);
        T out;
        std::memcpy(&out, &raw, sizeof(out));
        return out;
    } else if constexpr (sizeof(T) == 4) {
        u32 raw;
        std::memcpy(&raw, &v, sizeof(raw));
        raw = bswap32(raw);
        T out;
        std::memcpy(&out, &raw, sizeof(out));
        return out;
    } else if constexpr (sizeof(T) == 8) {
        u64 raw;
        std::memcpy(&raw, &v, sizeof(raw));
        raw = bswap64(raw);
        T out;
        std::memcpy(&out, &raw, sizeof(out));
        return out;
    } else {
        static_assert(sizeof(T) == 0, "Unsupported BE<T> width");
    }
}

/** Loads a T from an address that may be unaligned. */
template <typename T>
inline T load_unaligned(const void* p) {
    T v;
    std::memcpy(&v, p, sizeof(v));
    return v;
}

/** Loads a big-endian T from an address that may be unaligned. */
template <typename T>
inline T be_load(const void* p) {
    return be_swap(load_unaligned<T>(p));
}

/** Swaps `count` consecutive T in place; the address may be unaligned. */
template <typename T>
inline void be_swap_in_place(void* p, std::size_t count = 1) {
    u8* bytes = static_cast<u8*>(p);
    for (std::size_t i = 0; i < count; i++, bytes += sizeof(T)) {
        T v = be_load<T>(bytes);
        std::memcpy(bytes, &v, sizeof(v));
    }
}

/**
 * Fixed-width big-endian scalar for on-disc binary structs.
 * Preserves exact wire size & alignment while converting transparently on read/write.
 */
template <typename T>
struct BE {
    T raw;

    BE() = default;
    BE(T v) : raw(be_swap(v)) {}

    T get() const { return be_swap(raw); }
    void set(T v) { raw = be_swap(v); }

    operator T() const { return get(); }
    BE& operator=(T v) {
        set(v);
        return *this;
    }

    BE& operator+=(T v) { set(static_cast<T>(get() + v)); return *this; }
    BE& operator-=(T v) { set(static_cast<T>(get() - v)); return *this; }
    BE& operator|=(T v) { set(static_cast<T>(get() | v)); return *this; }
    BE& operator&=(T v) { set(static_cast<T>(get() & v)); return *this; }
    BE& operator^=(T v) { set(static_cast<T>(get() ^ v)); return *this; }
};

using be_u16 = BE<u16>;
using be_s16 = BE<s16>;
using be_u32 = BE<u32>;
using be_s32 = BE<s32>;
using be_u64 = BE<u64>;
using be_s64 = BE<s64>;
using be_f32 = BE<f32>;

/**
 * 32-bit self-relative offset pointer for on-disc structs that were patched in-place on 32-bit Wii.
 * Uses bit 31 as an "already relocated" marker; supports +-1 GB relative range on 64-bit hosts.
 */
struct OffsetPtr32 {
    BE<s32> value;

    bool isRelocated() const {
        return (static_cast<u32>(static_cast<s32>(value)) & 0x80000000u) != 0;
    }

    bool setBase(const void* base) {
        if (isRelocated()) return false;
        s32 raw = value.get();
        if (raw == 0) return false;
        const u8* target = static_cast<const u8*>(base) + raw;
        std::ptrdiff_t rel = target - reinterpret_cast<const u8*>(this);
        u32 encoded = (static_cast<u32>(static_cast<s32>(rel)) & 0x7FFFFFFFu) | 0x80000000u;
        value.set(static_cast<s32>(encoded));
        return true;
    }

    template <typename T>
    T* get() const {
        u32 swapped = static_cast<u32>(static_cast<s32>(value));
        if (swapped == 0) return nullptr;
        s32 rel = (swapped & 0x40000000u)
                      ? static_cast<s32>(swapped | 0x80000000u)
                      : static_cast<s32>(swapped & 0x7FFFFFFFu);
        return reinterpret_cast<T*>(const_cast<u8*>(reinterpret_cast<const u8*>(this)) + rel);
    }
};

template <typename T>
struct OffsetPtr {
    OffsetPtr32 inner;

    bool setBase(const void* base) { return inner.setBase(base); }
    bool isRelocated() const { return inner.isRelocated(); }
    T* get() const { return inner.get<T>(); }
    T* operator->() const { return get(); }
    operator T*() const { return get(); }
};

static_assert(sizeof(BE<u16>) == 2, "BE<u16> must be 2 bytes");
static_assert(sizeof(BE<u32>) == 4, "BE<u32> must be 4 bytes");
static_assert(sizeof(BE<f32>) == 4, "BE<f32> must be 4 bytes");
static_assert(sizeof(OffsetPtr32) == 4, "OffsetPtr32 must be 4 bytes");
static_assert(sizeof(OffsetPtr<void>) == 4, "OffsetPtr<T> must be 4 bytes");

} // namespace tns

#endif // __cplusplus
