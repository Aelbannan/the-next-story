// THP (movies), without a picture or sound: every frame decodes to black and silence of the right
// size, so that a movie runs for its time. Aurora has a real decoder with the same functions
// (AURORA_ENABLE_THP); leave this file out of a build that uses it, but report the textures it
// writes with tns::noteMemoryWrite, or a movie shows its first picture for seconds.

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
    THP_ERR_NO_INPUT = 25,
    THP_ERR_NO_WORK = 26,
    THP_ERR_NO_OUTPUT = 27,
};

const u8 MARKER_START_OF_FRAME = 0xC0;
const u8 MARKER_START_OF_IMAGE = 0xD8;
const u8 MARKER_START_OF_SCAN = 0xDA;

} // namespace

extern "C" {

BOOL THPInit(void) { return TRUE; }

// A frame is a JPEG picture. Its header tells the size of the textures: I8, U and V at half the
// width and height.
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

    const u8* p = file;
    while (*p++ == 0xFF) {
        while (*p == 0xFF) {
            p++;
        }
        const u8 marker = *p++;
        if (marker == MARKER_START_OF_IMAGE) {
            continue;
        }
        if (marker == MARKER_START_OF_SCAN) {
            break; // the picture, before its size
        }
        if (marker == MARKER_START_OF_FRAME) {
            // Length of the segment, bits of a sample, height, width
            const size_t size = static_cast<size_t>(readBE16(p + 3)) * readBE16(p + 5);
            memset(tileY, 16, size);
            memset(tileU, 128, size / 4);
            memset(tileV, 128, size / 4);
            noteMemoryWrite(tileY, size);
            noteMemoryWrite(tileU, size / 4);
            noteMemoryWrite(tileV, size / 4);
            return THP_OK;
        }
        const u16 length = readBE16(p);
        if (length < 2) {
            break;
        }
        p += length;
    }
    return THP_ERR_BAD_SYNTAX;
}

// Returns the number of samples for each of the two channels. The layout of the output, which
// depends on `flag`, does not matter for silence.
u32 THPAudioDecode(s16* audioBuffer, u8* audioFrame, s32) {
    if (audioBuffer == nullptr || audioFrame == nullptr) {
        return 0;
    }
    const u32 samples = readBE32(audioFrame + 4);
    memset(audioBuffer, 0, static_cast<size_t>(samples) * 2 * sizeof(s16));
    return samples;
}

} // extern "C"
