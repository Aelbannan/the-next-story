// See atn/net/WireFormat.h. Not a part of the original game.
#include "atn/net/WireFormat.h"

#include <tns/endian.hpp>

#include <string.h>

namespace atn {
namespace net {
namespace {

enum { MAX_FIELDS = 32 };

struct Entry {
    int mSize;       // of one unit in bytes
    int mCount;      // of units
    int mFieldNum;   // of the bit fields, 0 if there are none
    int mWidths[MAX_FIELDS];
};

int ReadNumber(const char** text) {
    int value = 0;
    while (**text >= '0' && **text <= '9' && value < 0x10000) {
        value = value * 10 + (**text - '0');
        (*text)++;
    }
    return value;
}

// 1 for an entry, 0 at the end, -1 for an error.
int ReadEntry(const char** text, Entry* entry) {
    while (**text == ' ') {
        (*text)++;
    }
    const char kind = **text;
    if (kind == '\0') {
        return 0;
    }
    (*text)++;
    entry->mFieldNum = 0;
    if (kind == '{') {
        int bits = 0;
        for (;;) {
            const int width = ReadNumber(text);
            if (width <= 0 || entry->mFieldNum == MAX_FIELDS) {
                return -1;
            }
            entry->mWidths[entry->mFieldNum++] = width;
            bits += width;
            const char next = *(*text)++;
            if (next == '}') {
                break;
            }
            if (next != ',') {
                return -1;
            }
        }
        if (bits != 8 && bits != 16 && bits != 32) {
            return -1;
        }
        entry->mSize = bits / 8;
        entry->mCount = 1;
        return 1;
    }
    entry->mSize = kind == 'b' ? 1 : kind == 'h' ? 2 : kind == 'w' ? 4 : 0;
    entry->mCount = ReadNumber(text);
    return entry->mSize != 0 && entry->mCount > 0 ? 1 : -1;
}

// Turns the order of the bit fields around. They keep their own bits.
unsigned int MirrorFields(const Entry& entry, unsigned int value, bool toWire) {
    unsigned int result = 0;
    int low = 0;
    int high = entry.mSize * 8;
    for (int i = 0; i < entry.mFieldNum; i++) {
        const int width = entry.mWidths[i];
        const unsigned int mask = width == 32 ? 0xFFFFFFFFu : (1u << width) - 1;
        high -= width;
        result |= toWire ? (value >> low & mask) << high : (value >> high & mask) << low;
        low += width;
    }
    return result;
}

unsigned int Load(const unsigned char* data, int size, bool isWire) {
    if (size == 1) {
        return *data;
    }
    if (size == 2) {
        return isWire ? tns::be_load<u16>(data) : tns::load_unaligned<u16>(data);
    }
    return isWire ? tns::be_load<u32>(data) : tns::load_unaligned<u32>(data);
}

void Store(unsigned char* data, int size, unsigned int value, bool isWire) {
    if (size == 1) {
        *data = static_cast<unsigned char>(value);
    } else if (size == 2) {
        u16 half = static_cast<u16>(value);
        half = isWire ? tns::bswap16(half) : half;
        memcpy(data, &half, sizeof(half));
    } else {
        u32 word = isWire ? tns::bswap32(value) : value;
        memcpy(data, &word, sizeof(word));
    }
}

void Convert(const char* layout, void* dst, const void* src, bool toWire) {
    unsigned char* out = static_cast<unsigned char*>(dst);
    const unsigned char* in = static_cast<const unsigned char*>(src);
    Entry entry;
    while (ReadEntry(&layout, &entry) == 1) {
        for (int i = 0; i < entry.mCount; i++) {
            unsigned int value = Load(in, entry.mSize, !toWire);
            if (entry.mFieldNum != 0) {
                value = MirrorFields(entry, value, toWire);
            }
            Store(out, entry.mSize, value, toWire);
            in += entry.mSize;
            out += entry.mSize;
        }
    }
}

}  // namespace

int GetWireSize(const char* layout) {
    int size = 0;
    Entry entry;
    int result;
    while ((result = ReadEntry(&layout, &entry)) == 1) {
        size += entry.mSize * entry.mCount;
    }
    return result == 0 ? size : -1;
}

void ToWire(const char* layout, void* wire, const void* host) {
    Convert(layout, wire, host, true);
}

void FromWire(const char* layout, void* host, const void* wire) {
    Convert(layout, host, wire, false);
}

}  // namespace net
}  // namespace atn
