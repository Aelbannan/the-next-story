// CX (decompression): run length, LZ, Huffman and difference filter at once; LZ and LH as streams.
//
// CX streams are little-endian, unlike the rest of the disc: retail loads words and
// swaps them. The destination is host memory in the byte order of the file. The Huffman and LH
// trees address nodes relative to an aligned table, so positions in them are kept as indices and
// not as masked pointers.
//
// The functions that uncompress all at once are not told the length of the source, so a truncated
// one cannot be noticed. The streams do not know where the output starts, so they cannot notice a
// copy from before it. Retail has the same gaps.

// First, as the SDK headers include it (and with it C++ headers) inside extern "C".
#include <types.h>

#include <revolution/CX.h>
#include <revolution/OS.h>

#include "endian.hpp"

#include <string.h>

using namespace tns;

namespace {

enum {
    CX_ERR_BAD_TABLE = -5, // the header has the others
};

// Reads bits, most significant first. The unread bits live in the context between calls.
struct BitReader {
    const u8* src;
    u32 remaining;
    u32 buffer;
    u32 count;

    // Returns the next `len` (up to 32) bits, or -1 if the source ran out first.
    s64 read(u32 len) {
        u32 overflow = 0;
        while (count < len) {
            if (remaining == 0) {
                return -1;
            }
            if (count > 24) {
                overflow = buffer >> 24;
            }
            buffer = (buffer << 8) | *src++;
            remaining--;
            count += 8;
        }

        const u64 bits = (static_cast<u64>(overflow) << 32) | buffer;
        count -= len;
        return static_cast<s64>((bits >> count) & ((1ull << len) - 1));
    }
};

enum WalkResult { WALK_LEAF, WALK_NEED_DATA, WALK_BAD_TABLE };

// Walks an LH tree from `node` until a leaf, whose value goes to `value`. A node holds
// the distance to its pair of children in the low bits and two flags, telling which of
// them are leaves, in the top bits. Without enough data `node` stays where to resume.
WalkResult walkTree(BitReader& reader, const u16* table, u32 tableLen, u32 valueBits, u32& node,
                    u16& value) {
    const u32 distanceMask = (1u << (valueBits - 2)) - 1;
    const u32 leafFlag = 1u << (valueBits - 1);

    while (true) {
        const s64 bit = reader.read(1);
        if (bit < 0) {
            return WALK_NEED_DATA;
        }

        const u32 entry = table[node];
        const u32 child =
            (node & ~1u) + ((entry & distanceMask) + 1) * 2 + static_cast<u32>(bit);
        if (child >= tableLen) {
            return WALK_BAD_TABLE;
        }
        if (entry & (leafFlag >> bit)) {
            value = table[child];
            return WALK_LEAF;
        }
        node = child;
    }
}

// Reads the entries of a packed tree, `bitsLeft` bits in all, then its padding.
// Returns false if the source ran out.
bool readTable(BitReader& reader, u16* table, u32 tableLen, u32 valueBits, u32& index,
               s32& bitsLeft) {
    while (bitsLeft >= static_cast<s32>(valueBits)) {
        const s64 value = reader.read(valueBits);
        if (value < 0) {
            return false;
        }
        // Padding, or a corrupt size, can go past the end of the table.
        if (index < tableLen) {
            table[index] = static_cast<u16>(value);
        }
        index++;
        bitsLeft -= valueBits;
    }

    if (bitsLeft > 0) {
        if (reader.read(static_cast<u32>(bitsLeft)) < 0) {
            return false;
        }
        bitsLeft = 0;
    }
    return true;
}

const u32 TABLE9_LEN = sizeof(CXUncompContextLH::huffTable9) / sizeof(u16);
const u32 TABLE12_LEN = sizeof(CXUncompContextLH::huffTable12) / sizeof(u16);

// Reads the header: the type, then the size in 24 bits, or in a second word if those are 0.
// Returns the start of the data.
const u8* readHeader(const u8* src, u32& size) {
    size = readLE32(src) >> 8;
    if (size != 0) {
        return src + 4;
    }
    size = readLE32(src + 4);
    return src + 8;
}

} // namespace

