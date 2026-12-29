// TPL (texture palettes).
//
// Retail TPLBind turns the 4-byte file offsets into pointers in place, which cannot
// work with 8-byte pointers. Here the file stays untouched: descriptors are decoded
// into a side table keyed by the address of the palette, and TPLGet hands out host
// structures from there.

// First, as the SDK headers include it (and with it C++ headers) inside extern "C".
#include <types.h>

#include <revolution/OS.h>
#include <revolution/TPL.h>

#include "endian.hpp"
#include "host_alloc.hpp"

#include <deque>
#include <functional>
#include <mutex>
#include <string.h>
#include <unordered_map>

using namespace tns;

namespace {

const u32 TPL_VERSION = 0x0020AF30;
const u32 FILE_DESCRIPTOR_SIZE = 8;

struct Slot {
    TPLDescriptor descriptor;
    TPLHeader texture;
    TPLClutHeader clut;
};

// A deque that only grows: descriptors that were handed out keep their address.
using Slots = std::deque<Slot, HostAllocator<Slot>>;
using Palettes =
    std::unordered_map<const void*, Slots, std::hash<const void*>, std::equal_to<const void*>,
                       HostAllocator<std::pair<const void* const, Slots>>>;

std::mutex sMutex;

// sMutex must be held.
Palettes& getPalettes() {
    static NeverDestroyed<Palettes> sPalettes;
    return sPalettes.get();
}

// Decodes one descriptor. This happens on every TPLGet, not only on TPLBind:
// nothing tells us when a palette is freed, so an earlier result for this address may
// belong to another file. It also serves callers that skip TPLBind because the raw
// file bytes look like a bound pointer to them (nw4hbm::lyt).
TPLDescriptor* decode(TPLPalette* pal, u32 id) {
    u8* base = reinterpret_cast<u8*>(pal);
    const u8* desc = base + readBE32(base + 8) + id * FILE_DESCRIPTOR_SIZE;
    const u32 textureOffset = readBE32(desc);
    const u32 clutOffset = readBE32(desc + 4);

    std::lock_guard<std::mutex> lock(sMutex);
    Slots& slots = getPalettes()[pal];
    if (slots.size() <= id) {
        slots.resize(id + 1);
    }

    Slot& slot = slots[id];
    Slot decoded;
    memset(&decoded, 0, sizeof(decoded)); // the padding too, for memcmp

    if (textureOffset != 0) {
        const u8* p = base + textureOffset;
        TPLHeader& h = decoded.texture;
        h.height = readBE16(p + 0x0);
        h.width = readBE16(p + 0x2);
        h.format = readBE32(p + 0x4);
        h.data = reinterpret_cast<char*>(base + readBE32(p + 0x8));
        h.wrapS = static_cast<GXTexWrapMode>(readBE32(p + 0xC));
        h.wrapT = static_cast<GXTexWrapMode>(readBE32(p + 0x10));
        h.minFilter = static_cast<GXTexFilter>(readBE32(p + 0x14));
        h.magFilter = static_cast<GXTexFilter>(readBE32(p + 0x18));
        h.LODBias = readBEF32(p + 0x1C);
        h.edgeLODEnable = p[0x20];
        h.minLOD = p[0x21];
        h.maxLOD = p[0x22];
        h.unpacked = TRUE;
        decoded.descriptor.textureHeader = &slot.texture;
    }

    if (clutOffset != 0) {
        const u8* p = base + clutOffset;
        TPLClutHeader& h = decoded.clut;
        h.numEntries = readBE16(p + 0x0);
        h.unpacked = TRUE;
        h.format = static_cast<GXTlutFmt>(readBE32(p + 0x4));
        h.data = reinterpret_cast<char*>(base + readBE32(p + 0x8));
        decoded.descriptor.CLUTHeader = &slot.clut;
    }

    // Another thread may be reading what it got for the same texture, so leave that alone.
    if (memcmp(&slot, &decoded, sizeof(slot)) != 0) {
        memcpy(&slot, &decoded, sizeof(slot));
    }
    return &slot.descriptor;
}

bool isValid(const TPLPalette* pal) {
    const u8* base = reinterpret_cast<const u8*>(pal);
    return readBE32(base) == TPL_VERSION && readBE32(base + 4) != 0;
}

// Stands in for the textures of an invalid palette, since callers never check for null.
TPLDescriptor* emptyDescriptor() {
    static TPLHeader sTexture = {};
    static TPLDescriptor sDescriptor = {&sTexture, nullptr};
    return &sDescriptor;
}

} // namespace

extern "C" {

void TPLBind(TPLPalette* pal) {
    if (!isValid(pal)) {
        OSReport("TPLBind: invalid version number for texture palette (0x%08x)\n",
                 readBE32(pal));
    }
    // Nothing else to do: TPLGet decodes the descriptor it is asked for.
}

TPLDescriptor* TPLGet(TPLPalette* pal, u32 id) {
    if (!isValid(pal)) {
        OSReport("TPLGet: %p is not a texture palette\n", static_cast<void*>(pal));
        return emptyDescriptor();
    }
    return decode(pal, id % readBE32(reinterpret_cast<const u8*>(pal) + 4));
}

void TPLGetGXTexObjFromPalette(TPLPalette* pal, GXTexObj* to, u32 id) {
    const TPLHeader* h = TPLGet(pal, id)->textureHeader;
    if (h == nullptr) {
        h = emptyDescriptor()->textureHeader;
    }

    GXInitTexObj(to, h->data, h->width, h->height, static_cast<GXTexFmt>(h->format), h->wrapS,
                 h->wrapT, h->minLOD != h->maxLOD ? GX_TRUE : GX_FALSE);
    GXInitTexObjLOD(to, h->minFilter, h->magFilter, h->minLOD, h->maxLOD, h->LODBias, GX_FALSE,
                    h->edgeLODEnable, GX_ANISO_1);
}

} // extern "C"
