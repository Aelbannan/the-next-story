// Headless GX: accepts every command and draws nothing.
//
// State that the game reads back (light objects, viewport, copy scale) behaves as
// on the Wii. Everything that would only end up in the graphics FIFO is dropped,
// except for the commands that the game waits for (see gx_fifo.hpp).
// Texture objects and render modes are in src/tns/gfx_common.

// First: the SDK headers would include it inside extern "C"
#include <types.h>

#include <revolution/GX.h>
#include <revolution/VI.h>

#include "../gfx_common/gx_fifo.hpp"

#include <tns/blocking_draws.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>

void tns::setDrawsBlocking(bool) {}

namespace {

// Load and store the private layout of an opaque GX object
template <typename T, typename Obj>
T load(const Obj* obj) {
    static_assert(sizeof(T) <= sizeof(Obj), "layout does not fit the public object");
    T data;
    std::memcpy(&data, obj, sizeof(T));
    return data;
}

template <typename T, typename Obj>
void store(Obj* obj, const T& data) {
    static_assert(sizeof(T) <= sizeof(Obj), "layout does not fit the public object");
    std::memcpy(obj, &data, sizeof(T));
}

// --- State that can be read back ---

struct Scissor {
    u32 x, y, width, height;
};

GXCullMode s_cullMode = GX_CULL_BACK;
f32 s_projection[GX_PROJECTION_SZ] = {};
f32 s_viewport[GX_VIEWPORT_SZ] = {0.0f, 0.0f, 640.0f, 480.0f, 0.0f, 1.0f};
Scissor s_scissor = {0, 0, 640, 480};

// --- Copy ---

// The copy can only stretch, and has 1024 lines at most
constexpr f32 kMinCopyScale = 1.0f;
constexpr f32 kMaxCopyScale = 256.0f;
constexpr u32 kMaxXfbLines = 1024;

u16 s_dispCopyHeight = 1;

// XFB lines that a copy of efbHeight lines makes with a vertical step of
// step/256 EFB lines
u32 getNumXfbLines(u32 efbHeight, u32 step) {
    if (efbHeight == 0 || step == 0) {
        return kMaxXfbLines; // would divide by zero
    }

    u32 lines = ((efbHeight - 1) << 8) / step + 1;
    if (step >= 0x81 && step <= 0xFF) {
        while ((step & 1) == 0) {
            step >>= 1;
        }
        if (efbHeight % step == 0) {
            lines++;
        }
    }
    return std::min(lines, kMaxXfbLines);
}

u32 getCopyStep(f32 scaleY) {
    // In this order NaN becomes the minimum
    const f32 scale = scaleY > kMinCopyScale ? std::min(scaleY, kMaxCopyScale) : kMinCopyScale;
    return static_cast<u32>(256.0f / scale);
}

} // namespace

