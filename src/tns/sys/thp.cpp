// THP (movies): the decoder of the pictures and of the sound (THP.h). Plain C++ for all targets, also those without
// Aurora, whose own decoder (AURORA_ENABLE_THP) must stay off: it has the same functions.

// First, as the SDK headers include it (and with it C++ headers) inside extern "C".
#include <types.h>

#include <THP.h>

#include "endian.hpp"

#include <tns/memory_writes.hpp>

#include <string.h>

using namespace tns;

namespace {

// Results of THPVideoDecode
enum {
    THP_OK = 0,
    THP_ERR_BAD_SYNTAX = 3,
    THP_ERR_PRECISION = 10,
    THP_ERR_UNKNOWN_MARKER = 11,
    THP_ERR_COMPONENTS = 12,
    THP_ERR_NO_TABLE = 15,
    THP_ERR_SAMPLING = 19,
    THP_ERR_NO_INPUT = 25,
    THP_ERR_NO_WORK = 26,
    THP_ERR_NO_OUTPUT = 27,
};

const u8 MARKER_START_OF_FRAME = 0xC0;
const u8 MARKER_HUFFMAN_TABLES = 0xC4;
const u8 MARKER_START_OF_IMAGE = 0xD8;
const u8 MARKER_START_OF_SCAN = 0xDA;
const u8 MARKER_QUANT_TABLES = 0xDB;
const u8 MARKER_RESTART_INTERVAL = 0xDD;
const u8 MARKER_APP0 = 0xE0;
const u8 MARKER_APP15 = 0xEF;
const u8 MARKER_COMMENT = 0xFE;

const int COMPONENT_NUM = 3; // Y, U, V

// Place in the block of each coefficient, in the order of the file
const u8 ZIGZAG[64] = {
    0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48,
    41, 34, 27, 20, 13, 6,  7,  14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23,
    30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63,
};

// cos(k * pi / 16) * sqrt(2), 1 for k = 0: the factors that the fast transform leaves out of its multiplications
const f64 DCT_SCALE[8] = {1.0,         1.387039845, 1.306562965, 1.175875602,
                          1.0,         0.785694958, 0.541196100, 0.275899379};

// ---- The bits of the picture ----

// Unlike in other JPEG files, no zero byte follows a byte 0xFF.
class BitReader {
public:
    explicit BitReader(const u8* data) : mData(data) {}

    // The next `count` bits, 1 to 16
    u32 peek(u32 count) {
        while (mCount < count) {
            mBits = mBits << 8 | *mData++;
            mCount += 8;
        }
        return static_cast<u32>(mBits >> (mCount - count)) & ((1u << count) - 1);
    }

    // Only after a peek of as many bits
    void drop(u32 count) { mCount -= count; }

    u32 read(u32 count) {
        const u32 value = peek(count);
        drop(count);
        return value;
    }

    void alignToByte() { mCount &= ~7u; }

private:
    const u8* mData;
    u64 mBits = 0;
    u32 mCount = 0; // how many of the low bits of mBits are not read yet
};

struct HuffmanTable {
    static const u32 FAST_BITS = 9;

    // For codes of up to FAST_BITS bits, by the next bits of the file: length << 8 | symbol, 0 for longer ones
    u16 fast[1 << FAST_BITS];
    u32 firstCode[17];
    u32 firstIndex[17];
    u32 count[17];
    u8 symbols[256];
    bool isValid;

    // counts: number of the codes of 1 to 16 bits. False if there cannot be so many.
    bool set(const u8* counts, const u8* values, u32 valueNum) {
        memset(fast, 0, sizeof(fast));
        memcpy(symbols, values, valueNum);
        u32 code = 0;
        u32 index = 0;
        for (u32 length = 1; length <= 16; length++) {
            code <<= 1;
            firstCode[length] = code;
            firstIndex[length] = index;
            count[length] = counts[length - 1];
            if (code + count[length] > 1u << length) {
                return false;
            }
            for (u32 i = 0; i < count[length]; i++, code++, index++) {
                if (length <= FAST_BITS) {
                    const u32 shift = FAST_BITS - length;
                    for (u32 rest = 0; rest < 1u << shift; rest++) {
                        fast[code << shift | rest] = static_cast<u16>(length << 8 | values[index]);
                    }
                }
            }
        }
        isValid = true;
        return true;
    }

