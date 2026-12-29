// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "revoex/NWC24UserId.h"

// Check of the friend code of the console.

#define USER_ID_MASK 0x001FFFFFFFFFFFFFULL
#define USER_ID_XOR 0x00005E5E5E5E5E5EULL
#define MIXED_ID_XOR 0x0000B3B3B3B3B3B3ULL

#define CHECK_POLYNOMIAL 0x635ULL

// The inverse of the nibble table of the mixing
static const u8 TtableInv[16] = {13, 5, 9, 7, 0, 15, 10, 2, 12, 3, 14, 1, 8, 6, 11, 4};
// Where each byte comes from
static const u8 ExcTable[8] = {1, 5, 0, 4, 2, 3, 6, 7};

static u64 getUnScrambleId(u64 v);

// The remainder is not 0 if the friend code is wrong
static int checkCRC(u64 v) {
    int i;

    for (i = 0; i < 43; i++) {
        if ((v >> (53 - (i + 1))) & 1) {
            v ^= CHECK_POLYNOMIAL << (42 - i);
        }
    }

    return v != 0;
}

// 0x806A1C40
NWC24Err NWC24iCheckUserIdCRC(u64 userId) {
    u64 id = getUnScrambleId(userId);

    if (!checkCRC(id)) {
        return NWC24_OK;
    }

    return NWC24_ERR_ID_CRC;
}

static u8 getbyte(u64 value, u8 index) {
    return (value >> (index * 8)) & 0xFF;
}

static u64 setbyte(u64 value, u8 index, u8 set) {
    return (value & ~(0xFFULL << ((u64)8 * index))) | ((u64)set << ((u64)8 * index));
}

// 0x806A1CD8: undoes the mixing of the bits of a friend code
static u64 getUnScrambleId(u64 v) {
    u64 mixed;
    u8 i;

    v &= USER_ID_MASK;
    v ^= USER_ID_XOR;
    v &= USER_ID_MASK;
    v |= (((v & 0xFF) << 5) & 0x20) << 48;
    v >>= 1;

    mixed = v;
    for (i = 0; i < 6; ++i) {
        v = setbyte(v, i, getbyte(mixed, ExcTable[i]));
    }

    for (i = 0; i < 6; ++i) {
        v = setbyte(v, i, (TtableInv[(getbyte(v, i) >> 4) & 0xF] << 4) | TtableInv[getbyte(v, i) & 0xF]);
    }

    v = ((v & 0x7FFFFFFFFFFULL) << 10) | ((v >> 43) & 0x3FF);
    v ^= MIXED_ID_XOR;
    return v;
}
