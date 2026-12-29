#include <types.h>

// Checksums with a table, built like the ones of the older Nintendo libraries: a context that is started, updated and
// read. The names are descriptive.

// 0x806A243C: table for CRC-8, highest bit first
void MATHi_CRC8InitTable(u8* table, u8 polynomial) {
    u32 i;
    u32 j;

    for (i = 0; i < 256; i++) {
        u32 value = i;

        for (j = 0; j < 8; j++) {
            if (value & 0x80) {
                value = (value << 1) ^ polynomial;
            } else {
                value <<= 1;
            }
        }
        table[i] = value;
    }
}

// 0x806A24DC: table for CRC-32, lowest bit first
void MATHi_CRC32InitTableRev(u32* table, u32 polynomial) {
    u32 i;
    u32 j;

    for (i = 0; i < 256; i++) {
        u32 value = i;

        for (j = 0; j < 8; j++) {
            if (value & 1) {
                value = (value >> 1) ^ polynomial;
            } else {
                value >>= 1;
            }
        }
        table[i] = value;
    }
}

static inline void InitCRC8(u8* context) {
    *context = 0;
}

static inline void UpdateCRC8(const u8* table, u8* context, const void* input, u32 length) {
    u32 value;
    u32 i;
    const u8* data = (const u8*)input;

    value = *context;
    for (i = 0; i < length; i++) {
        value = table[(value ^ *data) & 0xFF];
        data++;
    }
    *context = value;
}

static inline u8 GetCRC8(const u8* context) {
    return *context;
}

static inline void InitCRC32(u32* context) {
    *context = 0xFFFFFFFF;
}

static inline void UpdateCRC32(const u32* table, u32* context, const void* input, u32 length) {
    u32 value;
    u32 i;
    const u8* data = (const u8*)input;

    value = *context;
    for (i = 0; i < length; i++) {
        value = (value >> 8) ^ table[(value ^ *data) & 0xFF];
        data++;
    }
    *context = value;
}

static inline u32 GetCRC32(const u32* context) {
    return ~*context;
}

// 0x806A257C: CRC-8 of a buffer
u8 MATH_CalcCRC8(const u8* table, const void* data, u32 size) {
    u8 context;

    InitCRC8(&context);
    UpdateCRC8(table, &context, data, size);
    return GetCRC8(&context);
}

// 0x806A264C: CRC-32 of a buffer
u32 MATH_CalcCRC32(const u32* table, const void* data, u32 size) {
    u32 context;

    InitCRC32(&context);
    UpdateCRC32(table, &context, data, size);
    return GetCRC32(&context);
}