    // -1 for a code that is not in the table
    int read(BitReader& bits) const {
        const u32 next = bits.peek(16);
        const u32 entry = fast[next >> (16 - FAST_BITS)];
        if (entry != 0) {
            bits.drop(entry >> 8);
            return entry & 0xFF;
        }
        for (u32 length = FAST_BITS + 1; length <= 16; length++) {
            const u32 offset = (next >> (16 - length)) - firstCode[length];
            if (offset < count[length]) {
                bits.drop(length);
                return symbols[firstIndex[length] + offset];
            }
        }
        return -1;
    }
};

// A number of `size` bits; those that start with a 0 are negative.
int readNumber(BitReader& bits, u32 size) {
    if (size == 0) {
        return 0;
    }
    const int value = static_cast<int>(bits.read(size));
    return value < 1 << (size - 1) ? value - (1 << size) + 1 : value;
}

// ---- The picture ----

struct Component {
    u8* tiles;
    u32 width;
    u32 height;
    const f32* quant;
    const HuffmanTable* dcTable;
    const HuffmanTable* acTable;
    int dc; // of the block before
};

struct Picture {
    f32 quant[4][64];
    bool hasQuant[4];
    HuffmanTable huffman[2][2]; // DC and AC, by number
    bool hasFrame; // the header with the size was there
    u32 width;
    u32 height;
    u8 quantNo[COMPONENT_NUM];
    u32 restartInterval;
    Component components[COMPONENT_NUM];
};

// One step of the inverse cosine transform (Arai, Agui, Nakajima), on eight numbers that are `Step` apart
template <int Step>
void transform(f32* v) {
    const f32 even0 = v[0] + v[4 * Step];
    const f32 even1 = v[0] - v[4 * Step];
    const f32 even3 = v[2 * Step] + v[6 * Step];
    const f32 even2 = (v[2 * Step] - v[6 * Step]) * 1.414213562f - even3;
    const f32 a0 = even0 + even3;
    const f32 a3 = even0 - even3;
    const f32 a1 = even1 + even2;
    const f32 a2 = even1 - even2;

    const f32 z13 = v[5 * Step] + v[3 * Step];
    const f32 z10 = v[5 * Step] - v[3 * Step];
    const f32 z11 = v[1 * Step] + v[7 * Step];
    const f32 z12 = v[1 * Step] - v[7 * Step];
    const f32 z5 = (z10 + z12) * 1.847759065f;
    const f32 b7 = z11 + z13;
    const f32 b6 = z5 - z10 * 2.613125930f - b7;
    const f32 b5 = (z11 - z13) * 1.414213562f - b6;
    const f32 b4 = z5 - z12 * 1.082392200f - b5;

    v[0 * Step] = a0 + b7;
    v[7 * Step] = a0 - b7;
    v[1 * Step] = a1 + b6;
    v[6 * Step] = a1 - b6;
    v[2 * Step] = a2 + b5;
    v[5 * Step] = a2 - b5;
    v[3 * Step] = a3 + b4;
    v[4 * Step] = a3 - b4;
}

// Reads a block of 8x8 pixels and writes it to the texture: I8, in tiles of 8x4.
bool decodeBlock(BitReader& bits, Component& component, u32 x, u32 y) {
    const int dcSize = component.dcTable->read(bits);
    if (dcSize < 0 || dcSize > 11) {
        return false;
    }
    component.dc += readNumber(bits, dcSize);

    f32 block[64];
    const f32 dc = static_cast<f32>(component.dc) * component.quant[0];
    int last = 0;
    for (int i = 1; i < 64; i++) {
        const int symbol = component.acTable->read(bits);
        if (symbol < 0) {
            return false;
        }
        const u32 size = symbol & 15;
        if (size > 10) {
            return false;
        }
        const int skip = symbol >> 4;
        if (size == 0) {
            if (skip != 15) {
                break; // the others are 0
            }
            i += 15;
            continue;
        }
        i += skip;
        if (i > 63) {
            return false;
        }
        if (last == 0) {
            memset(block, 0, sizeof(block));
        }
        last = i;
        block[ZIGZAG[i]] = static_cast<f32>(readNumber(bits, size)) * component.quant[ZIGZAG[i]];
    }

    if (last == 0) {
        // One colour
        for (f32& value : block) {
            value = dc;
        }
    } else {
        block[0] = dc;
        for (int row = 0; row < 8; row++) {
            transform<1>(&block[row * 8]);
        }
        for (int column = 0; column < 8; column++) {
            transform<8>(&block[column]);
        }
    }

    // The last blocks of a height that is no multiple of 16 lie below the picture.
    const u32 rows = y < component.height ? component.height - y : 0;
    const u32 columns = x < component.width ? component.width - x : 0;
    const u32 tilesPerRow = component.width / 8;
    if (x / 8 >= tilesPerRow) {
        return true;
    }
    for (u32 row = 0; row < 8 && row < rows; row++) {
        u8* out = component.tiles + ((y + row) / 4 * tilesPerRow + x / 8) * 32 + (y + row) % 4 * 8;
        for (u32 column = 0; column < 8 && column < columns; column++) {
            // The Wii cuts the fraction off.
            const f32 value = (block[row * 8 + column] + 1024.0f) * 0.125f;
            out[column] = value <= 0.0f ? 0 : value >= 255.0f ? 255 : static_cast<u8>(value);
        }
    }
    return true;
}

s32 decodeScan(const u8* data, Picture& picture) {
    BitReader bits(data);
    u32 restart = 0;
    for (u32 y = 0; y < picture.height; y += 16) {
        for (u32 x = 0; x < picture.width; x += 16) {
            if (picture.restartInterval != 0 && restart++ == picture.restartInterval) {
                // Here, too, the marker of other JPEG files is missing.
                restart = 1;
                bits.alignToByte();
                for (Component& component : picture.components) {
                    component.dc = 0;
                }
            }
            Component* c = picture.components;
            if (!decodeBlock(bits, c[0], x, y) || !decodeBlock(bits, c[0], x + 8, y) ||
                !decodeBlock(bits, c[0], x, y + 8) || !decodeBlock(bits, c[0], x + 8, y + 8) ||
                !decodeBlock(bits, c[1], x / 2, y / 2) || !decodeBlock(bits, c[2], x / 2, y / 2)) {
                return THP_ERR_BAD_SYNTAX;
            }
        }
    }
    return THP_OK;
}

// ---- The segments before the picture. `size` is that of the data. ----

s32 readQuantTables(const u8* p, u32 size, Picture& picture) {
    for (; size >= 65; p += 65, size -= 65) {
        const u8 no = p[0]; // the upper half is 0 for bytes
        if (no >= 4) {
            return THP_ERR_BAD_SYNTAX;
        }
        for (int i = 0; i < 64; i++) {
            const int place = ZIGZAG[i];
            picture.quant[no][place] = static_cast<f32>(p[1 + i] * DCT_SCALE[place / 8] * DCT_SCALE[place % 8]);
        }
        picture.hasQuant[no] = true;
    }
    return size == 0 ? THP_OK : THP_ERR_BAD_SYNTAX;
}

s32 readHuffmanTables(const u8* p, u32 size, Picture& picture) {
    while (size >= 17) {
        const u8 kind = p[0] >> 4;
        const u8 no = p[0] & 15;
        u32 valueNum = 0;
        for (int i = 1; i <= 16; i++) {
            valueNum += p[i];
        }
        if (kind > 1 || no > 1 || valueNum > 256 || 17 + valueNum > size ||
            !picture.huffman[kind][no].set(p + 1, p + 17, valueNum)) {
            return THP_ERR_BAD_SYNTAX;
        }
        p += 17 + valueNum;
        size -= 17 + valueNum;
    }
    return size == 0 ? THP_OK : THP_ERR_BAD_SYNTAX;
}

s32 readFrameHeader(const u8* p, u32 size, Picture& picture) {
    if (size < 6) {
        return THP_ERR_BAD_SYNTAX;
    }
    if (p[0] != 8) {
        return THP_ERR_PRECISION;
    }
    picture.height = readBE16(p + 1);
    picture.width = readBE16(p + 3);
    // The textures have whole tiles of 8x4 pixels, those of U and V too. All movies of the game fit.
    if (picture.width == 0 || picture.height == 0 || picture.width % 16 != 0 || picture.height % 8 != 0) {
        return THP_ERR_BAD_SYNTAX;
    }
    if (p[5] != COMPONENT_NUM) {
        return THP_ERR_COMPONENTS;
    }
    if (size < 6 + 3 * COMPONENT_NUM) {
        return THP_ERR_BAD_SYNTAX;
    }
    for (int i = 0; i < COMPONENT_NUM; i++) {
        const u8* component = p + 6 + i * 3; // number, blocks in each direction, table
        if (component[1] != (i == 0 ? 0x22 : 0x11)) {
            return THP_ERR_SAMPLING;
        }
        picture.quantNo[i] = component[2];
    }
    picture.hasFrame = true;
    return THP_OK;
}

s32 readScanHeader(const u8* p, u32 size, Picture& picture) {
    if (!picture.hasFrame || size < 1 + 2 * COMPONENT_NUM + 3) {
        return THP_ERR_BAD_SYNTAX;
    }
    if (p[0] != COMPONENT_NUM) {
        return THP_ERR_COMPONENTS;
    }
    for (int i = 0; i < COMPONENT_NUM; i++) {
        const u8 tables = p[2 + i * 2];
        const u8 dc = tables >> 4;
        const u8 ac = tables & 15;
        const u8 quant = picture.quantNo[i];
        if (dc > 1 || ac > 1 || quant >= 4 || !picture.huffman[0][dc].isValid || !picture.huffman[1][ac].isValid ||
            !picture.hasQuant[quant]) {
            return THP_ERR_NO_TABLE;
        }
        Component& component = picture.components[i];
        component.width = i == 0 ? picture.width : picture.width / 2;
        component.height = i == 0 ? picture.height : picture.height / 2;
        component.quant = picture.quant[quant];
        component.dcTable = &picture.huffman[0][dc];
        component.acTable = &picture.huffman[1][ac];
        component.dc = 0;
    }
    // All coefficients at once and with all their bits, as in every baseline picture
    const u8* selection = p + 1 + 2 * COMPONENT_NUM;
    if (selection[0] != 0 || selection[1] != 63 || selection[2] != 0) {
        return THP_ERR_BAD_SYNTAX;
    }
    return THP_OK;
}

// Finds the size and the tables. `p` gets the start of the picture.
s32 readSegments(const u8*& p, Picture& picture) {
    for (;;) {
        if (*p++ != 0xFF) {
            return THP_ERR_BAD_SYNTAX;
        }
        while (*p == 0xFF) {
            p++;
        }
        const u8 marker = *p++;
        if (marker == MARKER_START_OF_IMAGE) {
            continue;
        }

        const u32 length = readBE16(p);
        if (length < 2) {
            return THP_ERR_BAD_SYNTAX;
        }
        const u8* data = p + 2;
        const u32 size = length - 2;
        s32 result = THP_OK;
        switch (marker) {
        case MARKER_QUANT_TABLES: result = readQuantTables(data, size, picture); break;
        case MARKER_HUFFMAN_TABLES: result = readHuffmanTables(data, size, picture); break;
        case MARKER_START_OF_FRAME: result = readFrameHeader(data, size, picture); break;
        case MARKER_RESTART_INTERVAL:
            if (size < 2) {
                return THP_ERR_BAD_SYNTAX;
            }
            picture.restartInterval = readBE16(data);
            break;
        case MARKER_START_OF_SCAN: result = readScanHeader(data, size, picture); break;
        default:
            if ((marker < MARKER_APP0 || marker > MARKER_APP15) && marker != MARKER_COMMENT) {
                return THP_ERR_UNKNOWN_MARKER;
            }
            break;
        }
        p += length;
        if (result != THP_OK || marker == MARKER_START_OF_SCAN) {
            return result;
        }
    }
}

// ---- The sound ----

// The nibbles of one channel, in groups of 8 bytes: one with the filter and the scale, then 14 samples
class AdpcmReader {
public:
    // coefs: 8 pairs, history: the last two samples before this frame
    AdpcmReader(const u8* data, const u8* coefs, const u8* history)
        : mData(data), mCoefs(coefs), mLast(be_load<s16>(history)), mLast2(be_load<s16>(history + 2)) {}