extern "C" {

void CXUncompressAny(const void* src, void* dest) {
    switch (*static_cast<const u8*>(src) & CX_COMPRESSION_TYPE_MASK) {
    case CX_COMPRESSION_RL: CXUncompressRL(src, dest); break;
    case CX_COMPRESSION_LZ: CXUncompressLZ(src, dest); break;
    case CX_COMPRESSION_HUFFMAN: CXUncompressHuffman(src, dest); break;
    case CX_COMPRESSION_DIFF: CXUnfilterDiff(src, dest); break;
    }
}

void CXUncompressRL(const void* source, void* dest) {
    u32 remaining;
    const u8* src = readHeader(static_cast<const u8*>(source), remaining);
    u8* dst = static_cast<u8*>(dest);

    while (remaining > 0) {
        const u8 flags = *src++;
        const bool isRun = (flags & 0x80) != 0;
        u32 length = (flags & 0x7F) + (isRun ? 3 : 1);
        if (length > remaining) {
            length = remaining;
        }

        if (isRun) {
            memset(dst, *src++, length);
        } else {
            memcpy(dst, src, length);
            src += length;
        }
        dst += length;
        remaining -= length;
    }
}

void CXUncompressLZ(const void* source, void* dest) {
    const bool isExtended = (*static_cast<const u8*>(source) & 0x0F) != 0;
    u32 remaining;
    const u8* src = readHeader(static_cast<const u8*>(source), remaining);
    u8* dst = static_cast<u8*>(dest);

    while (remaining > 0) {
        u32 flags = *src++;
        for (int i = 0; i < 8 && remaining > 0; i++, flags <<= 1) {
            if ((flags & 0x80) == 0) {
                *dst++ = *src++;
                remaining--;
                continue;
            }

            // A copy of earlier output
            u32 length = src[0] >> 4;
            if (!isExtended) {
                length += 3;
            } else if (length == 1) {
                length = ((src[0] & 0x0Fu) << 12 | src[1] << 4 | src[2] >> 4) + 0xFF + 0xF + 3;
                src += 2;
            } else if (length == 0) {
                length = ((src[0] & 0x0Fu) << 4 | src[1] >> 4) + 0xF + 2;
                src += 1;
            } else {
                length += 1;
            }
            const u32 distance = ((src[0] & 0x0Fu) << 8 | src[1]) + 1;
            src += 2;
            if (distance > static_cast<size_t>(dst - static_cast<u8*>(dest))) {
                OSReport("CX: corrupt LZ data at %p\n", source);
                return;
            }

            if (length > remaining) {
                length = remaining;
            }
            remaining -= length;
            // Byte by byte: the ranges overlap when the distance is short.
            for (; length > 0; length--, dst++) {
                *dst = *(dst - distance);
            }
        }
    }
}

// Undoes the filter that stores each byte or halfword as the difference to the one before.
void CXUnfilterDiff(const void* source, void* dest) {
    const bool isHalfword = (*static_cast<const u8*>(source) & 0x0F) == 1;
    u32 remaining = readLE32(source) >> 8; // retail knows no second word here
    const u8* src = static_cast<const u8*>(source) + 4;
    u8* dst = static_cast<u8*>(dest);

    if (!isHalfword) {
        u8 sum = 0;
        for (; remaining > 0; remaining--) {
            sum = static_cast<u8>(sum + *src++);
            *dst++ = sum;
        }
        return;
    }

    u16 sum = 0;
    for (; remaining >= 2; remaining -= 2, src += 2, dst += 2) {
        sum = static_cast<u16>(sum + (src[0] | src[1] << 8));
        dst[0] = static_cast<u8>(sum);
        dst[1] = static_cast<u8>(sum >> 8);
    }
}

void CXUncompressHuffman(const void* source, void* dest) {
    const u8* src = static_cast<const u8*>(source);
    u8* dst = static_cast<u8*>(dest);
    const u32 symbolBits = src[0] & 0xF; // 4 or 8
    const u32 symbolsPerWord = 4 + (src[0] & 7);
    u32 remaining;
    // The tree starts with its size, so that the root is node 1.
    const u8* tree = readHeader(src, remaining);
    const u32 treeSize = (tree[0] + 1u) * 2;
    const u8* words = tree + treeSize;
    if (symbolBits != 4 && symbolBits != 8) {
        OSReport("CX: unknown kind of Huffman data at %p\n", source);
        return;
    }

    u32 node = 1;
    u32 output = 0;
    u32 symbols = 0;

    while (remaining > 0) {
        u32 bits = readLE32(words);
        words += 4;

        for (int i = 0; i < 32 && remaining > 0; i++, bits <<= 1) {
            const u32 bit = bits >> 31;
            const u32 entry = tree[node];
            node = (node & ~1u) + ((entry & 0x3F) + 1) * 2 + bit;
            if (node >= treeSize) {
                OSReport("CX: corrupt Huffman data at %p\n", source);
                return;
            }
            if (((entry << bit) & 0x80) == 0) {
                continue;
            }

            // A leaf. Symbols fill the output word from the low end.
            output = (output >> symbolBits) | (static_cast<u32>(tree[node]) << (32 - symbolBits));
            node = 1;
            if (++symbols == symbolsPerWord) {
                symbols = 0;
                for (int j = 0; j < 4 && remaining > 0; j++, remaining--) {
                    *dst++ = static_cast<u8>(output >> (j * 8));
                }
            }
        }
    }
}

void CXInitUncompContextLZ(CXUncompContextLZ* context, void* dest) {
    context->destp = static_cast<u8*>(dest);
    context->destCount = 0;
    context->forceDestCount = 0;
    context->length = 0;
    context->lengthFlg = 3;
    context->flags = 0;
    context->flagIndex = 0;
    context->headerSize = 8;
    context->exFormat = 0;
}

// Uncompresses the next `len` bytes of the stream, which may end anywhere. Returns how many
// bytes of output are still missing (-1 inside of the header), or a negative error.
s32 CXReadUncompLZ(CXUncompContextLZ* context, const void* data, u32 len) {
    const u8* src = static_cast<const u8*>(data);
    const u8* const end = src + len;

    // headerSize counts the bytes to come, of which the first of 8 is the type.
    while (context->headerSize > 0) {
        if (src == end) {
            return -1;
        }
        const u32 value = *src++;
        if (context->headerSize == 8) {
            if ((value & CX_COMPRESSION_TYPE_MASK) != CX_COMPRESSION_LZ || (value & 0x0F) > 1) {
                return CX_ERR_UNSUPPORTED;
            }
            context->exFormat = static_cast<u8>(value & 0x0F);
        } else if (context->headerSize > 4) {
            context->destCount |= static_cast<s32>(value << ((7 - context->headerSize) * 8));
        } else {
            context->destCount |= static_cast<s32>(value << ((4 - context->headerSize) * 8));
        }
        context->headerSize--;
        // The second word only follows if the size in the first one is 0.
        if (context->headerSize == 4 && context->destCount > 0) {
            context->headerSize = 0;
        }
        if (context->headerSize == 0 && context->forceDestCount > 0 &&
            context->forceDestCount < context->destCount) {
            context->destCount = context->forceDestCount;
        }
    }

    if (context->destCount < 0) {
        return CX_ERR_UNSUPPORTED; // no file is that large
    }

    while (context->destCount > 0) {
        if (src == end) {
            return context->destCount;
        }
        if (context->flagIndex == 0) {
            context->flags = *src++;
            context->flagIndex = 8;
            continue;
        }

        if ((context->flags & 0x80) == 0) {
            *context->destp++ = *src++;
            context->destCount--;
        } else if (context->lengthFlg > 0) {
            // A byte of the length. The low 4 bits of the last one belong to the distance.
            const s32 value = *src++;
            context->lengthFlg--;
            if (context->exFormat == 0) {
                context->length = value + (3 << 4);
                context->lengthFlg = 0;
            } else if (context->lengthFlg == 1) {
                context->length += value << 8;
            } else if (context->lengthFlg == 0) {
                context->length += value;
            } else if (value >> 4 == 1) {
                context->length = ((value & 0x0F) << 16) + ((0xFF + 0xF + 3) << 4);
            } else if (value >> 4 == 0) {
                context->length = ((value & 0x0F) << 8) + ((0xF + 2) << 4);
                context->lengthFlg = 1;
            } else {
                context->length = value + (1 << 4);
                context->lengthFlg = 0;
            }
            continue;
        } else {
            const s32 distance = ((context->length & 0x0F) << 8 | *src++) + 1;
            s32 count = context->length >> 4;
            context->length = 0;
            context->lengthFlg = 3;
            if (count > context->destCount) {
                if (context->forceDestCount == 0) {
                    return CX_ERR_DEST_OVERRUN;
                }
                count = context->destCount;
            }
            context->destCount -= count;
            for (; count > 0; count--) {
                *context->destp = *(context->destp - distance);
                context->destp++;
            }
        }
        context->flags = static_cast<u8>(context->flags << 1);
        context->flagIndex--;
    }

    // Blocks of the disc are filled up to 32 bytes; more is not a part of the stream.
    return context->forceDestCount == 0 && end - src > 32 ? CX_ERR_SRC_REMAINDER : 0;
}

void CXInitUncompContextLH(CXUncompContextLH* context, void* dest) {
    // A corrupt stream may not fill the trees, and zeros lead walkTree to their end.
    memset(context, 0, sizeof(*context));
    context->destp = static_cast<u8*>(dest);
    context->destCount = -1;
    context->forceDestCount = 0;
    context->nodep = context->huffTable9 + 1;
    context->tableSize9 = -1;
    context->tableSize12 = -1;
    context->tableIdx = 0;
    context->stream = 0;
    context->stream_len = 0;
    context->length = 0;
    context->offset_bits = -1;
    context->headerSize = 8;
}

// Uncompresses the next `len` bytes of the stream. Returns how many bytes of output are
// still missing, or a negative error.
s32 CXReadUncompLH(CXUncompContextLH* context, const void* data, u32 len) {
    BitReader reader = {static_cast<const u8*>(data), len, context->stream, context->stream_len};

    // Keeps the state for the next call. Blocks of the disc are filled up to 32 bytes; more than
    // that is not a part of the stream.
    auto suspend = [&]() -> s32 {
        context->stream = reader.buffer;
        context->stream_len = reader.count;
        if (context->destCount == 0 && context->forceDestCount == 0 && reader.remaining > 32) {
            return CX_ERR_SRC_REMAINDER;
        }
        return context->destCount;
    };

    while (context->headerSize != 0) {
        const s64 value = reader.read(32);
        if (value < 0) {
            return suspend();
        }
        // The bits came most significant first; the header is little-endian.
        const u8 bytes[4] = {static_cast<u8>(value >> 24), static_cast<u8>(value >> 16),
                             static_cast<u8>(value >> 8), static_cast<u8>(value)};
        const u32 word = readLE32(bytes);

        if (context->headerSize == 8) {
            if ((word & 0xF0) != 0x40) {
                return CX_ERR_UNSUPPORTED;
            }
            context->destCount = static_cast<s32>(word >> 8);
            context->headerSize = 0;
            if (context->destCount == 0) {
                // A second word holds sizes that do not fit in 24 bits.
                context->destCount = -1;
                context->headerSize = 4;
            }
        } else {
            context->destCount = static_cast<s32>(word);
            context->headerSize = 0;
        }

        if (context->headerSize == 0 && context->forceDestCount > 0 &&
            context->forceDestCount < context->destCount) {
            context->destCount = context->forceDestCount;
        }
    }

    if (context->destCount < 0) {
        return CX_ERR_UNSUPPORTED; // no file is that large
    }

    // Tree of the literals and lengths.
    if (context->tableSize9 < 0) {
        const s64 value = reader.read(16);
        if (value < 0) {
            return suspend();
        }
        const s32 words = static_cast<s32>(((value & 0xFF) << 8) | (value >> 8)) + 1;
        context->tableSize9 = words * 32 - 16;
        context->tableIdx = 1;
    }
    if (!readTable(reader, context->huffTable9, TABLE9_LEN, 9, context->tableIdx,
                   context->tableSize9)) {
        return suspend();
    }

    // Tree of the bit counts of the offsets.
    if (context->tableSize12 < 0) {
        const s64 value = reader.read(8);
        if (value < 0) {
            return suspend();
        }
        context->tableSize12 = (static_cast<s32>(value) + 1) * 32 - 8;
        context->tableIdx = 1;
    }
    if (!readTable(reader, context->huffTable12, TABLE12_LEN, 5, context->tableIdx,
                   context->tableSize12)) {
        return suspend();
    }

    // Retail checks the trees up front with CXiLHVerifyTable; walkTree checks each step.
    while (context->destCount > 0) {
        if (context->length == 0) {
            u32 node = static_cast<u32>(context->nodep - context->huffTable9);
            const WalkResult walk =
                walkTree(reader, context->huffTable9, TABLE9_LEN, 9, node, context->length);
            if (walk == WALK_BAD_TABLE) {
                return CX_ERR_BAD_TABLE;
            }
            if (walk == WALK_NEED_DATA) {
                context->nodep = context->huffTable9 + node;
                return suspend();
            }

            if (context->length < 0x100) {
                *context->destp++ = static_cast<u8>(context->length);
                context->destCount--;
                context->length = 0;
                context->nodep = context->huffTable9 + 1;
                continue;
            }
            context->nodep = context->huffTable12 + 1;
        }

        // A copy of earlier output.
        if (context->offset_bits < 0) {
            u32 node = static_cast<u32>(context->nodep - context->huffTable12);
            u16 bits;
            const WalkResult walk =
                walkTree(reader, context->huffTable12, TABLE12_LEN, 5, node, bits);
            if (walk == WALK_BAD_TABLE || (walk == WALK_LEAF && bits > 16)) {
                return CX_ERR_BAD_TABLE;
            }
            if (walk == WALK_NEED_DATA) {
                context->nodep = context->huffTable12 + node;
                return suspend();
            }
            context->offset_bits = static_cast<s8>(bits);
        }

        u32 offset = static_cast<u32>(context->offset_bits);
        if (context->offset_bits >= 2) {
            // The top bit is implied.
            const u32 lowBits = static_cast<u32>(context->offset_bits) - 1;
            const s64 value = reader.read(lowBits);
            if (value < 0) {
                return suspend();
            }
            offset = (1u << lowBits) | static_cast<u32>(value);
        }
        const u32 distance = offset + 1;

        s32 count = (context->length & 0xFF) + 3;
        if (context->destCount < count) {
            if (context->forceDestCount == 0) {
                return CX_ERR_DEST_OVERRUN;
            }
            count = context->destCount;
        }

        context->destCount -= count;
        // Byte by byte: the ranges overlap when the distance is short.
        for (; count > 0; count--) {
            *context->destp = *(context->destp - distance);
            context->destp++;
        }
        context->offset_bits = -1;
        context->length = 0;
        context->nodep = context->huffTable9 + 1;
    }

    return suspend();
}

} // extern "C"
