#pragma once

/**
 * Big-endian disk types and 32-bit self-relative offset pointers for LP64 portability.
 */

#include <types.h>
#include <compat.h>

#ifdef __cplusplus
#include <cassert>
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

/** BE for a place in a file that is not aligned. */
template <typename T>
struct UnalignedBE {
    u8 raw[sizeof(T)];

    T get() const { return be_load<T>(raw); }
    void set(T v) {
        v = be_swap(v);
        std::memcpy(raw, &v, sizeof(v));
    }

    operator T() const { return get(); }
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
 * Offset is BE<s32>, or UnalignedBE<s32> for a place in the file that is not aligned.
 */
template <typename Offset>
struct BasicOffsetPtr32 {
    Offset value;

    // The offset is relative to the place of the object, so a copy would point somewhere else.
    BasicOffsetPtr32() = default;
    BasicOffsetPtr32(const BasicOffsetPtr32&) = delete;
    BasicOffsetPtr32& operator=(const BasicOffsetPtr32&) = delete;

    /** Points to `target`, which must be within 1 GB: in practice in the same file. */
    void set(const void* target) {
        if (target == nullptr) {
            value.set(0);
            return;
        }
        std::ptrdiff_t rel = static_cast<const u8*>(target) - reinterpret_cast<const u8*>(this);
        assert(rel >= -0x40000000LL && rel < 0x40000000LL);
        value.set(static_cast<s32>((static_cast<u32>(rel) & 0x7FFFFFFFu) | 0x80000000u));
    }

    bool isRelocated() const {
        return (static_cast<u32>(static_cast<s32>(value)) & 0x80000000u) != 0;
    }

    bool setBase(const void* base) {
        if (isRelocated()) return false;
        s32 raw = value.get();
        if (raw == 0) return false;
        set(static_cast<const u8*>(base) + raw);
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

using OffsetPtr32 = BasicOffsetPtr32<BE<s32>>;

template <typename T, typename Offset = BE<s32>>
struct OffsetPtr {
    BasicOffsetPtr32<Offset> inner;

    bool setBase(const void* base) { return inner.setBase(base); }
    bool isRelocated() const { return inner.isRelocated(); }
    /** The number in the file, only valid before it is relocated. */
    u32 getFileOffset() const { return static_cast<u32>(inner.value.get()); }
    void set(T* target) { inner.set(target); }
    T* get() const { return inner.template get<T>(); }
    T* operator->() const { return get(); }
    operator T*() const { return get(); }
};

template <typename T>
using UnalignedOffsetPtr = OffsetPtr<T, UnalignedBE<s32>>;

static_assert(sizeof(BE<u16>) == 2, "BE<u16> must be 2 bytes");
static_assert(sizeof(BE<u32>) == 4, "BE<u32> must be 4 bytes");
static_assert(sizeof(BE<f32>) == 4, "BE<f32> must be 4 bytes");
static_assert(sizeof(OffsetPtr32) == 4, "OffsetPtr32 must be 4 bytes");
static_assert(sizeof(OffsetPtr<void>) == 4, "OffsetPtr<T> must be 4 bytes");
static_assert(sizeof(UnalignedOffsetPtr<void>) == 4 && alignof(UnalignedOffsetPtr<void>) == 1);

} // namespace tns

#endif // __cplusplus
