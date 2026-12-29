// GX data and calculations that do not depend on the graphics backend: the render
// modes and the fog range table.

// First: the SDK headers would include it inside extern "C"
#include <types.h>

#include <revolution/GX.h>

#include <cmath>

extern "C" {

void GXInitFogAdjTable(GXFogAdjTable* table, u16 width, const Mtx44 proj) {
    f32 nearZ, sideX;
    if (proj[3][3] == 0.0f) {
        nearZ = proj[2][3] / (proj[2][2] - 1.0f);
        sideX = nearZ / proj[0][0];
    } else {
        sideX = 1.0f / proj[0][0];
        nearZ = 1.7320508f * sideX;
    }

    for (u32 i = 0; i < GX_FOG_ADJ_TABLE_SZ; i++) {
        const f32 x = static_cast<f32>((i + 1) * 32) * (2.0f / width) * sideX;
        const f32 k = std::sqrt(1.0f + (x * x) / (nearZ * nearZ));
        table->r[i] = static_cast<u16>(static_cast<u32>(k * 256.0f) & 0xFFF);
    }
}

// ---------------------------------------------------------------------------
// Render modes
// ---------------------------------------------------------------------------

GXRenderModeObj GXNtsc240Ds = {
    VI_TVMODE_NTSC_DS, 640, 240, 240, 40, 0, 640, 480, VI_XFBMODE_SF, GX_FALSE,
    GX_FALSE,
    {6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6},
    {0, 0, 21, 22, 21, 0, 0}};

GXRenderModeObj GXNtsc480IntDf = {
    VI_TVMODE_NTSC_INT, 640, 480, 480, 40, 0, 640, 480, VI_XFBMODE_DF, GX_FALSE,
    GX_FALSE,
    {6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6},
    {8, 8, 10, 12, 10, 8, 8}};

GXRenderModeObj GXNtsc480Int = {
    VI_TVMODE_NTSC_INT, 640, 480, 480, 40, 0, 640, 480, VI_XFBMODE_DF, GX_FALSE,
    GX_FALSE,
    {6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6},
    {0, 0, 21, 22, 21, 0, 0}};

GXRenderModeObj GXNtsc480Prog = {
    VI_TVMODE_NTSC_PROG, 640, 480, 480, 40, 0, 640, 480, VI_XFBMODE_SF,
    GX_FALSE, GX_FALSE,
    {6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6},
    {0, 0, 21, 22, 21, 0, 0}};

GXRenderModeObj GXNtsc480ProgSoft = {
    VI_TVMODE_NTSC_PROG, 640, 480, 480, 40, 0, 640, 480, VI_XFBMODE_SF,
    GX_FALSE, GX_FALSE,
    {6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6},
    {8, 8, 10, 12, 10, 8, 8}};

GXRenderModeObj GXMpal240Ds = {
    VI_TVMODE_MPAL_DS, 640, 240, 240, 40, 0, 640, 480, VI_XFBMODE_SF, GX_FALSE,
    GX_FALSE,
    {6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6},
    {0, 0, 21, 22, 21, 0, 0}};

GXRenderModeObj GXMpal480IntDf = {
    VI_TVMODE_MPAL_INT, 640, 480, 480, 40, 0, 640, 480, VI_XFBMODE_DF, GX_FALSE,
    GX_FALSE,
    {6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6},
    {8, 8, 10, 12, 10, 8, 8}};

GXRenderModeObj GXMpal480Int = {
    VI_TVMODE_MPAL_INT, 640, 480, 480, 40, 0, 640, 480, VI_XFBMODE_DF, GX_FALSE,
    GX_FALSE,
    {6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6},
    {0, 0, 21, 22, 21, 0, 0}};

GXRenderModeObj GXMpal480Prog = {
    VI_TVMODE_MPAL_PROG, 640, 480, 480, 40, 0, 640, 480, VI_XFBMODE_SF,
    GX_FALSE, GX_FALSE,
    {6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6},
    {0, 0, 21, 22, 21, 0, 0}};

GXRenderModeObj GXMpal480ProgSoft = {
    VI_TVMODE_MPAL_PROG, 640, 480, 480, 40, 0, 640, 480, VI_XFBMODE_SF,
    GX_FALSE, GX_FALSE,
    {6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6},
    {8, 8, 10, 12, 10, 8, 8}};

GXRenderModeObj GXPal264Ds = {
    VI_TVMODE_PAL_DS, 640, 264, 264, 40, 11, 640, 528, VI_XFBMODE_SF, GX_FALSE,
    GX_FALSE,
    {6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6},
    {0, 0, 21, 22, 21, 0, 0}};

GXRenderModeObj GXPal528IntDf = {
    VI_TVMODE_PAL_INT, 640, 528, 528, 40, 23, 640, 528, VI_XFBMODE_DF, GX_FALSE,
    GX_FALSE,
    {6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6},
    {8, 8, 10, 12, 10, 8, 8}};

GXRenderModeObj GXPal528Int = {
    VI_TVMODE_PAL_INT, 640, 528, 528, 40, 23, 640, 528, VI_XFBMODE_DF, GX_FALSE,
    GX_FALSE,
    {6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6},
    {0, 0, 21, 22, 21, 0, 0}};

GXRenderModeObj GXEurgb60Hz240Ds = {
    VI_TVMODE_EURGB60_DS, 640, 240, 240, 40, 0, 640, 480, VI_XFBMODE_SF,
    GX_FALSE, GX_FALSE,
    {6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6},
    {0, 0, 21, 22, 21, 0, 0}};

GXRenderModeObj GXEurgb60Hz480IntDf = {
    VI_TVMODE_EURGB60_INT, 640, 480, 480, 40, 0, 640, 480, VI_XFBMODE_DF,
    GX_FALSE, GX_FALSE,
    {6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6},
    {8, 8, 10, 12, 10, 8, 8}};

GXRenderModeObj GXEurgb60Hz480Int = {
    VI_TVMODE_EURGB60_INT, 640, 480, 480, 40, 0, 640, 480, VI_XFBMODE_DF,
    GX_FALSE, GX_FALSE,
    {6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6},
    {0, 0, 21, 22, 21, 0, 0}};

GXRenderModeObj GXEurgb60Hz480Prog = {
    VI_TVMODE_EURGB60_PROG, 640, 480, 480, 40, 0, 640, 480, VI_XFBMODE_SF,
    GX_FALSE, GX_FALSE,
    {6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6},
    {0, 0, 21, 22, 21, 0, 0}};

GXRenderModeObj GXEurgb60Hz480ProgSoft = {
    VI_TVMODE_EURGB60_PROG, 640, 480, 480, 40, 0, 640, 480, VI_XFBMODE_SF,
    GX_FALSE, GX_FALSE,
    {6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6},
    {8, 8, 10, 12, 10, 8, 8}};

} // extern "C"
