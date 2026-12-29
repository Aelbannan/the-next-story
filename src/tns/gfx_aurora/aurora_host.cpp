// See aurora_host.hpp. This file only sees Aurora's headers.

#include "aurora_host.hpp"
#include "../audio/audio_output.hpp"
#include "aurora_abi.hpp"
#include "input_aurora.hpp"
#include "screenshot.hpp"

#include <aurora/aurora.h>
#include <aurora/event.h>
#include <dolphin/gx.h>
#include <dolphin/vi.h>
#include <revolution/kpad.h>
#include <revolution/wpad.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>

TNS_CHECK_SHARED_ABI();
static_assert(sizeof(GXTexObj) == 64 && sizeof(GXTlutObj) == 40 && sizeof(KPADStatus) == 132);

namespace tns {
namespace aurora_host {
namespace {

uint64_t hashBytes(const void* data, size_t size) {
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    uint64_t hash = 0xCBF29CE484222325;
    for (size_t i = 0; i < size; i++) {
        hash = (hash ^ bytes[i]) * 0x100000001B3;
    }
    return hash ^ hash >> 32;
}

struct TextureSlot {
    uint64_t version;
    uint32_t key[kTextureKeySize];
    GXTexObj obj;
};

struct TlutSlot {
    const void* data;
    uint64_t contentHash;
    uint32_t format;
    uint16_t entries;
    GXTlutObj obj;
};

// Direct-mapped: a collision only costs a new object
TextureSlot s_textures[4096];
TlutSlot s_tluts[256];

uint32_t s_frame = 0; // finished frames, only for the display thread

} // namespace

// ---------------------------------------------------------------------------
// Frames
// ---------------------------------------------------------------------------

bool pollEvents() {
    bool open = true;
    for (const AuroraEvent* event = aurora_update(); event != nullptr && event->type != AURORA_NONE;
         event++) {
        if (event->type == AURORA_EXIT) {
            open = false;
        }
    }
    return open;
}

bool beginFrame() { return aurora_begin_frame(); }

void endFrame() {
    aurora_end_frame();
    s_frame++;
    screenshot::update();
}

void shutdownAndExit(int code) {
    audio::shutdown(); // before SDL_Quit takes the device away
    aurora_shutdown();
    std::fflush(stdout);
    std::fflush(stderr);
    // Without static destructors: other threads of the game still run
    std::_Exit(code);
}

void configureVideo(const void* renderMode) {
    VIConfigure(static_cast<const GXRenderModeObj*>(renderMode));
}

// ---------------------------------------------------------------------------
// Graphics FIFO
// ---------------------------------------------------------------------------

void initGraphics() { GXInit(nullptr, 0); }

void drawDone() { GXDrawDone(); }

void write8(uint8_t value) { GXCmd1u8(value); }
void write16(uint16_t value) { GXCmd1u16(value); }
void write32(uint32_t value) { GXCmd1u32(value); }

// Like GXBegin, but without the bookkeeping for GXEnd, which the game rarely
// calls. The draw is published with the next display list, copy or GXDrawDone.
void beginDraw(uint8_t opcode, uint16_t vertexCount) {
    GXFlush();
    GXCmd1u8(opcode);
    GXCmd1u16(vertexCount);
}

void copyDisplay(void* xfb, bool clear) {
    screenshot::capture(s_frame);
    GXCopyDisp(xfb, clear ? GX_TRUE : GX_FALSE);
}

uint32_t getNumXfbLines(uint16_t efbHeight, float scaleY) {
    return GXGetNumXfbLines(efbHeight, scaleY);
}

void drawSphere(uint8_t stacks, uint8_t sectors) { GXDrawSphere(stacks, sectors); }

void setArray(uint32_t attr, const void* data, uint32_t size, uint8_t stride, bool littleEndian) {
    GXSetArray(static_cast<GXAttr>(attr), data, size, stride, littleEndian);
}

// ---------------------------------------------------------------------------
// Textures
// ---------------------------------------------------------------------------

void loadTexture(const uint32_t (&key)[kTextureKeySize], uint64_t version, const Texture& texture,
                 uint32_t map) {
    TextureSlot& slot = s_textures[hashBytes(key, sizeof(key)) % std::size(s_textures)];

    // No key is all zeros, as an unused slot is: it contains the address
    if (slot.version != version || std::memcmp(slot.key, key, sizeof(key)) != 0) {
        const auto wrapS = static_cast<GXTexWrapMode>(texture.wrapS);
        const auto wrapT = static_cast<GXTexWrapMode>(texture.wrapT);
        const GXBool mipmap = texture.mipmap ? GX_TRUE : GX_FALSE;

        if (texture.format >= GX_TF_C4 && texture.format <= GX_TF_C14X2) {
            GXInitTexObjCI(&slot.obj, texture.image, texture.width, texture.height,
                           static_cast<GXCITexFmt>(texture.format), wrapS, wrapT, mipmap,
                           texture.tlut);
        } else {
            GXInitTexObj(&slot.obj, texture.image, texture.width, texture.height,
                         static_cast<GXTexFmt>(texture.format), wrapS, wrapT, mipmap);
        }
        GXInitTexObjLOD(&slot.obj, static_cast<GXTexFilter>(texture.minFilter),
                        static_cast<GXTexFilter>(texture.magFilter), texture.minLod, texture.maxLod,
                        texture.lodBias, texture.biasClamp, texture.edgeLod,
                        static_cast<GXAnisotropy>(texture.anisotropy));

        std::memcpy(slot.key, key, sizeof(key));
        slot.version = version;
    }
    GXLoadTexObj(&slot.obj, static_cast<GXTexMapID>(map));
}

// GXLoadTlut reads the palette from memory each time, so a changed palette needs
// no invalidation.
void loadTlut(const void* data, uint32_t format, uint16_t entries, uint32_t index) {
    const uint64_t contentHash = hashBytes(data, entries * sizeof(uint16_t));
    TlutSlot& slot = s_tluts[(contentHash ^ hashBytes(&data, sizeof(data))) % std::size(s_tluts)];

    if (slot.data != data || slot.contentHash != contentHash || slot.format != format ||
        slot.entries != entries) {
        GXInitTlutObj(&slot.obj, data, static_cast<GXTlutFmt>(format), entries);
        slot.data = data;
        slot.contentHash = contentHash;
        slot.format = format;
        slot.entries = entries;
    }
    GXLoadTlut(&slot.obj, index);
}

// ---------------------------------------------------------------------------
// Wii Remotes
// ---------------------------------------------------------------------------

void initPads() {
    KPADInit();
    input_aurora::init();
}

bool isPadConnected(int32_t chan) {
    // The game calls Aurora's KPADInit itself, before it first reads a controller
    input_aurora::init();
    return WPADProbe(chan, nullptr) == WPAD_ERR_NONE;
}

int32_t readPad(int32_t chan, void* samples, size_t stride, int32_t count) {
    KPADStatus read[16];
    const int32_t wanted = std::min<int32_t>(count, std::size(read));
    const int32_t got = KPADRead(chan, read, wanted);

    for (int32_t i = 0; i < got; i++) {
        uint8_t* sample = static_cast<uint8_t*>(samples) + i * stride;
        std::memset(sample, 0, stride);
        std::memcpy(sample, &read[i], sizeof(read[i]));
    }
    return got;
}

} // namespace aurora_host
} // namespace tns
