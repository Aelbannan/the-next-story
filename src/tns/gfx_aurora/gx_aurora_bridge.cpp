// The GX functions that the game cannot take from Aurora directly; GXHost.h lists
// them and why. The render modes, GXInitFogAdjTable, the texture objects and the
// commands that the game waits for are in src/tns/gfx_common.

#include "../gfx_common/gx_fifo.hpp"
#include "../gfx_common/gx_tex_obj.hpp"
#include "aurora_host.hpp"
#include "vi_aurora.hpp"

#include <atn/Camera.h>
#include <atn/GraphicsDevice.h>
#include <atn/PictureEffects.h>
#include <atn/VertexArray.h>
#include <revolution/VI.h>

#include <tns/arena.hpp>
#include <tns/blocking_draws.hpp>
#include <tns/memory_writes.hpp>

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace host = tns::aurora_host;

void tns::setDrawsBlocking(bool blocking) { host::setDrawsBlocking(blocking); }

namespace {

// Aurora uploads a whole vertex array each time it is set, into 8 MB a frame.
constexpr u32 kMaxVertexArraySize = 256 * 1024;

// Memory that can be read from data on.
u32 getReadableSize(const void* data) {
    namespace arena = tns::arena;
    const uintptr_t address = reinterpret_cast<uintptr_t>(data);

    if (arena::contains(data)) {
        const uintptr_t offset = address - reinterpret_cast<uintptr_t>(arena::base());
        const uintptr_t end = offset < arena::MEM1_SIZE ? arena::MEM1_SIZE : arena::TOTAL_SIZE;
        return static_cast<u32>(end - offset);
    }

    // A static array of unknown size. The rest of its page is always mapped.
    constexpr uintptr_t kPageSize = 4096;
    return static_cast<u32>(kPageSize - address % kPageSize);
}

bool isTextureFormat(u32 format) {
    switch (format) {
    case GX_TF_I4:
    case GX_TF_I8:
    case GX_TF_IA4:
    case GX_TF_IA8:
    case GX_TF_RGB565:
    case GX_TF_RGB5A3:
    case GX_TF_RGBA8:
    case GX_TF_C4:
    case GX_TF_C8:
    case GX_TF_C14X2:
    case GX_TF_CMPR:
    case GX_TF_Z8:
    case GX_TF_Z16:
    case GX_TF_Z24X8:
        return true;
    default:
        return false;
    }
}

u32 getImageSize(const tns::gx::TexObjData& data) {
    const bool mipmap = (data.flags & tns::gx::kTexObjMipmap) != 0;
    const u8 levels = static_cast<u8>(data.maxLod / 16 + 1);
    return GXGetTexBufferSize(data.width, data.height, data.format, mipmap, levels);
}

// How often the game said that textures may have changed
u32 s_invalidations = 0;

// Changes when the image may have.
u64 getImageVersion(const tns::gx::TexObjData& data) {
    // The game invalidates about ten times a frame. In case a write goes unnoticed (see
    // memory_writes.hpp), each image is checked every few seconds all the same, not all in
    // the same frame.
    constexpr u32 kInvalidationsPerCheck = 1024;

    const void* image = tns::gx::unpackPointer(data.image);
    if (!tns::arena::contains(image)) {
        return s_invalidations;
    }
    const u32 offset = static_cast<u32>(reinterpret_cast<uintptr_t>(image) / 32);
    return tns::getMemoryVersion(image, getImageSize(data)) +
           (static_cast<u64>(s_invalidations) + offset % kInvalidationsPerCheck) / kInvalidationsPerCheck;
}

// The game also draws textures whose file it could not load. Their objects were never
// initialized: a Wii shows garbage, but Aurora reads the memory and ends the process.
bool isUsableTexture(const tns::gx::TexObjData& data) {
    constexpr u16 kMaxTextureSize = 1024; // the limit of the hardware

    const void* image = tns::gx::unpackPointer(data.image);
    if (image == nullptr || !isTextureFormat(data.format) || data.width == 0 ||
        data.width > kMaxTextureSize || data.height == 0 || data.height > kMaxTextureSize) {
        return false;
    }
    // The size of images outside of the arenas is unknown
    return !tns::arena::contains(image) ||
           getImageSize(data) <= getReadableSize(image);
}

// Transparent black
tns::gx::TexObjData getBlankTexture() {
    ALIGN(32) static u8 s_image[4 * 4 * 4] = {};
    GXTexObj obj;
    GXInitTexObj(&obj, s_image, 4, 4, GX_TF_RGBA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    return tns::gx::readTexObj(&obj);
}

} // namespace

extern "C" {

// ---------------------------------------------------------------------------
// FIFO
// ---------------------------------------------------------------------------

void tnsGXWrite8(u8 value) { host::write8(value); }
void tnsGXWrite16(u16 value) { host::write16(value); }
void tnsGXWrite32(u32 value) { host::write32(value); }

void GXBegin(GXPrimitive prim, GXVtxFmt fmt, u16 verts) {
    host::beginDraw(static_cast<u8>(prim | fmt), verts);
}

// Aurora manages its FIFO itself. What the game sees of it is in gfx_common/gx_fifo.cpp.
GXFifoObj* GXInit(void* base, u32 size) {
    host::initGraphics();
    return tns::gx::initFifo(base, size);
}

void GXAbortFrame(void) {
    tns::gx::abortCommands();
}

void GXResetWriteGatherPipe(void) {}

// The callback of the game may only run when the GPU gets there: it can be stopped
// at a breakpoint. The game does not touch what it has drawn before that, but
// Aurora has to be done with it as well.
void GXSetDrawDone(void) {
    host::drawDone();
    tns::gx::writeCommand(tns::gx::Command::DrawDone);
}

void GXDrawDone(void) {
    GXSetDrawDone();
    tns::gx::awaitGpu();
}

// ---------------------------------------------------------------------------
// Vertex arrays
// ---------------------------------------------------------------------------

// The Wii does not know the size of an array. Until the callers tell it, this is
// an upper bound: what an index can reach, but only readable memory.
void GXSetArray(GXAttr attr, const void* base, u8 stride) {
    // The game computes the matrices at run time. Vertex data comes from files, which
    // are big-endian.
    const bool isMatrixArray = attr >= GX_POS_MTX_ARRAY && attr <= GX_LIGHT_ARRAY;

    u32 size = std::min(0x10000u * stride, getReadableSize(base));
    if (!isMatrixArray) {
        size = std::min(size, kMaxVertexArraySize);
    }
    host::setArray(attr, base, size, stride, isMatrixArray);
}

// The callers that know the size of an array come here (atn/VertexArray.h). They have vertex data of files.
static void setVertexArray(GXAttr attr, const void* base, u32 size, u8 stride) {
    // The end of the arena is known. Elsewhere getReadableSize only knows the page, and an array may cross it.
    if (tns::arena::contains(base)) {
        size = std::min(size, getReadableSize(base));
    }
    host::setArray(attr, base, size, stride, false);
}

static const atn::SetVertexArrayFn s_setVertexArray = atn::gHostSetVertexArray = setVertexArray;

// The picture of the world fills the frame buffer.
static host::View getView(const atn::Camera& camera) {
    const atn::Matrix4x4& projection = camera.GetProjectionMtx();
    const atn::GraphicsDevice* device = atn::GraphicsDevice::instance_;
    return {{projection.m[0][0], projection.m[1][1], projection.m[2][2], projection.m[2][3]},
            0.0f,
            0.0f,
            static_cast<float>(device->GetWidth()),
            static_cast<float>(device->GetHeight())};
}

static void drawAmbientOcclusion(const atn::Camera& camera) {
    if (camera.GetProjectionMtx().m[3][2] != 0.0f) { // its distances are those of a perspective projection
        host::drawAmbientOcclusion(getView(camera));
    }
}
static void antiAlias(const atn::Camera& camera) { host::antiAlias(getView(camera)); }
static void finishPicture(const atn::Camera& camera) { host::finishPicture(getView(camera)); }

static const bool s_hasEffects = [] {
    atn::gHostDrawAmbientOcclusion = drawAmbientOcclusion;
    atn::gHostAntiAlias = antiAlias;
    atn::gHostFinishPicture = finishPicture;
    atn::gHostSetSmoothLighting = host::setSmoothLighting;
    atn::gHostFinishView = host::finishView;
    return true;
}();

void GXDrawSphere(u32 stacks, u32 sectors) {
    host::drawSphere(static_cast<u8>(std::min(stacks, 255u)), static_cast<u8>(std::min(sectors, 255u)));
}

// ---------------------------------------------------------------------------
// Textures
// ---------------------------------------------------------------------------

void GXLoadTexObj(const GXTexObj* obj, GXTexMapID map) {
    tns::gx::TexObjData data = tns::gx::readTexObj(obj);
    if (!isUsableTexture(data)) {
        static bool s_reported = false;
        if (!s_reported) {
            s_reported = true;
            std::fprintf(stderr, "[tns] GXLoadTexObj: invalid texture (is a game file missing?), "
                                 "drawing it blank\n");
        }
        data = getBlankTexture();
    }

    host::Texture texture = {};
    texture.image = tns::gx::unpackPointer(data.image);
    texture.tlut = data.tlut;
    texture.format = data.format;
    texture.width = data.width;
    texture.height = data.height;
    texture.wrapS = data.wrapS();
    texture.wrapT = data.wrapT();
    texture.minFilter = data.minFilter();
    texture.magFilter = data.magFilter();
    texture.minLod = data.minLod / 16.0f;
    texture.maxLod = data.maxLod / 16.0f;
    texture.lodBias = data.lodBias / 32.0f;
    texture.anisotropy = data.anisotropy;
    texture.mipmap = (data.flags & tns::gx::kTexObjMipmap) != 0;
    texture.biasClamp = (data.flags & tns::gx::kTexObjBiasClamp) != 0;
    texture.edgeLod = (data.flags & tns::gx::kTexObjEdgeLod) != 0;

    u32 key[host::kTextureKeySize];
    static_assert(sizeof(key) == sizeof(data));
    std::memcpy(key, &data, sizeof(key));
    host::loadTexture(key, getImageVersion(data), texture, map);
}

// Aurora has no texture memory to divide
void GXLoadTexObjPreLoaded(const GXTexObj* obj, const GXTexRegion*, GXTexMapID map) {
    GXLoadTexObj(obj, map);
}

void GXLoadTlut(GXTlutObj* obj, u32 index) {
    const tns::gx::TlutObjData data = tns::gx::readTlutObj(obj);
    const void* lut = tns::gx::unpackPointer(data.lut);
    const u32 size = data.entries * sizeof(u16);
    // As for textures: Aurora ends the process. The slot keeps its palette.
    if (lut == nullptr || size == 0 || data.format > GX_TL_RGB5A3 ||
        (tns::arena::contains(lut) && size > getReadableSize(lut))) {
        static bool s_reported = false;
        if (!s_reported) {
            s_reported = true;
            std::fprintf(stderr, "[tns] GXLoadTlut: invalid palette (is a game file missing?), "
                                 "ignoring it\n");
        }
        return;
    }
    host::loadTlut(lut, data.format, data.entries, index);
}

void GXInvalidateTexAll(void) { s_invalidations++; }

// ---------------------------------------------------------------------------
// Frame buffer copy
// ---------------------------------------------------------------------------

u32 GXGetNumXfbLines(u16 efbHeight, f32 scaleY) {
    return host::getNumXfbLines(efbHeight, scaleY);
}

// The end of a picture. The game never waits for a retrace by itself:
// atn::GraphicsDevice sleeps until one has shown a picture and moved the breakpoint.
// The main thread, which makes the retraces happen, would then never wake up. So this
// waits for the next retrace, and for those that the GPU needs to get past the
// breakpoint. Besides, no two pictures get into one Aurora frame, whose buffers have
// a fixed size.
void GXCopyDisp(void* xfb, GXBool clear) {
    host::copyDisplay(xfb, clear != GX_FALSE);
    tns::vi_aurora::noteDisplayCopy();
    tns::gx::writeCommand(tns::gx::Command::Other);
    VIWaitForRetrace();
    tns::gx::awaitGpu();
}

} // extern "C"