    s16 next() {
        if (mIndex == 0) {
            mFilter = *mData >> 4 & 7;
            mScale = *mData & 15;
            mData++;
        }
        const int nibble = mIndex % 2 == 0 ? *mData >> 4 : *mData++ & 15;
        mIndex = (mIndex + 1) % 14;

        const s32 coef1 = be_load<s16>(mCoefs + mFilter * 4);
        const s32 coef2 = be_load<s16>(mCoefs + mFilter * 4 + 2);
        const s64 sum = static_cast<s64>(coef1) * mLast + static_cast<s64>(coef2) * mLast2 +
                        static_cast<s64>(nibble >= 8 ? nibble - 16 : nibble) * (1 << mScale) * 2048;
        const s64 sample = (sum + 1024) >> 11;
        mLast2 = mLast;
        mLast = static_cast<s16>(sample > 32767 ? 32767 : sample < -32768 ? -32768 : sample);
        return mLast;
    }

private:
    const u8* mData;
    const u8* mCoefs;
    int mIndex = 0;
    int mFilter = 0;
    int mScale = 0;
    s16 mLast;
    s16 mLast2;
};

} // namespace

extern "C" {

BOOL THPInit(void) { return TRUE; }

// A frame is a JPEG picture. The textures are I8, U and V at half the width and height.
s32 THPVideoDecode(u8* file, u8* tileY, u8* tileU, u8* tileV, u8* work) {
    if (file == nullptr) {
        return THP_ERR_NO_INPUT;
    }
    if (tileY == nullptr || tileU == nullptr || tileV == nullptr) {
        return THP_ERR_NO_OUTPUT;
    }
    if (work == nullptr) {
        return THP_ERR_NO_WORK;
    }

    // 11 KB, and the work memory has only 4 KB
    Picture picture;
    memset(&picture, 0, sizeof(picture));
    const u8* p = file;
    s32 result = readSegments(p, picture);
    if (result != THP_OK) {
        return result;
    }

    const u32 size = picture.width * picture.height;
    picture.components[0].tiles = tileY;
    picture.components[1].tiles = tileU;
    picture.components[2].tiles = tileV;
    result = decodeScan(p, picture);
    // Or a movie shows its first picture for seconds. Also for a broken picture, of which a part was written.
    noteMemoryWrite(tileY, size);
    noteMemoryWrite(tileU, size / 4);
    noteMemoryWrite(tileV, size / 4);
    return result;
}

// Returns the number of samples for each of the two channels. In the output the right channel comes first, as the audio
// interface of the console wants it.
// Frame: distance of the second channel or 0 for mono, number of samples, 8 pairs of coefficients for each channel,
// the last two samples of each channel, data.
u32 THPAudioDecode(s16* audioBuffer, u8* audioFrame, s32 flag) {
    if (audioBuffer == nullptr || audioFrame == nullptr) {
        return 0;
    }
    const u32 secondChannel = readBE32(audioFrame);
    const u32 samples = readBE32(audioFrame + 4);
    // Both are signed in the format.
    if (samples == 0 || samples > 0x7FFFFFFF || secondChannel > 0x7FFFFFFF) {
        return 0;
    }

    const bool isPlanar = (flag & 1) != 0; // all samples of one channel, then the other
    const bool isMixed = (flag & 2) != 0;  // both channels get the sum
    const u32 step = isPlanar ? 1 : 2;
    s16* outRight = audioBuffer;
    s16* outLeft = isPlanar ? audioBuffer + samples : audioBuffer + 1;

    const u8* data = audioFrame + 0x50;
    AdpcmReader left(data, audioFrame + 0x08, audioFrame + 0x48);
    AdpcmReader right(data + secondChannel, audioFrame + 0x28, audioFrame + 0x4C);
    for (u32 i = 0; i < samples; i++) {
        s32 l = left.next();
        s32 r = secondChannel != 0 ? right.next() : l;
        if (isMixed) {
            const s64 mix = (static_cast<s64>(l + r) * 23170 + 16384) >> 15; // by the square root of 1/2
            l = r = static_cast<s32>(mix > 32767 ? 32767 : mix < -32768 ? -32768 : mix);
        }
        outLeft[i * step] = static_cast<s16>(l);
        outRight[i * step] = static_cast<s16>(r);
    }
    return samples;
}

} // extern "C"