extern "C" {

// The write-gather pipe of GXHost.h
void tnsGXWrite8(u8) {}
void tnsGXWrite16(u16) {}
void tnsGXWrite32(u32) {}

GXFifoObj* GXInit(void* base, u32 size) {
    return tns::gx::initFifo(base, size);
}

void GXFlush(void) {}
void GXPixModeSync(void) {}
void GXResetWriteGatherPipe(void) {}
void GXSetMisc(UNKWORD, UNKWORD) {}

void GXAbortFrame(void) {
    tns::gx::abortCommands();
}

void GXSetDrawDone(void) {
    tns::gx::writeCommand(tns::gx::Command::DrawDone);
}

void GXDrawDone(void) {
    GXSetDrawDone();
    tns::gx::awaitGpu();
}

// ---------------------------------------------------------------------------
// Vertex data, geometry
// ---------------------------------------------------------------------------

void GXBegin(GXPrimitive, GXVtxFmt, u16) {}
void GXCallDisplayList(void*, u32) {}
// Nothing is recorded: a list of size 0
void GXBeginDisplayList(void*, u32) {}
u32 GXEndDisplayList(void) {
    return 0;
}
void GXDrawCylinder(u8) {}
void GXDrawSphere(u32, u32) {}
void GXClearVtxDesc(void) {}
void GXSetVtxDesc(GXAttr, GXAttrType) {}
void GXSetVtxDescv(const GXVtxDescList*) {}
void GXSetVtxAttrFmt(GXVtxFmt, GXAttr, GXCompCnt, GXCompType, u8) {}
void GXSetVtxAttrFmtv(GXVtxFmt, const GXVtxAttrFmtList*) {}
void GXSetArray(GXAttr, const void*, u8) {}
void GXInvalidateVtxCache(void) {}
void GXSetTexCoordGen2(GXTexCoordID, GXTexGenType, GXTexGenSrc, u32, GXBool, u32) {}
void GXSetNumTexGens(u8) {}
void GXSetTexCoordScaleManually(GXTexCoordID, GXBool, u16, u16) {}
void GXSetTexCoordCylWrap(GXTexCoordID, GXBool, GXBool) {}
void GXSetLineWidth(u8, u32) {}
void GXSetPointSize(u8, u32) {}
void GXEnableTexOffsets(GXTexCoordID, GXBool, GXBool) {}
void GXSetCullMode(GXCullMode mode) {
    s_cullMode = mode;
}
void GXGetCullMode(GXCullMode* mode) {
    *mode = s_cullMode;
}
void GXSetCoPlanar(GXBool) {}

// ---------------------------------------------------------------------------
// Transform
// ---------------------------------------------------------------------------

void GXSetProjection(const Mtx44 proj, GXProjectionType type) {
    const int column = type == GX_ORTHOGRAPHIC ? 3 : 2;
    s_projection[0] = type == GX_ORTHOGRAPHIC ? 1.0f : 0.0f;
    s_projection[1] = proj[0][0];
    s_projection[2] = proj[0][column];
    s_projection[3] = proj[1][1];
    s_projection[4] = proj[1][column];
    s_projection[5] = proj[2][2];
    s_projection[6] = proj[2][3];
}
void GXSetProjectionv(const f32 proj[GX_PROJECTION_SZ]) {
    std::copy_n(proj, GX_PROJECTION_SZ, s_projection);
}
void GXGetProjectionv(f32 proj[GX_PROJECTION_SZ]) {
    std::copy_n(s_projection, GX_PROJECTION_SZ, proj);
}

// Where a point of the model is on the screen
void GXProject(f32 x, f32 y, f32 z, const f32 mtx[3][4], const f32* proj, const f32* viewport,
               f32* screenX, f32* screenY, f32* screenZ) {
    f32 eye[3];
    for (int i = 0; i < 3; i++) {
        eye[i] = mtx[i][0] * x + mtx[i][1] * y + mtx[i][2] * z + mtx[i][3];
    }

    f32 clipX, clipY, w;
    if (proj[0] == 0.0f) {
        clipX = eye[0] * proj[1] + eye[2] * proj[2];
        clipY = eye[1] * proj[3] + eye[2] * proj[4];
        w = 1.0f / -eye[2];
    } else {
        clipX = eye[0] * proj[1] + proj[2];
        clipY = eye[1] * proj[3] + proj[4];
        w = 1.0f;
    }
    const f32 clipZ = eye[2] * proj[5] + proj[6];

    *screenX = viewport[2] / 2.0f + (viewport[0] + w * (clipX * viewport[2] / 2.0f));
    *screenY = viewport[3] / 2.0f + (viewport[1] + w * (-clipY * viewport[3] / 2.0f));
    *screenZ = viewport[5] + w * (clipZ * (viewport[5] - viewport[4]));
}

void GXLoadPosMtxImm(const Mtx, u32) {}
void GXLoadPosMtxIndx(u16, u32) {}
void GXLoadNrmMtxImm(const Mtx, u32) {}
void GXLoadNrmMtxIndx3x3(u16, u32) {}
void GXLoadTexMtxImm(const Mtx, u32, GXMtxType) {}
void GXSetCurrentMtx(u32) {}
void GXSetViewport(f32 x, f32 y, f32 width, f32 height, f32 nearZ, f32 farZ) {
    const f32 viewport[GX_VIEWPORT_SZ] = {x, y, width, height, nearZ, farZ};
    std::copy_n(viewport, GX_VIEWPORT_SZ, s_viewport);
}
void GXSetViewportJitter(f32 x, f32 y, f32 width, f32 height, f32 nearZ, f32 farZ, u32 nextField) {
    GXSetViewport(x, nextField == GX_FIELD_EVEN ? y - 0.5f : y, width, height, nearZ, farZ);
}
void GXGetViewportv(f32 viewport[GX_VIEWPORT_SZ]) {
    std::copy_n(s_viewport, GX_VIEWPORT_SZ, viewport);
}
void GXSetZScaleOffset(f32, f32) {}
void GXSetScissor(u32 x, u32 y, u32 width, u32 height) {
    s_scissor = {x, y, width, height};
}
void GXGetScissor(u32* x, u32* y, u32* width, u32* height) {
    *x = s_scissor.x;
    *y = s_scissor.y;
    *width = s_scissor.width;
    *height = s_scissor.height;
}
void GXSetScissorBoxOffset(s32, s32) {}
void GXSetClipMode(GXClipMode) {}

// ---------------------------------------------------------------------------
// Lighting
// ---------------------------------------------------------------------------

void GXInitLightAttn(GXLightObj* light, f32 aa, f32 ab, f32 ac, f32 ka, f32 kb, f32 kc) {
    GXInitLightAttnA(light, aa, ab, ac);
    GXInitLightAttnK(light, ka, kb, kc);
}

void GXInitLightAttnA(GXLightObj* light, f32 a, f32 b, f32 c) {
    GXLightObjImpl impl = load<GXLightObjImpl>(light);
    impl.aa = a;
    impl.ab = b;
    impl.ac = c;
    store(light, impl);
}

void GXInitLightAttnK(GXLightObj* light, f32 a, f32 b, f32 c) {
    GXLightObjImpl impl = load<GXLightObjImpl>(light);
    impl.ka = a;
    impl.kb = b;
    impl.kc = c;
    store(light, impl);
}

void GXInitLightSpot(GXLightObj* light, f32 angle, GXSpotFn fn) {
    if (angle <= 0.0f || angle > 90.0f) {
        fn = GX_SP_OFF;
    }

    const f32 cr = std::cos(angle * 3.14159265f / 180.0f);
    const f32 d = 1.0f / ((1.0f - cr) * (1.0f - cr));
    f32 a = 1.0f, b = 0.0f, c = 0.0f;

    switch (fn) {
    case GX_SP_FLAT:
        a = -1000.0f * cr;
        b = 1000.0f;
        break;
    case GX_SP_COS:
        b = 1.0f / (1.0f - cr);
        a = -cr * b;
        break;
    case GX_SP_COS2:
        a = 0.0f;
        c = 1.0f / (1.0f - cr);
        b = -cr * c;
        break;
    case GX_SP_SHARP:
        a = cr * (cr - 2.0f) * d;
        b = 2.0f * d;
        c = -d;
        break;
    case GX_SP_RING1:
        c = -4.0f * d;
        a = c * cr;
        b = 4.0f * (1.0f + cr) * d;
        break;
    case GX_SP_RING2:
        a = 1.0f - 2.0f * cr * cr * d;
        b = 4.0f * cr * d;
        c = -2.0f * d;
        break;
    default:
        break;
    }
    GXInitLightAttnA(light, a, b, c);
}

void GXInitLightDistAttn(GXLightObj* light, f32 distance, f32 brightness, GXDistAttnFn fn) {
    if (distance < 0.0f || brightness <= 0.0f || brightness >= 1.0f) {
        fn = GX_DA_OFF;
    }

    f32 b = 0.0f, c = 0.0f;
    switch (fn) {
    case GX_DA_GENTLE:
        b = (1.0f - brightness) / (brightness * distance);
        break;
    case GX_DA_MEDIUM:
        b = 0.5f * (1.0f - brightness) / (brightness * distance);
        c = 0.5f * (1.0f - brightness) / (brightness * distance * distance);
        break;
    case GX_DA_STEEP:
        c = (1.0f - brightness) / (brightness * distance * distance);
        break;
    default:
        break;
    }
    GXInitLightAttnK(light, 1.0f, b, c);
}

void GXInitLightPos(GXLightObj* light, f32 x, f32 y, f32 z) {
    GXLightObjImpl impl = load<GXLightObjImpl>(light);
    impl.posX = x;
    impl.posY = y;
    impl.posZ = z;
    store(light, impl);
}

void GXGetLightPos(const GXLightObj* light, f32* x, f32* y, f32* z) {
    const GXLightObjImpl impl = load<GXLightObjImpl>(light);
    *x = impl.posX;
    *y = impl.posY;
    *z = impl.posZ;
}

// The hardware wants the direction negated
void GXInitLightDir(GXLightObj* light, f32 x, f32 y, f32 z) {
    GXLightObjImpl impl = load<GXLightObjImpl>(light);
    impl.dirX = -x;
    impl.dirY = -y;
    impl.dirZ = -z;
    store(light, impl);
}

void GXGetLightDir(const GXLightObj* light, f32* x, f32* y, f32* z) {
    const GXLightObjImpl impl = load<GXLightObjImpl>(light);
    *x = -impl.dirX;
    *y = -impl.dirY;
    *z = -impl.dirZ;
}

// Stores the half angle as direction and a very distant position
void GXInitSpecularDir(GXLightObj* light, f32 x, f32 y, f32 z) {
    constexpr f32 kFar = -999999999999999999.0f;
    const f32 hx = -x;
    const f32 hy = -y;
    const f32 hz = 1.0f - z;
    f32 mag = hx * hx + hy * hy + hz * hz;
    if (mag != 0.0f) {
        mag = 1.0f / std::sqrt(mag);
    }

    GXLightObjImpl impl = load<GXLightObjImpl>(light);
    impl.dirX = hx * mag;
    impl.dirY = hy * mag;
    impl.dirZ = hz * mag;
    impl.posX = kFar * x;
    impl.posY = kFar * y;
    impl.posZ = kFar * z;
    store(light, impl);
}

void GXInitLightColor(GXLightObj* light, GXColor color) {
    GXLightObjImpl impl = load<GXLightObjImpl>(light);
    impl.color = color;
    store(light, impl);
}

void GXLoadLightObjImm(const GXLightObj*, GXLightID) {}
void GXLoadLightObjIndx(u16, GXLightID) {}
void GXSetChanAmbColor(GXChannelID, GXColor) {}
void GXSetChanMatColor(GXChannelID, GXColor) {}
void GXSetNumChans(u8) {}
void GXSetChanCtrl(GXChannelID, GXBool, GXColorSrc, GXColorSrc, u32, GXDiffuseFn, GXAttnFn) {}

// ---------------------------------------------------------------------------
// Textures
// ---------------------------------------------------------------------------

u32 GXGetTexBufferSize(u16 width, u16 height, u32 format, GXBool mipmap, u8 maxLod) {
    u32 shiftX = 0, shiftY = 0; // log2 of the tile size

    switch (format) {
    case GX_TF_I4:
    case GX_TF_C4:
    case GX_TF_CMPR:
    case GX_CTF_R4:
    case GX_CTF_Z4:
        shiftX = 3;
        shiftY = 3;
        break;
    case GX_TF_I8:
    case GX_TF_IA4:
    case GX_TF_C8:
    case GX_TF_Z8:
    case GX_CTF_RA4:
    case GX_CTF_A8:
    case GX_CTF_R8:
    case GX_CTF_G8:
    case GX_CTF_B8:
    case GX_CTF_Z8M:
    case GX_CTF_Z8L:
        shiftX = 3;
        shiftY = 2;
        break;
    case GX_TF_IA8:
    case GX_TF_RGB565:
    case GX_TF_RGB5A3:
    case GX_TF_RGBA8:
    case GX_TF_C14X2:
    case GX_TF_Z16:
    case GX_TF_Z24X8:
    case GX_CTF_RA8:
    case GX_CTF_RG8:
    case GX_CTF_GB8:
    case GX_CTF_YUVA8:
    case GX_CTF_Z16L:
        shiftX = 2;
        shiftY = 2;
        break;
    default:
        break;
    }

    const bool has32Bits =
        format == GX_TF_RGBA8 || format == GX_TF_Z24X8 || format == GX_CTF_YUVA8;
    const u32 tileBytes = has32Bits ? 64 : 32;
    const u32 levels = mipmap != GX_FALSE ? maxLod : 1;
    u32 w = width, h = height, size = 0;

    for (u32 level = 0; level < levels; level++) {
        const u32 tilesX = (w + (1u << shiftX) - 1) >> shiftX;
        const u32 tilesY = (h + (1u << shiftY) - 1) >> shiftY;
        size += tilesX * tilesY * tileBytes;

        if (w == 1 && h == 1) {
            break;
        }
        w = std::max(w >> 1, 1u);
        h = std::max(h >> 1, 1u);
    }
    return size;
}

// Static objects of the game call this before main
void GXInitTexCacheRegion(GXTexRegion* region, GXBool is32bMipmap, u32, u32, u32, u32) {
    GXTexRegionImpl impl = {};
    impl.is32bMipmap = is32bMipmap;
    impl.isCached = GX_TRUE;
    store(region, impl);
}

void GXLoadTexObj(const GXTexObj*, GXTexMapID) {}
void GXLoadTexObjPreLoaded(const GXTexObj*, const GXTexRegion*, GXTexMapID) {}
void GXLoadTlut(GXTlutObj*, u32) {}
void GXInvalidateTexAll(void) {}

// ---------------------------------------------------------------------------
// TEV, indirect textures
// ---------------------------------------------------------------------------

void GXSetNumTevStages(u8) {}
void GXSetTevOp(GXTevStageID, GXTevMode) {}
void GXSetTevColorIn(GXTevStageID, GXTevColorArg, GXTevColorArg, GXTevColorArg, GXTevColorArg) {}
void GXSetTevAlphaIn(GXTevStageID, GXTevAlphaArg, GXTevAlphaArg, GXTevAlphaArg, GXTevAlphaArg) {}
void GXSetTevColorOp(GXTevStageID, GXTevOp, GXTevBias, GXTevScale, GXBool, GXTevRegID) {}
void GXSetTevAlphaOp(GXTevStageID, GXTevOp, GXTevBias, GXTevScale, GXBool, GXTevRegID) {}
void GXSetTevColor(GXTevRegID, GXColor) {}
void GXSetTevColorS10(GXTevRegID, GXColorS10) {}
void GXSetTevKColor(GXTevKColorID, GXColor) {}
void GXSetTevKColorSel(GXTevStageID, GXTevKColorSel) {}
void GXSetTevKAlphaSel(GXTevStageID, GXTevKAlphaSel) {}
void GXSetTevSwapMode(GXTevStageID, GXTevSwapSel, GXTevSwapSel) {}
void GXSetTevSwapModeTable(GXTevSwapSel, GXTevColorChan, GXTevColorChan, GXTevColorChan,
                           GXTevColorChan) {}
void GXSetTevOrder(GXTevStageID, GXTexCoordID, GXTexMapID, GXChannelID) {}
void GXSetTevDirect(GXTevStageID) {}
void GXSetTevIndirect(GXTevStageID, GXIndTexStageID, GXIndTexFormat, GXIndTexBiasSel,
                      GXIndTexMtxID, GXIndTexWrap, GXIndTexWrap, GXBool, GXBool,
                      GXIndTexAlphaSel) {}
void GXSetTevIndWarp(GXTevStageID, GXIndTexStageID, GXBool, GXBool, GXIndTexMtxID) {}
void GXSetNumIndStages(u8) {}
void GXSetIndTexMtx(GXIndTexMtxID, const f32[2][3], s8) {}
void GXSetIndTexCoordScale(GXIndTexStageID, GXIndTexScale, GXIndTexScale) {}
void GXSetIndTexOrder(GXIndTexStageID, GXTexCoordID, GXTexMapID) {}

// ---------------------------------------------------------------------------
// Pixel processing
// ---------------------------------------------------------------------------

void GXSetAlphaCompare(GXCompare, u8, GXAlphaOp, GXCompare, u8) {}
void GXSetZTexture(GXZTexOp, GXTexFmt, u32) {}
void GXSetBlendMode(GXBlendMode, GXBlendFactor, GXBlendFactor, GXLogicOp) {}
void GXSetColorUpdate(GXBool) {}
void GXSetAlphaUpdate(GXBool) {}
void GXSetDstAlpha(GXBool, u8) {}
void GXSetZMode(GXBool, GXCompare, GXBool) {}
void GX2SetPolygonOffset(f32, f32, f32, f32, f32) {} // of Aurora, see tns/depth_tie.hpp
void GXSetZCompLoc(GXBool) {}
void GXSetPixelFmt(GXPixelFmt, GXZFmt16) {}
void GXSetDither(GXBool) {}
void GXSetFieldMode(GXBool, GXBool) {}
void GXSetFieldMask(GXBool, GXBool) {}
void GXSetFog(GXFogType, f32, f32, f32, f32, GXColor) {}
void GXSetFogRangeAdj(GXBool, u16, const GXFogAdjTable*) {}

// ---------------------------------------------------------------------------
// Frame buffer copy
// ---------------------------------------------------------------------------

void GXSetDispCopySrc(u16, u16, u16, u16 height) {
    s_dispCopyHeight = height;
}

void GXSetTexCopySrc(u16, u16, u16, u16) {}
void GXSetDispCopyDst(u16, u16) {}
void GXSetTexCopyDst(u16, u16, GXTexFmt, GXBool) {}
void GXSetCopyClamp(GXCopyClamp) {}
void GXSetDispCopyGamma(u32) {}
void GXSetCopyClear(GXColor, u32) {}
void GXSetCopyFilter(GXBool, const u8[12][2], GXBool, const u8[GX_VFILTER_SZ]) {}

// The end of a picture, so the time of a retrace passes. The game never waits for
// one by itself: atn::GraphicsDevice sleeps until a retrace has shown a picture
// and moved the breakpoint. The main thread, which makes the retraces happen,
// would then never wake up.
void GXCopyDisp(void*, GXBool) {
    tns::gx::writeCommand(tns::gx::Command::Other);
    VIWaitForRetrace();
    tns::gx::awaitGpu();
}

void GXCopyTex(void*, GXBool) {}

f32 GXGetYScaleFactor(u16 efbHeight, u16 xfbHeight) {
    const u32 wanted = std::min<u32>(xfbHeight, kMaxXfbLines);
    // Also for a smaller XFB, as the copy cannot shrink
    if (efbHeight == 0 || wanted <= efbHeight) {
        return kMinCopyScale;
    }

    u32 height = wanted;
    f32 scale = static_cast<f32>(height) / efbHeight;
    u32 lines = getNumXfbLines(efbHeight, getCopyStep(scale));

    while (lines > wanted && height > efbHeight) {
        height--;
        scale = static_cast<f32>(height) / efbHeight;
        lines = getNumXfbLines(efbHeight, getCopyStep(scale));
    }

    f32 best = scale;
    // A very low EFB does not get to the wanted height even at the largest scale
    while (lines < wanted && scale < kMaxCopyScale) {
        height++;
        best = scale;
        scale = static_cast<f32>(height) / efbHeight;
        lines = getNumXfbLines(efbHeight, getCopyStep(scale));
    }
    return std::min(best, kMaxCopyScale);
}

u32 GXGetNumXfbLines(u16 efbHeight, f32 scaleY) {
    return getNumXfbLines(efbHeight, getCopyStep(scaleY));
}

u32 GXSetDispCopyYScale(f32 scaleY) {
    return getNumXfbLines(s_dispCopyHeight, getCopyStep(scaleY));
}

void GXAdjustForOverscan(const GXRenderModeObj* in, GXRenderModeObj* out, u16 hor, u16 ver) {
    const GXRenderModeObj mode = *in; // may be the same object
    const u32 hor2 = hor * 2;
    const u32 ver2 = ver * 2;
    const u32 scan = VI_TVMODE_SCANMODE(mode.viTVmode);
    const u32 efbCut = mode.xfbHeight != 0 ? ver2 * mode.efbHeight / mode.xfbHeight : 0;
    const bool halfXfb = mode.xFBmode == VI_XFBMODE_SF && scan == VI_SCANMODE_INT;

    *out = mode;
    out->fbWidth = static_cast<u16>(mode.fbWidth - hor2);
    out->efbHeight = static_cast<u16>(mode.efbHeight - efbCut);
    out->xfbHeight = static_cast<u16>(mode.xfbHeight - (halfXfb ? ver : ver2));
    out->viWidth = static_cast<u16>(mode.viWidth - hor2);
    out->viHeight = static_cast<u16>(mode.viHeight - (scan == VI_SCANMODE_DS ? ver2 * 2 : ver2));
    out->viXOrigin = static_cast<u16>(mode.viXOrigin + hor);
    out->viYOrigin = static_cast<u16>(mode.viYOrigin + ver);
}

} // extern "C"
