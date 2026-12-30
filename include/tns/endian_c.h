#ifndef TNS_ENDIAN_C_H
#define TNS_ENDIAN_C_H

/* Big-endian numbers at any address, for the C sources. C++ has tns/endian.hpp. */

#include <types.h>

static inline u32 tns_load_be32(const void* data) {
    const u8* bytes = (const u8*)data;
    return (u32)bytes[0] << 24 | (u32)bytes[1] << 16 | (u32)bytes[2] << 8 | bytes[3];
}

static inline void tns_store_be32(void* data, u32 value) {
    u8* bytes = (u8*)data;
    bytes[0] = (u8)(value >> 24);
    bytes[1] = (u8)(value >> 16);
    bytes[2] = (u8)(value >> 8);
    bytes[3] = (u8)value;
}

static inline u64 tns_load_be64(const void* data) {
    return (u64)tns_load_be32(data) << 32 | tns_load_be32((const u8*)data + 4);
}

static inline void tns_store_be64(void* data, u64 value) {
    tns_store_be32(data, (u32)(value >> 32));
    tns_store_be32((u8*)data + 4, (u32)value);
}

#endif
