#include "atn/GraphicsDevice.h"

#include "MemoryTag.h"
#include "atn/Camera.h"
#include "atn/Color.h"
#include "atn/DrawHelper.h"
#include "atn/ITextureCacheManager.h"
#include "atn/LayerShadow.h"
#include "atn/Light.h"
#include "atn/Material.h"
#include "atn/Matrix3x4.h"
#include "atn/Matrix4x4.h"
#include "atn/MatrixUtil.h"
#include "atn/MemoryManager.h"
#include "atn/ModelDraw.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/Scene.h"
#include "atn/TextureCacheManager4x128.h"
#include "atn/TextureCacheManager8x32.h"
#include "atn/TextureMatrix.h"

#include "tns/depth_tie.hpp"
#include "tns/frame_rate.hpp"

#include <math.h>
#include <revolution/GX.h>
#include <revolution/OS.h>
#include <revolution/SC.h>
#include <revolution/VI.h>
#include <revolution/vi/vi3in1.h>
#include <string.h>

namespace atn {

static TextureCacheManager8x32 sTextureCache8x32;    // 0x807C6C08
static TextureCacheManager4x128 sTextureCache4x128;  // 0x807C6DB4

// Pictures that the GPU has not finished, from the frame buffer demo of the SDK ("frb-triple").
#define QUEUE_SIZE 5
#define QUEUE_EMPTY QUEUE_SIZE

struct QueueItem {
    void* mWritePtr;            // +0x00: end of the commands
    int mUnk04;                 // +0x04, only cleared
    unsigned char* mFrameBuffer;         // +0x08
    unsigned short mDrawToken;  // +0x0C
};

struct Queue {
    QueueItem mEntries[QUEUE_SIZE];  // +0x00
    unsigned short mTop;             // +0x50: the newest one
    unsigned short mBottom;          // +0x52
};

static OSThreadQueue sWaitingThreads;       // 0x807C6F60
static Queue sQueue;                        // 0x807C6F68
static unsigned short sDrawToken = 1;       // 0x8087D738
static int sGamma = 10;                     // 0x8087D73C
static bool sBreakPointSet;                 // 0x8087EED8
static bool sPictureWaits;                  // 0x8087EED9
static bool sPictureShown;                  // 0x8087EEDA
static unsigned short sShownToken;          // 0x8087EEDC

GraphicsDevice* GraphicsDevice::instance_;

static inline BOOL IsQueueEmpty() {
    return sQueue.mTop == QUEUE_EMPTY;
}

static inline void Dequeue() {
    if (sQueue.mTop == QUEUE_EMPTY) {
        OSPanic("atn_graphics_device.cpp", 1032, "queue underflow");
    }
    if (sQueue.mBottom == sQueue.mTop) {
        sQueue.mTop = QUEUE_EMPTY;
    } else {
        sQueue.mBottom = (sQueue.mBottom + 1) % QUEUE_SIZE;
    }
}

static inline QueueItem GetQueueFront() {
    if (sQueue.mTop == QUEUE_EMPTY) {
        OSPanic("atn_graphics_device.cpp", 1051, "queue_top: queue empty");
    }
    return sQueue.mEntries[sQueue.mBottom];
}

static inline unsigned int GetQueueLength() {
    if (sQueue.mTop == QUEUE_EMPTY) {
        return 0;
    }
    if (sQueue.mTop >= sQueue.mBottom) {
        return (unsigned int)(sQueue.mTop - sQueue.mBottom) + 1;
    }
    return (unsigned int)(sQueue.mTop + QUEUE_SIZE - sQueue.mBottom) + 1;
}

// Goes to the next picture of the queue.
static inline void NextPicture() {
    Dequeue();
    OSWakeupThread(&sWaitingThreads);
    if (IsQueueEmpty()) {
        GXDisableBreakPt();
        sBreakPointSet = false;
    } else {
        QueueItem item = GetQueueFront();
        GXEnableBreakPt(item.mWritePtr);
    }
}

// Has this state another value. The name is descriptive.
static inline unsigned int GetChange(const StateBlock& a, const StateBlock& b, StateType type) {
    switch (type) {
    case STATE_TYPE_ALPHA_TEST:
        return (a.mAlphaTest != b.mAlphaTest) << STATE_TYPE_ALPHA_TEST;
    case STATE_TYPE_ALPHA_FUNC:
        return (a.mAlphaFunc != b.mAlphaFunc) << STATE_TYPE_ALPHA_FUNC;
    case STATE_TYPE_ALPHA_REF:
        return (a.mAlphaRef != b.mAlphaRef) << STATE_TYPE_ALPHA_REF;
    case STATE_TYPE_BLEND:
        return (a.mBlend != b.mBlend) << STATE_TYPE_BLEND;
    case STATE_TYPE_BLEND_SRC:
        return (a.mBlendSrc != b.mBlendSrc) << STATE_TYPE_BLEND_SRC;
    case STATE_TYPE_BLEND_DST:
        return (a.mBlendDst != b.mBlendDst) << STATE_TYPE_BLEND_DST;
    case STATE_TYPE_CULL_BACK:
        return (a.mCullBack != b.mCullBack) << STATE_TYPE_CULL_BACK;
    case STATE_TYPE_FOG:
        return (a.mFog != b.mFog) << STATE_TYPE_FOG;
    case STATE_TYPE_DEPTH_TEST:
        return (a.mDepthTest != b.mDepthTest) << STATE_TYPE_DEPTH_TEST;
    case STATE_TYPE_DEPTH_FUNC:
        return (a.mDepthFunc != b.mDepthFunc) << STATE_TYPE_DEPTH_FUNC;
    case STATE_TYPE_DEPTH_WRITE:
        return (a.mDepthWrite != b.mDepthWrite) << STATE_TYPE_DEPTH_WRITE;
    case STATE_TYPE_UPDATE:
        return (a.mUpdate != b.mUpdate) << STATE_TYPE_UPDATE;
    }
    return 0;
}

// Removed by the linker. Reconstructed from the empty GXVtxAttrFmtList at 0x807316B8, which no code uses. It is the
// first constant of this file: 0x800761A8 takes its address as the start of .rodata. LoadModel::SetupMeshes clears its
// lists in the same way. The name and body are not proven.
VertexDescriptor::VertexDescriptor() {
    for (int i = 0; i < GX_VA_MAX_ATTR + 1; i++) {
        GXVtxAttrFmtList format = {GX_VA_NULL, (GXCompCnt)0, (GXCompType)0, 0};
        mFormats[i] = format;
    }
    for (int i = 0; i < GX_VA_MAX_ATTR + 1; i++) {
        mTypes[i].attr = GX_VA_NULL;
        mTypes[i].type = GX_NONE;
    }
}

VertexDescriptor::VertexDescriptor(const GXVtxDescList* types, const GXVtxAttrFmtList* formats) {
    SetFormats(formats);
    SetTypes(types);
}

int VertexDescriptor::IsSame(const VertexDescriptor* other) const {
    for (int i = 0; i < GX_VA_MAX_ATTR + 1; i++) {
        if (mFormats[i].attr != other->mFormats[i].attr || mFormats[i].cnt != other->mFormats[i].cnt ||
            mFormats[i].type != other->mFormats[i].type || mFormats[i].frac != other->mFormats[i].frac) {
            return 0;
        }
    }
    for (int i = 0; i < GX_VA_MAX_ATTR + 1; i++) {
        if (mTypes[i].attr != other->mTypes[i].attr || mTypes[i].type != other->mTypes[i].type) {
            return 0;
        }
    }
    return 1;
}

void GraphicsDevice::CreateInstance() {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_6, "", "", 0) GraphicsDevice;
    }
}

GraphicsDevice::GraphicsDevice()
    : mWidth(0), mHeight(0), mIsWide(0), mClearColor(0xFF000000), mClearDepth(GX_CLEAR_Z_MAX), mFifo(0),
      mFifoBuffer(0), mOffset(0.0f, 0.0f), mViewportX(0), mViewportY(0), mViewportWidth(0),
      mViewportHeight(0), mFrameBuffers(), mDrawBuffer(0), mDisplayBuffer(0), mMaterial(0), mMaterialFlags(0),
      mProjection(0), mDescriptor(0), mTextureCache(0), mOldCallback(0) {}

inline void GraphicsDevice::InitGX() {
    ResetViewport();

    unsigned short lineNum = GXSetDispCopyYScale(GXGetYScaleFactor(mRenderMode.efbHeight, mRenderMode.xfbHeight));
    GXSetDispCopySrc(0, 0, mRenderMode.fbWidth, mRenderMode.efbHeight);
    GXSetDispCopyDst(mRenderMode.fbWidth, lineNum);
    GXSetCopyFilter(mRenderMode.aa, mRenderMode.sample_pattern, GX_FALSE, mRenderMode.vfilter);
    GXSetDispCopyGamma(0);
    if (mRenderMode.aa) {
        GXSetPixelFmt(GX_PF_RGBA565_Z16, GX_ZC_LINEAR);
    } else {
        GXSetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);
    }
    GXCopyDisp(mFrameBuffers[1], GX_TRUE);
}

int GraphicsDevice::Create(int width, int height) {
    mWidth = width;
    mHeight = height;
    mViewportX = 0;
    mViewportY = 0;
    mViewportWidth = 0;
    mViewportHeight = 0;
    GXRenderModeObj* mode = 0;
    if (SCGetProgressiveMode() == 1 && VIGetDTVStatus() == 1) {
        unsigned int format = VIGetTvFormat();
        switch (format) {
        case VI_TVFORMAT_NTSC:
            mode = &GXNtsc480Prog;
            break;
        case VI_TVFORMAT_PAL:
        case VI_TVFORMAT_EURGB60:
            mode = &GXEurgb60Hz480Prog;
            break;
        case VI_TVFORMAT_MPAL:
            mode = &GXMpal480Prog;
            break;
        default:
            OSPanic("atn_graphics_device.cpp", 243, "invalid TV format\n");
            break;
        }
    } else {
        unsigned int format = VIGetTvFormat();
        switch (format) {
        case VI_TVFORMAT_NTSC:
            mode = &GXNtsc480Int;
            break;
        case VI_TVFORMAT_PAL:
            if (SCGetEuRgb60Mode() == 1) {
                mode = &GXEurgb60Hz480Int;
            } else {
                mode = &GXPal528Int;
            }
            break;
        case VI_TVFORMAT_EURGB60:
            mode = &GXEurgb60Hz480Int;
            break;
        case VI_TVFORMAT_MPAL:
            mode = &GXMpal480Int;
            break;
        default:
            OSPanic("atn_graphics_device.cpp", 264, "invalid TV format\n");
            break;
        }
    }
    mIsWide = SCGetAspectRatio();

    unsigned short frameBufferHeight = mode->xfbHeight;
    GXAdjustForOverscan(mode, &mRenderMode, 0, 16);
    mRenderMode.xfbHeight = frameBufferHeight;
    mRenderMode.viHeight = frameBufferHeight;
    mRenderMode.viYOrigin = 0;
    if (VIGetTvFormat() == VI_TVFORMAT_PAL) {
        mRenderMode.fbWidth = 640;
        mRenderMode.efbHeight = 448;
        mRenderMode.viYOrigin = mode->viYOrigin;
    }
    if (mIsWide != 0) {
        mRenderMode.viWidth = 680;
        mRenderMode.viXOrigin = (720 - mRenderMode.viWidth) / 2;
    } else if (mRenderMode.viTVmode == VI_TVMODE_NTSC_DS) {
        mRenderMode.viWidth = 654;
        mRenderMode.viXOrigin = (720 - mRenderMode.viWidth) / 2;
    } else {
        mRenderMode.viWidth = 658;
        mRenderMode.viXOrigin = (720 - mRenderMode.viWidth) / 2;
    }
    mWidth = mRenderMode.fbWidth;
    mHeight = mRenderMode.efbHeight;

    unsigned long size = ((mode->fbWidth + 15) & 0xFFF0) * mode->xfbHeight * 2;
    mFifoBuffer = MemoryManager::Instance()->Alloc(0x80000, 0x20, MEMORY_TAG_1, "", "", 0);
    mFrameBuffers[0] = MemoryManager::Instance()->AllocFromMem2(size, 0x20, MEMORY_TAG_6, "", "", 0, 0);
    mFrameBuffers[1] = MemoryManager::Instance()->AllocFromMem2(size, 0x20, MEMORY_TAG_6, "", "", 0, 0);
    memset(mFifoBuffer, 0, 0x80000);
    memset(mFrameBuffers[0], 0, size);
    memset(mFrameBuffers[1], 0, size);
    mFifo = GXInit(mFifoBuffer, 0x80000);
    InitGX();

    VIConfigure(&mRenderMode);
    VISetNextFrameBuffer(mFrameBuffers[0]);
    mDisplayBuffer = mFrameBuffers[1];
    mDrawBuffer = mFrameBuffers[0];
    VIFlush();
    VIWaitForRetrace();
    if (mRenderMode.viTVmode & 1) {
        VIWaitForRetrace();
    }
    VISetBlack(FALSE);

    sQueue.mTop = QUEUE_EMPTY;
    OSInitThreadQueue(&sWaitingThreads);
    VISetPreRetraceCallback(OnPreRetrace);
    VISetPostRetraceCallback(OnPostRetrace);
    GXSetBreakPtCallback(OnBreakPoint);
    return 1;
}

void GraphicsDevice::BeginFrame() {
    if (sGamma != RenderConfig::Order()->mDebugParam.mGamma) {
        sGamma = RenderConfig::Order()->mDebugParam.mGamma;
        VISetGamma((VIGamma)sGamma);
    }
    GXSetDispCopyGamma(RenderConfig::Order()->mDebugParam.mDispCopyGamma);
    GXSetCopyClear(ArgbToGXColor(mClearColor), mClearDepth);
    ResetViewport();
    GXInvalidateVtxCache();
    GXInvalidateTexAll();
}

// Inlined in GraphicsDevice::EndFrame in the game.
static void ApplyCopyFilter() {
    unsigned char filter[GX_VFILTER_SZ];
    RenderConfig* config = RenderConfig::Order();
    int sum = 0;
    for (int i = 0; i < GX_VFILTER_SZ; i++) {
        filter[i] = config->mVerticalFilter[i];
        sum += filter[i];
    }
    config->mVerticalFilterSum = sum;
    GXSetCopyFilter(GX_FALSE, 0, RenderConfig::Order()->mFilter, filter);
}

void GraphicsDevice::ShowPicture() {
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetColorUpdate(GX_TRUE);
    ApplyCopyFilter();
    tns::frame_rate::showPicture(mDrawBuffer);
}

void GraphicsDevice::EndFrame() {
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetColorUpdate(GX_TRUE);
    GXFlush();

    void* readPtr;
    void* writePtr;
    GXGetCPUFifo(mFifo);
    GXGetFifoPtrs(mFifo, &readPtr, &writePtr);
    QueueItem item;
    item.mWritePtr = writePtr;
    item.mUnk04 = 0;
    item.mDrawToken = sDrawToken;
    item.mFrameBuffer = mDrawBuffer;

    BOOL enabled = OSDisableInterrupts();
    if (sQueue.mTop == QUEUE_EMPTY) {
        sQueue.mTop = sQueue.mBottom = 0;
    } else {
        sQueue.mTop = (sQueue.mTop + 1) % QUEUE_SIZE;
        if (sQueue.mTop == sQueue.mBottom) {
            OSPanic("atn_graphics_device.cpp", 1019, "queue overflow");
        }
    }
    sQueue.mEntries[sQueue.mTop] = item;
    OSRestoreInterrupts(enabled);

    if (!sBreakPointSet) {
        sBreakPointSet = true;
        GXEnableBreakPt(writePtr);
    }
    GXSetDrawSync(sDrawToken);

    ApplyCopyFilter();
    GXCopyDisp(mDrawBuffer, GX_TRUE);
    GXFlush();
    sDrawToken++;
    mDrawBuffer = mDrawBuffer == mFrameBuffers[0] ? mFrameBuffers[1] : mFrameBuffers[0];
    GXResetOverflowCount();

    enabled = OSDisableInterrupts();
    while (GetQueueLength() > 1) {
        OSRestoreInterrupts(enabled);
        OSSleepThread(&sWaitingThreads);
        enabled = OSDisableInterrupts();
    }
    OSRestoreInterrupts(enabled);
}

void GraphicsDevice::SetSkipOddRetrace(int enable) {
    mSkipOddRetrace = enable;
}

void GraphicsDevice::SetProjectionMatrixPerspective(const Matrix4x4& matrix) {
    GXSetProjection(matrix.m, GX_PERSPECTIVE);
}

void GraphicsDevice::SetProjectionMatrixOrtho(const Matrix4x4& matrix) {
    GXSetProjection(matrix.m, GX_ORTHOGRAPHIC);
}

void GraphicsDevice::CopyFrameBuffer(Texture* texture) {
    GXSetTexCopySrc(0, 0, mWidth, mHeight);
    GXSetTexCopyDst(mWidth, mHeight, GXGetTexObjFmt(texture->GetTexObj()), GX_FALSE);
    GXCopyTex(texture->mBuffer, GX_FALSE);
    GXPixModeSync();
}

inline void GraphicsDevice::SetTextureCache(ITextureCacheManager* textureCache) {
    if (textureCache != 0) {
        GXTexRegionCallback callback = GXSetTexRegionCallback(GetTexRegion);
        if (mTextureCache == 0) {
            mOldCallback = callback;
        }
    } else if (mOldCallback != 0) {
        GXSetTexRegionCallback(mOldCallback);
        mOldCallback = 0;
    }
    mTextureCache = textureCache;
}

void GraphicsDevice::SetDefaultState() {
    SetMaterialStages(0, 0, 0, 0, 0);
    mDescriptor = 0;
    ResetViewport();
    SetMaterial(0, 0, 0, Color(1.0f, 1.0f, 1.0f, 1.0f));
    for (int i = 0; i < GX_MAX_TEXMAP; i++) {
        mTextures[i] = 0;
    }
    for (int i = 0; i < 8; i++) {
        mLights[i] = 0;
    }

    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetTexCoordGen(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX1, GX_IDENTITY);
    GXSetTexCoordGen(GX_TEXCOORD2, GX_TG_MTX2x4, GX_TG_TEX2, GX_IDENTITY);
    GXSetTexCoordGen(GX_TEXCOORD3, GX_TG_MTX2x4, GX_TG_TEX3, GX_IDENTITY);
    GXSetTexCoordGen(GX_TEXCOORD4, GX_TG_MTX2x4, GX_TG_TEX4, GX_IDENTITY);
    GXSetTexCoordGen(GX_TEXCOORD5, GX_TG_MTX2x4, GX_TG_TEX5, GX_IDENTITY);
    GXSetTexCoordGen(GX_TEXCOORD6, GX_TG_MTX2x4, GX_TG_TEX6, GX_IDENTITY);
    GXSetTexCoordGen(GX_TEXCOORD7, GX_TG_MTX2x4, GX_TG_TEX7, GX_IDENTITY);
    GXSetNumTexGens(1);
    GXClearVtxDesc();
    GXInvalidateVtxCache();

    GXSetLineWidth(6, 0);
    GXSetPointSize(6, 0);
    GXEnableTexOffsets(GX_TEXCOORD0, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD1, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD2, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD3, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD4, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD5, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD6, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD7, GX_FALSE, GX_FALSE);
    GXSetTexCoordScaleManually(GX_TEXCOORD0, GX_FALSE, 0, 0);
    GXSetTexCoordCylWrap(GX_TEXCOORD0, GX_FALSE, GX_FALSE);
    GXSetTexCoordScaleManually(GX_TEXCOORD1, GX_FALSE, 0, 0);
    GXSetTexCoordCylWrap(GX_TEXCOORD1, GX_FALSE, GX_FALSE);
    GXSetTexCoordScaleManually(GX_TEXCOORD2, GX_FALSE, 0, 0);
    GXSetTexCoordCylWrap(GX_TEXCOORD2, GX_FALSE, GX_FALSE);
    GXSetTexCoordScaleManually(GX_TEXCOORD3, GX_FALSE, 0, 0);
    GXSetTexCoordCylWrap(GX_TEXCOORD3, GX_FALSE, GX_FALSE);
    GXSetTexCoordScaleManually(GX_TEXCOORD4, GX_FALSE, 0, 0);
    GXSetTexCoordCylWrap(GX_TEXCOORD4, GX_FALSE, GX_FALSE);
    GXSetTexCoordScaleManually(GX_TEXCOORD5, GX_FALSE, 0, 0);
    GXSetTexCoordCylWrap(GX_TEXCOORD5, GX_FALSE, GX_FALSE);
    GXSetTexCoordScaleManually(GX_TEXCOORD6, GX_FALSE, 0, 0);
    GXSetTexCoordCylWrap(GX_TEXCOORD6, GX_FALSE, GX_FALSE);
    GXSetTexCoordScaleManually(GX_TEXCOORD7, GX_FALSE, 0, 0);
    GXSetTexCoordCylWrap(GX_TEXCOORD7, GX_FALSE, GX_FALSE);

    Matrix3x4 identity;
    identity.SetIdentity();
    GXLoadPosMtxImm(identity.m, GX_PNMTX0);
    GXLoadNrmMtxImm(identity.m, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXLoadTexMtxImm(identity.m, GX_IDENTITY, GX_MTX_3x4);
    GXLoadTexMtxImm(identity.m, GX_PTIDENTITY, GX_MTX_3x4);

    ResetViewport();
    GXSetCoPlanar(GX_FALSE);
    GXSetCullMode(GX_CULL_BACK);
    GXSetClipMode(GX_CLIP_ENABLE);
    GXSetScissorBoxOffset(0, 0);

    GXSetNumChans(0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    const GXColor ambient0 = {0, 0, 0, 0};
    GXSetChanAmbColor(GX_COLOR0A0, ambient0);
    const GXColor material0 = {255, 255, 255, 255};
    GXSetChanMatColor(GX_COLOR0A0, material0);
    GXSetChanCtrl(GX_COLOR1A1, GX_FALSE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    const GXColor ambient1 = {0, 0, 0, 0};
    GXSetChanAmbColor(GX_COLOR1A1, ambient1);
    const GXColor material1 = {255, 255, 255, 255};
    GXSetChanMatColor(GX_COLOR1A1, material1);
    GXInvalidateTexAll();
    switch (RenderConfig::Order()->mCacheMode) {
    default:
        SetTextureCache(0);
        break;
    case RenderConfig::CACHE_MODE_8X32:
        SetTextureCache(&sTextureCache8x32);
        break;
    case RenderConfig::CACHE_MODE_4X128:
        SetTextureCache(&sTextureCache4x128);
        break;
    }

    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD1, GX_TEXMAP1, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE2, GX_TEXCOORD2, GX_TEXMAP2, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE3, GX_TEXCOORD3, GX_TEXMAP3, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE4, GX_TEXCOORD4, GX_TEXMAP4, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE5, GX_TEXCOORD5, GX_TEXMAP5, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE6, GX_TEXCOORD6, GX_TEXMAP6, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE7, GX_TEXCOORD7, GX_TEXMAP7, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE8, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevOrder(GX_TEVSTAGE9, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevOrder(GX_TEVSTAGE10, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevOrder(GX_TEVSTAGE11, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevOrder(GX_TEVSTAGE12, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevOrder(GX_TEVSTAGE13, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevOrder(GX_TEVSTAGE14, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevOrder(GX_TEVSTAGE15, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetNumTevStages(1);
    GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0);
    GXSetZTexture(GX_ZT_DISABLE, GX_TF_Z8, 0);
    for (int i = 0; i < GX_MAX_TEVSTAGE; i++) {
        GXSetTevKColorSel((GXTevStageID)i, GX_TEV_KCSEL_1_4);
        GXSetTevKAlphaSel((GXTevStageID)i, GX_TEV_KASEL_1);
        GXSetTevSwapMode((GXTevStageID)i, GX_TEV_SWAP0, GX_TEV_SWAP0);
    }
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP2, GX_CH_GREEN, GX_CH_GREEN, GX_CH_GREEN, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP3, GX_CH_BLUE, GX_CH_BLUE, GX_CH_BLUE, GX_CH_ALPHA);
    for (int i = 0; i < GX_MAX_TEVSTAGE; i++) {
        GXSetTevDirect((GXTevStageID)i);
    }
    GXSetNumIndStages(0);
    GXSetIndTexCoordScale(GX_INDTEXSTAGE0, GX_ITS_1, GX_ITS_1);
    GXSetIndTexCoordScale(GX_INDTEXSTAGE1, GX_ITS_1, GX_ITS_1);
    GXSetIndTexCoordScale(GX_INDTEXSTAGE2, GX_ITS_1, GX_ITS_1);
    GXSetIndTexCoordScale(GX_INDTEXSTAGE3, GX_ITS_1, GX_ITS_1);

    const GXColor fogColor = {0, 0, 0, 0};
    GXSetFog(GX_FOG_NONE, 0.0f, 1.0f, 0.1f, 1.0f, fogColor);
    GXSetFogRangeAdj(GX_FALSE, 0, 0);
    GXSetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXSetColorUpdate(GX_TRUE);
    GXSetAlphaUpdate(GX_TRUE);
    ::GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetZCompLoc(GX_TRUE);
    GXSetDither(GX_FALSE);
    GXSetDstAlpha(GX_FALSE, 0);

    mState.mAlphaTest = 0;
    mState.mAlphaFunc = 7;
    mState.mAlphaRef = 0;
    mState.mBlend = 1;
    mState.mBlendSrc = 4;
    mState.mBlendDst = 5;
    mState.mCullBack = 1;
    mState.mFog = 0;
    mState.mDepthTest = 1;
    mState.mDepthFunc = 2;
    mState.mDepthWrite = 1;
    mState.mUpdate = StateBlock::UPDATE_COLOR | StateBlock::UPDATE_ALPHA;
    mChanged.mBits = (1 << STATE_TYPE_NUM) - 1;
    ApplyRenderStates();
}

inline void GraphicsDevice::SetBlendFactors(int src, int dst) {
    mState.mBlendSrc = src;
    mChanged.mBits |= GetChange(mOldState, mState, STATE_TYPE_BLEND_SRC);
    mState.mBlendDst = dst;
    mChanged.mBits |= GetChange(mOldState, mState, STATE_TYPE_BLEND_DST);
}

void GraphicsDevice::SetBlendMode(int blend) {
    switch (blend) {
    case BLEND_ALPHA:
        SetBlendFactors(4, 5);
        break;
    case BLEND_ADD:
        SetBlendFactors(4, 1);
        break;
    case BLEND_MULTIPLY:
        SetBlendFactors(0, 2);
        break;
    case BLEND_SCREEN:
        // BUG: mBlendSrc has three bits, 9 (GX_BL_INVDSTCLR) becomes 1 (GX_BL_ONE).
        SetBlendFactors(9, 1);
        break;
    case BLEND_SUBTRACT:
        SetBlendFactors(0, 5);
        break;
    case BLEND_SUBTRACT2:
        SetBlendFactors(0, 3);
        break;
    }
}

void GraphicsDevice::OnBreakPoint() {
    QueueItem item = GetQueueFront();
    if (item.mFrameBuffer == instance_->mDisplayBuffer) {
        sPictureWaits = true;
    } else {
        NextPicture();
    }
}

void GraphicsDevice::OnPreRetrace(u32 count) {
    GraphicsDevice* device = instance_;
    if (device->mSkipOddRetrace != 0 && (count & 1)) {
        VIFlush();
        return;
    }
    unsigned short token = GXReadDrawSync();
    if (token == (unsigned short)(sShownToken + 1)) {
        sShownToken = token;
        device->mDisplayBuffer =
            device->mDisplayBuffer == device->mFrameBuffers[0] ? device->mFrameBuffers[1] : device->mFrameBuffers[0];
        VISetNextFrameBuffer(instance_->mDisplayBuffer);
        VIFlush();
        sPictureShown = true;
    }
}

void GraphicsDevice::OnPostRetrace(u32 count) {
    if (instance_->mSkipOddRetrace != 0 && (count & 1)) {
        return;
    }
    if (sPictureWaits && sPictureShown) {
        sPictureWaits = false;
        sPictureShown = false;
        NextPicture();
    }
}

// Stages and coordinates that a function for additional TEV stages needs. The name is descriptive.
struct TevUsage {
    int mModelCoordNum;      // +0x00
    int mCalcCoordNum;       // +0x04
    int mProjectedCoordNum;  // +0x08
    int mStageNum;           // +0x0C
    int mIndNum;             // +0x10
    int mSwapTableNum;       // +0x14
    int mKonstNum;           // +0x18
};

// Index of sTevUsages. The names are descriptive.
enum TevEffect {
    TEV_EFFECT_DEPTH_SHADOW = 0,   // 0x80073A6C
    TEV_EFFECT_RAMP_SHADOW = 1,    // 0x800742C8
    TEV_EFFECT_SIMPLE_SHADOW = 2,  // 0x800748D8
    TEV_EFFECT_LIGHT = 3,          // 0x80073194
    TEV_EFFECT_PROJECTION = 4      // 0x80074B24
};

static const TevUsage sTevUsages[] = {
    {0, 0, 2, 4, 0, 2, 1}, {0, 1, 1, 3, 0, 0, 1}, {0, 0, 1, 1, 0, 0, 0}, {0, 0, 1, 1, 0, 0, 0}, {0, 0, 1, 2, 0, 0, 0},
};

// What the TEV stages of a material use, so that others can be added. The names are descriptive.
class TevState {
public:
    TevState(const MaterialChunk* material, int fixedCoords);  // 0x80072F64

    bool CanAdd(int effect) const {
        if (mStageNum + sTevUsages[effect].mStageNum <= GX_MAX_TEVSTAGE &&
            mIndNum + sTevUsages[effect].mIndNum <= GX_MAX_INDTEXSTAGE &&
            CountBits(mSwapTables) + sTevUsages[effect].mSwapTableNum <= GX_MAX_TEVSWAP &&
            CountBits(mKonsts) + sTevUsages[effect].mKonstNum <= GX_MAX_KCOLOR) {
            if (mFixedCoords != 0) {
                return mModelCoordNum + sTevUsages[effect].mModelCoordNum <= 4 &&
                       mCalcCoordNum + sTevUsages[effect].mCalcCoordNum <= 2 &&
                       mProjectedCoordNum + sTevUsages[effect].mProjectedCoordNum <= 2;
            }
            return sTevUsages[effect].mCalcCoordNum + (mTexMapNum + sTevUsages[effect].mModelCoordNum) +
                       sTevUsages[effect].mProjectedCoordNum <=
                   GX_MAX_TEXCOORD;
        }
        return false;
    }

    int GetTexCoordNum() const {
        if (mFixedCoords != 0) {
            if (mProjectedCoordNum > 0) {
                return mProjectedCoordNum + 6;
            }
            if (mCalcCoordNum > 0) {
                return mCalcCoordNum + 4;
            }
            return mModelCoordNum;
        }
        return mModelCoordNum + (mCalcCoordNum + mProjectedCoordNum);
    }

    int AddStage() { return mStageNum++; }
    int AddTexMap() { return mTexMapNum++; }
    int AddCalcCoord() {
        if (mFixedCoords != 0) {
            return mCalcCoordNum++ + 4;
        }
        return mModelCoordNum + (mCalcCoordNum++ + mProjectedCoordNum);
    }
    int AddProjectedCoord() {
        if (mFixedCoords != 0) {
            return mProjectedCoordNum++ + 6;
        }
        return mModelCoordNum + (mCalcCoordNum + mProjectedCoordNum++);
    }
    int AddSwapTable() { return AddBit(mSwapTables); }
    int AddKonst() { return AddBit(mKonsts); }

    int mFixedCoords;        // +0x00: 4 coordinates of the model, 2 calculated and 2 projected ones
    int mTexMapNum;          // +0x04
    int mModelCoordNum;      // +0x08
    int mCalcCoordNum;       // +0x0C
    int mProjectedCoordNum;  // +0x10
    int mStageNum;           // +0x14
    int mIndNum;             // +0x18
    int mSwapTables;         // +0x1C: one bit for each
    int mKonsts;             // +0x20: one bit for each

private:
    static int CountBits(int bits) {
        int count = 0;
        for (int i = 0; i < 4; i++) {
            if (bits & (1 << i)) {
                count++;
            }
        }
        return count;
    }
    static int AddBit(int& bits) {
        for (int i = 0; i < 4; i++) {
            if ((bits & (1 << i)) == 0) {
                bits |= 1 << i;
                return i;
            }
        }
        return 0;
    }
};

// Not static: the destructor record of sPetrify (0x807C6FBC) comes before sNormalToRamp of the function in front of it.
void AddCoverageStage(TevState& state, int flags, CoverageMap* coverageMap);  // 0x80073194, name descriptive
void AddDepthShadowStages(TevState& state, int flags);  // 0x80073A6C, name descriptive
void AddProjectedShadowStages(TevState& state, int flags);  // 0x800742C8, name descriptive
void AddSimpleShadowStage(TevState& state, int flags);  // 0x800748D8, name descriptive
// 0x80074B24, name descriptive
void AddProjectionStages(TevState& state, const TextureProjectEffect* projection, int flags);

TevState::TevState(const MaterialChunk* material, int fixedCoords)
    : mFixedCoords(fixedCoords), mTexMapNum(0), mModelCoordNum(0), mCalcCoordNum(0),
      mProjectedCoordNum(0), mStageNum(0), mIndNum(0), mSwapTables(0), mKonsts(0) {
    mTexMapNum = material->mTexMapNum;
    for (int i = 0; i < material->mTexCoordNum; i++) {
        switch (material->mTexMatrices[i]->mMappingType) {
        case TEX_MATRIX_MAPPING_MODEL:
            mModelCoordNum++;
            break;
        case TEX_MATRIX_MAPPING_ENVIRONMENT:
        case TEX_MATRIX_MAPPING_LIGHT:
        case TEX_MATRIX_MAPPING_HALF_VECTOR:
            mCalcCoordNum++;
            break;
        case TEX_MATRIX_MAPPING_CAMERA:
            mProjectedCoordNum++;
            break;
        }
    }
    mStageNum = material->mStageNum;
    mIndNum = material->mIndCount;
    mSwapTables = 1;
    mKonsts = 7;
    for (int i = 0; i < material->mStageNum; i++) {
        const TEVStage& stage = material->mStages[i];
        mSwapTables |= 1 << stage.mRasSwap;
        mSwapTables |= 1 << stage.mTexSwap;
        if (stage.mColor.mIn[0] == GX_CC_KONST || stage.mColor.mIn[1] == GX_CC_KONST ||
            stage.mColor.mIn[2] == GX_CC_KONST || stage.mColor.mIn[3] == GX_CC_KONST) {
            switch (stage.mColor.mKonstSel) {
            case GX_TEV_KCSEL_K0:
            case GX_TEV_KCSEL_K0_R:
            case GX_TEV_KCSEL_K0_G:
            case GX_TEV_KCSEL_K0_B:
            case GX_TEV_KCSEL_K0_A:
                mKonsts |= 1 << 0;
                break;
            case GX_TEV_KCSEL_K1:
            case GX_TEV_KCSEL_K1_R:
            case GX_TEV_KCSEL_K1_G:
            case GX_TEV_KCSEL_K1_B:
            case GX_TEV_KCSEL_K1_A:
                mKonsts |= 1 << 1;
                break;
            case GX_TEV_KCSEL_K2:
            case GX_TEV_KCSEL_K2_R:
            case GX_TEV_KCSEL_K2_G:
            case GX_TEV_KCSEL_K2_B:
            case GX_TEV_KCSEL_K2_A:
                mKonsts |= 1 << 2;
                break;
            case GX_TEV_KCSEL_K3:
            case GX_TEV_KCSEL_K3_R:
            case GX_TEV_KCSEL_K3_G:
            case GX_TEV_KCSEL_K3_B:
            case GX_TEV_KCSEL_K3_A:
                mKonsts |= 1 << 3;
                break;
            }
        }
        if (stage.mAlpha.mIn[0] == GX_CA_KONST || stage.mAlpha.mIn[1] == GX_CA_KONST ||
            stage.mAlpha.mIn[2] == GX_CA_KONST || stage.mAlpha.mIn[3] == GX_CA_KONST) {
            switch (stage.mAlpha.mKonstSel) {
            case GX_TEV_KASEL_K0_R:
            case GX_TEV_KASEL_K0_G:
            case GX_TEV_KASEL_K0_B:
            case GX_TEV_KASEL_K0_A:
                mKonsts |= 1 << 0;
                break;
            case GX_TEV_KASEL_K1_R:
            case GX_TEV_KASEL_K1_G:
            case GX_TEV_KASEL_K1_B:
            case GX_TEV_KASEL_K1_A:
                mKonsts |= 1 << 1;
                break;
            case GX_TEV_KASEL_K2_R:
            case GX_TEV_KASEL_K2_G:
            case GX_TEV_KASEL_K2_B:
            case GX_TEV_KASEL_K2_A:
                mKonsts |= 1 << 2;
                break;
            case GX_TEV_KASEL_K3_R:
            case GX_TEV_KASEL_K3_G:
            case GX_TEV_KASEL_K3_B:
            case GX_TEV_KASEL_K3_A:
                mKonsts |= 1 << 3;
                break;
            }
        }
    }
}

// 0x80073194: adds the picture that a light throws on the ground, for example the shadow of the clouds.
void AddCoverageStage(TevState& state, int flags, CoverageMap* coverageMap) {
    if (coverageMap != 0 && 0.0f == coverageMap->mSize.x && 0.0f == coverageMap->mSize.y) {
        return;
    }
    GXTevStageID stage = (GXTevStageID)state.AddStage();
    GXTexMapID map = (GXTexMapID)state.AddTexMap();
    GXTexCoordID coord = (GXTexCoordID)state.AddProjectedCoord();
    int matrixId = GX_PTTEXMTX0 + map * 3;
    const Camera& camera = RenderManager::instance_->GetCamera();
    GXBool normalize = GX_FALSE;  // inferred: only the registers show that the argument has a name
    GXSetTexCoordGen2(coord, GX_TG_MTX3x4, GX_TG_POS, GX_PNMTX0, normalize, matrixId);

    Texture* texture = &DrawHelper::instance_->mGray;
    Vector2 size(1.0f, 1.0f);
    Vector2 position(0.0f, 0.0f);
    Vector3 direction(0.0f, 0.0f, 0.0f);
    Vector3 offset(0.0f, 0.0f, 0.0f);
    float sine;
    float cosine;
    float angle = 0.0f;
    if (coverageMap != 0 && coverageMap->mTextures[coverageMap->mTextureNo].IsValid()) {
        position = coverageMap->mCenter;
        size = coverageMap->mSize;
        texture = &coverageMap->mTextures[coverageMap->mTextureNo];
        direction = coverageMap->mDirection;
        angle = math::DegreeToRadian(coverageMap->mAngle);
        offset = coverageMap->mOffset;
    }
    GraphicsDevice::Order()->SetTexture(map, texture);

    Matrix3x4 matrix;
    Matrix3x4 rotation;
    cosine = cos(angle);
    sine = sin(angle);
    CalcTextureMatrix(rotation, 1.0f, 1.0f, sine, cosine, 0.0f, 0.0f);
    if (direction.GetSquareLength() < 0.001f) {
        // Straight from above.
        Matrix3x4 translation;
        translation.SetIdentity();
        translation.m[0][3] = -position.x - offset.x;
        translation.m[2][3] = -position.y - offset.z;
        Matrix3x4 scale;
        memset(&scale, 0, sizeof(scale));
        scale.m[0][0] = 2.0f / size.x;
        scale.m[1][2] = 2.0f / size.y;
        Matrix3x4 toTexture;
        memset(&toTexture, 0, sizeof(toTexture));
        toTexture.m[0][0] = 0.5f;
        toTexture.m[0][3] = 0.5f;
        toTexture.m[1][1] = 0.5f;
        toTexture.m[1][3] = 0.5f;
        toTexture.m[2][2] = 0.0f;
        toTexture.m[2][3] = 1.0f;
        matrix = rotation * (toTexture * (scale * (translation * camera.GetInverseViewMtx())));
    } else {
        Camera lightCamera;
        lightCamera.SetProjection(Camera::CAM_PROJECTION_ORTHO);
        direction.Normalize();
        Vector3 target = Vector3(position.x, 0.0f, position.y) + offset;
        Vector3 eye = target - direction * 100.0f;
        Vector3 up(0.0f, 1.0f, 0.0f);
        if (fabsf(direction.Dot(Vector3(0.0f, 1.0f, 0.0f))) > 0.99f) {
            up = Vector3(0.0f, 0.0f, 1.0f);
            if (fabsf(direction.Dot(Vector3(0.0f, 0.0f, 1.0f))) > 0.99f) {
                up = Vector3(1.0f, 0.0f, 0.0f);
            }
        }
        lightCamera.SetUpVector(up);
        lightCamera.SetPosition(eye);
        lightCamera.SetTarget(target);
        lightCamera.SetTop(position.y + 0.5f * size.y);
        lightCamera.SetBottom(position.y - 0.5f * size.y);
        lightCamera.SetLeft(position.x - 0.5f * size.x);
        lightCamera.SetRight(position.x + 0.5f * size.x);
        lightCamera.CalcMatrix();
        Matrix3x4 projection;
        projection.SetIdentity();
        CalcLightOrtho(projection, lightCamera.GetTop(), lightCamera.GetBottom(), lightCamera.GetLeft(),
                       lightCamera.GetRight(), 0.5f, -0.5f, 0.5f, 0.5f);
        matrix = projection * (rotation * (lightCamera.GetViewMtx() * camera.GetInverseViewMtx()));
    }
    GXLoadTexMtxImm(matrix.m, matrixId, GX_MTX_3x4);

    GXSetTevSwapMode(stage, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevOrder(stage, coord, map, GX_COLOR_NULL);
    switch (coverageMap->mBlendMode) {
    case CoverageMap::BLEND_MUL:
        GXSetTevColorIn(stage, GX_CC_ZERO, GX_CC_CPREV, GX_CC_TEXC, GX_CC_ZERO);
        GXSetTevColorOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        break;
    case CoverageMap::BLEND_MUL2:
        GXSetTevColorIn(stage, GX_CC_ZERO, GX_CC_CPREV, GX_CC_TEXC, GX_CC_ZERO);
        GXSetTevColorOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_2, GX_TRUE, GX_TEVPREV);
        break;
    case CoverageMap::BLEND_MUL4:
        GXSetTevColorIn(stage, GX_CC_ZERO, GX_CC_CPREV, GX_CC_TEXC, GX_CC_ZERO);
        GXSetTevColorOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_4, GX_TRUE, GX_TEVPREV);
        break;
    case CoverageMap::BLEND_ADD:
        GXSetTevColorIn(stage, GX_CC_TEXC, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV);
        GXSetTevColorOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        break;
    case CoverageMap::BLEND_ADDBIAS:
        GXSetTevColorIn(stage, GX_CC_TEXC, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV);
        GXSetTevColorOp(stage, GX_TEV_ADD, GX_TB_SUBHALF, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        break;
    case CoverageMap::BLEND_SUB:
        GXSetTevColorIn(stage, GX_CC_TEXC, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV);
        GXSetTevColorOp(stage, GX_TEV_SUB, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        break;
    case CoverageMap::BLEND_SUBBIAS:
        GXSetTevColorIn(stage, GX_CC_TEXC, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV);
        GXSetTevColorOp(stage, GX_TEV_SUB, GX_TB_ADDHALF, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        break;
    }
    if (RenderConfig::Order()->mDebugCoverage != 0) {
        GXSetTevColorIn(stage, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
        GXSetTevColorOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    }
    GXSetTevDirect(stage);
    GXSetTevAlphaIn(stage, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
    GXSetTevAlphaOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
}

// 0x80073A6C: adds the shadow of LayerShadow. It compares the depth from the light (the ramp of the RenderManager) with
// the one of the shadow texture.
void AddDepthShadowStages(TevState& state, int flags) {
    GXTevSwapSel rampSwap = (GXTevSwapSel)state.AddSwapTable();
    GXTevSwapSel depthSwap = (GXTevSwapSel)state.AddSwapTable();
    GXTevKColorID konst = (GXTevKColorID)state.AddKonst();
    GXTevStageID stage0 = (GXTevStageID)state.AddStage();
    GXTevStageID stage1 = (GXTevStageID)state.AddStage();
    GXTevStageID stage2 = (GXTevStageID)state.AddStage();
    GXTevKColorSel konstSel = (GXTevKColorSel)(GX_TEV_KCSEL_K0 + konst);
    GXTevStageID stage3 = (GXTevStageID)-1;
    if (RenderConfig::Order()->mShadowDebug == 0) {
        stage3 = (GXTevStageID)state.AddStage();
    }
    GXTexMapID rampMap = (GXTexMapID)state.AddTexMap();
    GXTexMapID depthMap = (GXTexMapID)state.AddTexMap();
    GXTexCoordID rampCoord = (GXTexCoordID)state.AddProjectedCoord();
    GXTexCoordID depthCoord = (GXTexCoordID)state.AddProjectedCoord();
    int rampMatrix = GX_PTTEXMTX0 + rampMap * 3;
    int depthMatrix = rampMatrix + 3;
    GXSetTevSwapModeTable(rampSwap, GX_CH_RED, GX_CH_ALPHA, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(depthSwap, GX_CH_ALPHA, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);

    Color color = RenderConfig::Order()->GetShadowParams().mColor;
    GXColor shadowColor = color;
    int mode = RenderConfig::Order()->GetShadowParams().mMode;
    Scene* scene = RenderManager::Order()->GetScene();
    if (scene->mHasShadow != 0) {
        shadowColor = scene->GetShadow().mColor;
        mode = scene->GetShadow().mMode;
    }
    if (RenderConfig::Order()->mShadowDebug != 0) {
        const GXColor red = {255, 0, 0, 255};
        shadowColor = red;
    }
    GXSetTevKColor(konst, shadowColor);
    GXSetTexCoordGen2(rampCoord, GX_TG_MTX3x4, GX_TG_POS, GX_PNMTX0, GX_FALSE, rampMatrix);
    GXSetTexCoordGen2(depthCoord, GX_TG_MTX3x4, GX_TG_POS, GX_PNMTX0, GX_FALSE, depthMatrix);
    GraphicsDevice::Order()->LoadTexObj(&RenderManager::Order()->mDepthRamp, rampMap);
    GraphicsDevice::Order()->LoadTexObj(
        static_cast<LayerShadow*>(RenderManager::Order()->GetLayer(RenderManager::LAYER_SHADOW))->GetDepthTexture(),
        depthMap);
    LayerShadow* layer = static_cast<LayerShadow*>(RenderManager::Order()->GetLayer(RenderManager::LAYER_SHADOW));
    GXLoadTexMtxImm(layer->GetRampMatrix().m, rampMatrix, GX_MTX_3x4);
    GXLoadTexMtxImm(layer->GetDepthMatrix().m, depthMatrix, GX_MTX_3x4);

    GXSetTevOrder(stage0, rampCoord, rampMap, GX_COLOR_NULL);
    GXSetTevColorIn(stage0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
    GXSetTevColorOp(stage0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVREG0);
    GXSetTevSwapMode(stage0, GX_TEV_SWAP0, rampSwap);
    GXSetTevDirect(stage0);
    GXSetTevAlphaIn(stage0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
    GXSetTevAlphaOp(stage0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);

    GXSetTevOrder(stage1, depthCoord, depthMap, GX_COLOR_NULL);
    GXSetTevColorIn(stage1, GX_CC_C0, GX_CC_TEXC, GX_CC_ONE, GX_CC_ZERO);
    GXSetTevColorOp(stage1, GX_TEV_COMP_GR16_GT, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVREG1);
    GXSetTevSwapMode(stage1, GX_TEV_SWAP0, depthSwap);
    GXSetTevDirect(stage1);
    GXSetTevAlphaIn(stage1, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
    GXSetTevAlphaOp(stage1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);

    if (RenderConfig::Order()->mShadowDebug != 0) {
        GXSetTevKColorSel(stage2, konstSel);
        GXSetTevOrder(stage2, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
        GXSetTevColorIn(stage2, GX_CC_CPREV, GX_CC_KONST, GX_CC_C1, GX_CC_ZERO);
        GXSetTevColorOp(stage2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevSwapMode(stage2, GX_TEV_SWAP0, GX_TEV_SWAP0);
        GXSetTevDirect(stage2);
        GXSetTevAlphaIn(stage2, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
        GXSetTevAlphaOp(stage2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    } else if (mode == 1) {
        GXSetTevKColorSel(stage2, konstSel);
        GXSetTevOrder(stage2, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
        GXSetTevColorIn(stage2, GX_CC_ZERO, GX_CC_KONST, GX_CC_CPREV, GX_CC_CPREV);
        GXSetTevColorOp(stage2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVREG0);
        GXSetTevSwapMode(stage2, GX_TEV_SWAP0, GX_TEV_SWAP0);
        GXSetTevDirect(stage2);
        GXSetTevAlphaIn(stage2, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
        GXSetTevAlphaOp(stage2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);

        GXSetTevOrder(stage3, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
        GXSetTevColorIn(stage3, GX_CC_CPREV, GX_CC_C0, GX_CC_C1, GX_CC_ZERO);
        GXSetTevColorOp(stage3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevSwapMode(stage3, GX_TEV_SWAP0, GX_TEV_SWAP0);
        GXSetTevDirect(stage3);
        GXSetTevAlphaIn(stage3, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
        GXSetTevAlphaOp(stage3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    } else {
        GXSetTevKColorSel(stage2, konstSel);
        GXSetTevOrder(stage2, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
        GXSetTevColorIn(stage2, GX_CC_ZERO, GX_CC_KONST, GX_CC_CPREV, GX_CC_ZERO);
        GXSetTevColorOp(stage2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVREG0);
        GXSetTevSwapMode(stage2, GX_TEV_SWAP0, GX_TEV_SWAP0);
        GXSetTevDirect(stage2);
        GXSetTevAlphaIn(stage2, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
        GXSetTevAlphaOp(stage2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);

        GXSetTevOrder(stage3, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
        GXSetTevColorIn(stage3, GX_CC_CPREV, GX_CC_C0, GX_CC_C1, GX_CC_ZERO);
        GXSetTevColorOp(stage3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevSwapMode(stage3, GX_TEV_SWAP0, GX_TEV_SWAP0);
        GXSetTevDirect(stage3);
        GXSetTevAlphaIn(stage3, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
        GXSetTevAlphaOp(stage3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    }
}

static inline Matrix3x4 GetNormalMatrix(const Matrix3x4& matrix) {
    Matrix3x4 result;
    PSMTXInvXpose(matrix.m, result.m);
    result.ClearTranslation();
    return result;
}

// 0x800742C8: adds a projected shadow that ends at the side of an object that is turned away from the light.
void AddProjectedShadowStages(TevState& state, int flags) {
    GXTevStageID stage0 = (GXTevStageID)state.AddStage();
    GXTevStageID stage1 = (GXTevStageID)state.AddStage();
    GXTevStageID stage2 = (GXTevStageID)state.AddStage();
    GXTexMapID shadowMap = (GXTexMapID)state.AddTexMap();
    GXTexMapID rampMap = (GXTexMapID)state.AddTexMap();
    GXTexCoordID shadowCoord = (GXTexCoordID)state.AddProjectedCoord();
    GXTexCoordID rampCoord = (GXTexCoordID)state.AddCalcCoord();
    int shadowMatrix = GX_PTTEXMTX0 + shadowMap * 3;
    int rampMatrix = shadowMatrix + 3;

    Color color = RenderConfig::Order()->GetShadowParams().mColor;
    GXColor shadowColor = color;
    int mode = RenderConfig::Order()->GetShadowParams().mMode;
    Scene* scene = RenderManager::Order()->mScene;
    if (scene->mHasShadow != 0) {
        shadowColor = scene->GetShadow().mColor;
        mode = scene->GetShadow().mMode;
    }
    if (RenderConfig::Order()->mShadowDebug != 0) {
        const GXColor red = {255, 0, 0, 255};
        shadowColor = red;
    }
    GXSetTexCoordGen2(shadowCoord, GX_TG_MTX3x4, GX_TG_POS, GX_PNMTX0, GX_FALSE, shadowMatrix);
    GXSetTexCoordGen2(rampCoord, GX_TG_MTX3x4, GX_TG_NRM, GX_PNMTX1, GX_FALSE, rampMatrix);
    GraphicsDevice::Order()->LoadTexObj(
        static_cast<LayerShadow*>(RenderManager::instance_->GetLayer(RenderManager::LAYER_SHADOW))->GetShadowTexture(),
        shadowMap);
    GraphicsDevice::Order()->LoadTexObj(&RenderManager::instance_->mRampTexObj, rampMap);

    RenderManager* manager = RenderManager::Order();
    Matrix3x4 projection;
    projection.SetIdentity();
    CalcLightOrtho(projection, manager->mShadowCamera.GetTop(), manager->mShadowCamera.GetBottom(),
                   manager->mShadowCamera.GetLeft(), manager->mShadowCamera.GetRight(), 0.5f, -0.5f, 0.5f, 0.5f);
    static Matrix3x4 sNormalToRamp = Matrix3x4::GetZero();
    sNormalToRamp.m[0][2] = 1.0f;
    sNormalToRamp.m[0][3] = 1.0f;
    Matrix3x4 inverseView = GetRotationMatrix(manager->GetCamera().GetInverseViewMtx());
    Matrix3x4 lightView = GetNormalMatrix(manager->mShadowCamera.GetViewMtx());
    Matrix3x4 normalToRamp = sNormalToRamp * (lightView * inverseView);
    Matrix3x4 toShadow = projection * (manager->mShadowCamera.GetViewMtx() * manager->GetCamera().GetInverseViewMtx());
    GXLoadTexMtxImm(toShadow.m, shadowMatrix, GX_MTX_3x4);
    GXLoadTexMtxImm(normalToRamp.m, rampMatrix, GX_MTX_3x4);

    GXSetTevOrder(stage0, shadowCoord, shadowMap, GX_COLOR_NULL);
    GXSetTevColorIn(stage0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
    GXSetTevColorOp(stage0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVREG0);
    GXSetTevSwapMode(stage0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevDirect(stage0);
    GXSetTevAlphaIn(stage0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
    GXSetTevAlphaOp(stage0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);

    GXSetTevOrder(stage1, rampCoord, rampMap, GX_COLOR_NULL);
    GXSetTevColorIn(stage1, GX_CC_ZERO, GX_CC_TEXC, GX_CC_C0, GX_CC_ZERO);
    GXSetTevColorOp(stage1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVREG0);
    GXSetTevSwapMode(stage1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevDirect(stage1);
    GXSetTevAlphaIn(stage1, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
    GXSetTevAlphaOp(stage1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);

    GXSetTevOrder(stage2, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    if (mode == 1) {
        GXSetTevColorIn(stage2, GX_CC_CPREV, GX_CC_ZERO, GX_CC_ZERO, GX_CC_C0);
    } else {
        GXSetTevColorIn(stage2, GX_CC_CPREV, GX_CC_ZERO, GX_CC_C0, GX_CC_ZERO);
    }
    GXSetTevColorOp(stage2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevSwapMode(stage2, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevDirect(stage2);
    GXSetTevAlphaIn(stage2, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
    GXSetTevAlphaOp(stage2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
}

// 0x800748D8: adds a projected shadow in one stage.
void AddSimpleShadowStage(TevState& state, int flags) {
    GXTevStageID stage = (GXTevStageID)state.AddStage();
    GXTexMapID map = (GXTexMapID)state.AddTexMap();
    GXTexCoordID coord = (GXTexCoordID)state.AddProjectedCoord();
    int matrixId = GX_PTTEXMTX0 + map * 3;
    GXSetTexCoordGen2(coord, GX_TG_MTX3x4, GX_TG_POS, GX_PNMTX0, GX_FALSE, matrixId);
    GraphicsDevice::Order()->LoadTexObj(
        static_cast<LayerShadow*>(RenderManager::Order()->GetLayer(RenderManager::LAYER_SHADOW))->GetShadowTexture(),
        map);

    RenderManager* manager = RenderManager::Order();
    Matrix3x4 projection;
    projection.SetIdentity();
    CalcLightOrtho(projection, manager->mShadowCamera.GetTop(), manager->mShadowCamera.GetBottom(),
                   manager->mShadowCamera.GetLeft(), manager->mShadowCamera.GetRight(), 0.5f, -0.5f, 0.5f, 0.5f);
    Matrix3x4 matrix = projection * (manager->mShadowCamera.GetViewMtx() * manager->GetCamera().GetInverseViewMtx());
    GXLoadTexMtxImm(matrix.m, matrixId, GX_MTX_3x4);

    int mode = RenderConfig::Order()->GetShadowParams().mMode;
    Scene* scene = RenderManager::Order()->GetScene();
    if (scene->mHasShadow != 0) {
        mode = scene->GetShadow().mMode;
    }
    GXSetTevOrder(stage, coord, map, GX_COLOR_NULL);
    if (mode == 1) {
        GXSetTevColorIn(stage, GX_CC_CPREV, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
    } else {
        GXSetTevColorIn(stage, GX_CC_CPREV, GX_CC_ZERO, GX_CC_TEXC, GX_CC_ZERO);
    }
    GXSetTevColorOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevSwapMode(stage, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevDirect(stage);
    GXSetTevAlphaIn(stage, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
    GXSetTevAlphaOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
}

// 0x80074B24: mixes the result with a projected texture, the one of petrified characters if there is no other.
void AddProjectionStages(TevState& state, const TextureProjectEffect* projection, int flags) {
    GXTevStageID stage0 = (GXTevStageID)state.AddStage();
    GXTevStageID stage1 = (GXTevStageID)state.AddStage();
    GXTexMapID map = (GXTexMapID)state.AddTexMap();
    GXTexCoordID coord = (GXTexCoordID)state.AddProjectedCoord();
    int matrixId = GX_PTTEXMTX0 + map * 3;
    GXSetTexCoordGen2(coord, GX_TG_MTX3x4, GX_TG_POS, GX_PNMTX0, GX_FALSE, matrixId);

    const Texture* texture = projection->mTexture;
    if (texture == 0) {
        static Texture sPetrify;
        if (!sPetrify.IsValid()) {
            sPetrify.LoadRequestWait("sys_petrify.texture");
            sPetrify.SetWrap(GX_REPEAT, GX_CLAMP);
        }
        texture = &sPetrify;
    }
    GraphicsDevice::Order()->SetTexture(map, texture);

    const Camera& camera = RenderManager::Order()->GetCamera();
    Matrix3x4 light;
    light.SetIdentity();
    CalcLightOrtho(light, projection->mCamera.GetTop(), projection->mCamera.GetBottom(),
                   projection->mCamera.GetLeft(), projection->mCamera.GetRight(), 0.5f, -0.5f, 0.5f, 0.5f);
    Matrix3x4 matrix = light * (projection->mCamera.GetViewMtx() * camera.GetInverseViewMtx());
    GXLoadTexMtxImm(matrix.m, matrixId, GX_MTX_3x4);

    GXSetTevOrder(stage0, coord, map, GX_COLOR0A0);
    GXSetTevColorIn(stage0, GX_CC_ZERO, GX_CC_RASC, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevColorOp(stage0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVREG2);
    GXSetTevSwapMode(stage0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevDirect(stage0);
    GXSetTevAlphaIn(stage0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_TEXA);
    GXSetTevAlphaOp(stage0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVREG2);

    GXSetTevOrder(stage1, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevColorIn(stage1, GX_CC_CPREV, GX_CC_C2, GX_CC_A2, GX_CC_ZERO);
    GXSetTevColorOp(stage1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevSwapMode(stage1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevDirect(stage1);
    if (projection->mFlags & TextureProjectEffect::FLAG_REPLACE_COLOR) {
        GXSetTevColorIn(stage1, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV);
        GXSetTevAlphaIn(stage1, GX_CA_ZERO, GX_CA_APREV, GX_CA_A2, GX_CA_ZERO);
    } else {
        GXSetTevAlphaIn(stage1, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
    }
    GXSetTevAlphaOp(stage1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
}

void GraphicsDevice::SetMaterialStages(const MaterialChunk* material, int flags, CoverageMap* coverageMap,
                                       CoverageMap* cloudMap, const TextureProjectEffect* projection) {
    // Local statics and the sum in CanAdd as in the public decompilation of the European version
    // (TheSoraHD/TheLastStoryDecomp, CC0).
    static CoverageMap* sCoverageMap;  // 0x8087EEE8: arguments of the last call
    static CoverageMap* sCloudMap;  // 0x8087EEEC
    if (RenderConfig::Order()->mDeltaShader != 0 && mMaterial != 0 && mMaterial == material &&
        mMaterialFlags == flags && ((flags & MATERIAL_FLAG_CLOUDS) == 0 || sCloudMap == cloudMap) &&
        ((flags & MATERIAL_FLAG_COVERAGE) == 0 || sCoverageMap == coverageMap) &&
        (projection == 0 || (flags & MATERIAL_FLAG_PROJECTION) == 0 || mProjection == projection)) {
        return;
    }
    mMaterial = material;
    mMaterialFlags = flags;
    sCoverageMap = coverageMap;
    sCloudMap = cloudMap;
    mProjection = projection;
    if (material == 0) {
        sCoverageMap = 0;
        sCloudMap = 0;
        return;
    }

    int fixedCoords = flags & MATERIAL_FLAG_FIXED_COORDS;
    GXSetTevKColor(GX_KCOLOR3, material->mKonstColors[3]);

    // Number of the coordinates that GX makes. Fixed coordinates begin at 0, 4 and 6.
    GXTexCoordID coords[GX_MAX_TEXCOORD];
    bool isUsed[GX_MAX_TEXCOORD];
    for (int i = 0; i < GX_MAX_TEXCOORD; i++) {
        isUsed[i] = false;
        coords[i] = GX_TEXCOORD_NULL;
    }
    if (fixedCoords != 0) {
        int modelCoord = 0;
        int calcCoord = 4;
        int projectedCoord = 6;
        for (int i = 0; i < material->mTexCoordNum; i++) {
            switch (material->mTexMatrices[i]->mMappingType) {
            case TEX_MATRIX_MAPPING_MODEL:
                isUsed[modelCoord] = true;
                coords[i] = (GXTexCoordID)modelCoord++;
                break;
            case TEX_MATRIX_MAPPING_ENVIRONMENT:
            case TEX_MATRIX_MAPPING_LIGHT:
            case TEX_MATRIX_MAPPING_HALF_VECTOR:
                isUsed[calcCoord] = true;
                coords[i] = (GXTexCoordID)calcCoord++;
                break;
            case TEX_MATRIX_MAPPING_CAMERA:
                isUsed[projectedCoord] = true;
                coords[i] = (GXTexCoordID)projectedCoord++;
                break;
            }
        }
        int num;
        for (num = GX_MAX_TEXCOORD; num > 0; num--) {
            if (isUsed[num - 1]) {
                break;
            }
        }
    } else {
        for (int i = 0; i < material->mTexCoordNum; i++) {
            coords[i] = (GXTexCoordID)i;
        }
    }

    int matrixId = GX_PTTEXMTX0;
    for (int i = 0; i < material->mTexCoordNum; i++) {
        MaterialTextureMatrix matrix = *material->mTexMatrices[i];
        MaterialTextureCoord gen = *material->mTexCoords[i];
        switch (matrix.mMappingType) {
        case TEX_MATRIX_MAPPING_MODEL:
            if (fixedCoords == 0) {
                GXSetTexCoordGen2(coords[i], gen.mType, gen.mSource, gen.mMatrix, GX_FALSE,
                                  GX_PTIDENTITY);
            } else {
                GXSetTexCoordGen2(coords[i], gen.mType, gen.mSource, GX_IDENTITY, GX_FALSE,
                                  matrixId);
                matrixId += 3;
            }
            break;
        case TEX_MATRIX_MAPPING_ENVIRONMENT:
        case TEX_MATRIX_MAPPING_LIGHT:
        case TEX_MATRIX_MAPPING_HALF_VECTOR:
        case TEX_MATRIX_MAPPING_CAMERA:
            GXSetTexCoordGen2(coords[i], gen.mType, gen.mSource, gen.mMatrix,
                              matrix.mMappingType != TEX_MATRIX_MAPPING_CAMERA, matrixId);
            matrixId += 3;
            break;
        }
    }

    GXSetNumChans(material->mChannelNum / 2);
    GXSetNumIndStages(material->mIndCount);
    if (material->mIndCount > 0) {
        for (int i = 0; i < material->mIndCount; i++) {
            MaterialIndirectStage ind = material->mIndStages[i];
            GXSetIndTexOrder((GXIndTexStageID)i, coords[ind.mTexCoord], ind.mTexture);
            GXSetIndTexCoordScale((GXIndTexStageID)i, ind.mScaleS, ind.mScaleT);
        }
    }
    for (int i = 0; i < 3; i++) {
        GXSetTevSwapModeTable((GXTevSwapSel)i, (GXTevColorChan)material->mSwapTables[i][0],
                              (GXTevColorChan)material->mSwapTables[i][1], (GXTevColorChan)material->mSwapTables[i][2],
                              (GXTevColorChan)material->mSwapTables[i][3]);
    }

    for (int i = 0; i < material->mStageNum; i++) {
        TEVStage stage = material->mStages[i];
        GXTevStageID stageId = (GXTevStageID)i;
        GXChannelID channel = GX_COLOR_NULL;
        switch (stage.mRasterOrder) {
        case TEV_RASTER_ORDER_NONE:
            channel = GX_COLOR_NULL;
            break;
        case TEV_RASTER_ORDER_COLOR0:
            channel = GX_COLOR0A0;
            break;
        case TEV_RASTER_ORDER_COLOR1:
            channel = GX_COLOR1A1;
            break;
        case TEV_RASTER_ORDER_ZERO:
            channel = GX_COLOR_ZERO;
            break;
        }
        if (stage.mTexMap == GX_TEXMAP_NULL || stage.mTexCoord == GX_TEXCOORD_NULL) {
            GXSetTevOrder(stageId, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, channel);
        } else {
            GXSetTevOrder(stageId, coords[stage.mTexCoord], stage.mTexMap, channel);
        }
        GXSetTevSwapMode(stageId, stage.mRasSwap, stage.mTexSwap);
        GXSetTevColorIn(stageId, stage.mColor.mIn[0], stage.mColor.mIn[1],
                        stage.mColor.mIn[2], stage.mColor.mIn[3]);
        GXSetTevKColorSel(stageId, stage.mColor.mKonstSel);
        GXSetTevColorOp(stageId, stage.mColor.mOp, stage.mColor.mBias,
                        stage.mColor.mScale, stage.mColor.mClamp, stage.mColor.mReg);
        GXSetTevAlphaIn(stageId, stage.mAlpha.mIn[0], stage.mAlpha.mIn[1],
                        stage.mAlpha.mIn[2], stage.mAlpha.mIn[3]);
        GXSetTevKAlphaSel(stageId, stage.mAlpha.mKonstSel);
        GXSetTevAlphaOp(stageId, stage.mAlpha.mOp, stage.mAlpha.mBias,
                        stage.mAlpha.mScale, stage.mAlpha.mClamp, stage.mAlpha.mReg);
        GXSetTevIndirect(stageId, stage.mIndirect.mStage, stage.mIndirect.mFormat,
                         stage.mIndirect.mBias, stage.mIndirect.mMatrix,
                         stage.mIndirect.mWrapS, stage.mIndirect.mWrapT,
                         stage.mIndirect.mAddPrev, stage.mIndirect.mUtcLod,
                         stage.mIndirect.mAlphaSel);
    }

    TevState state(material, fixedCoords);
    if (flags & ~MATERIAL_FLAG_FIXED_COORDS) {
        if (projection != 0 && (flags & MATERIAL_FLAG_PROJECTION)) {
            if (state.CanAdd(TEV_EFFECT_PROJECTION)) {
                AddProjectionStages(state, projection, mMaterialFlags);
            } else {
                mMaterialFlags &= ~MATERIAL_FLAG_PROJECTION;
            }
        }
        if (flags & MATERIAL_FLAG_DEPTH_SHADOW) {
            if (state.CanAdd(TEV_EFFECT_DEPTH_SHADOW)) {
                AddDepthShadowStages(state, mMaterialFlags);
            } else {
                mMaterialFlags &= ~MATERIAL_FLAG_DEPTH_SHADOW;
            }
        } else if (flags & MATERIAL_FLAG_PROJECTED_SHADOW) {
            int effect = RenderConfig::Order()->mSimpleProject != 0 ? TEV_EFFECT_SIMPLE_SHADOW
                                                                          : TEV_EFFECT_RAMP_SHADOW;
            if (state.CanAdd(effect)) {
                if (effect == TEV_EFFECT_SIMPLE_SHADOW) {
                    AddSimpleShadowStage(state, mMaterialFlags);
                } else {
                    AddProjectedShadowStages(state, mMaterialFlags);
                }
            } else {
                mMaterialFlags &= ~MATERIAL_FLAG_PROJECTED_SHADOW;
            }
        }
        if (flags & MATERIAL_FLAG_COVERAGE) {
            if (sCoverageMap != 0 && state.CanAdd(TEV_EFFECT_LIGHT)) {
                AddCoverageStage(state, mMaterialFlags, sCoverageMap);
            } else {
                mMaterialFlags &= ~MATERIAL_FLAG_COVERAGE;
            }
        }
        if (flags & MATERIAL_FLAG_CLOUDS) {
            if (sCloudMap != 0 && state.CanAdd(TEV_EFFECT_LIGHT)) {
                AddCoverageStage(state, mMaterialFlags, sCloudMap);
            } else {
                mMaterialFlags &= ~MATERIAL_FLAG_CLOUDS;
            }
        }
    }
    GXSetNumTexGens(state.GetTexCoordNum());
    GXSetNumTevStages(state.mStageNum);
}

void GraphicsDevice::ResetViewport() {
    SetViewport(0, 0, mWidth, mHeight);
}

void GraphicsDevice::SetViewport(int x, int y, int width, int height) {
    mViewportX = x;
    mViewportY = y;
    mViewportWidth = width;
    mViewportHeight = height;
    // The casts of the offset change no value; they are inferred from the registers, which need them for x and y.
    GXSetViewport((float)mOffset.x + mViewportX, (float)mOffset.y + mViewportY, mViewportWidth + (float)mOffset.x,
                  mViewportHeight + (float)mOffset.y, 0.0f, 1.0f);
    GXSetScissor((float)mOffset.x + mViewportX, (float)mOffset.y + mViewportY, mViewportWidth + (float)mOffset.x,
                 mViewportHeight + (float)mOffset.y);
}

void GraphicsDevice::SetScissor(int x, int y, int width, int height) {
    GXSetScissor(x, y, width, height);
}

void GraphicsDevice::ResetScissor() {
    GXSetScissor(mViewportX, mViewportY, mViewportWidth, mViewportHeight);
}

int GraphicsDevice::GetPrimitiveNum(int numVertices, int primitive) {
    switch (primitive) {
    case GX_POINTS:
        return numVertices;
    case GX_LINES:
        return numVertices / 2;
    case GX_LINESTRIP:
        return numVertices - 1;
    case GX_TRIANGLES:
        return numVertices / 3;
    case GX_TRIANGLESTRIP:
    case GX_TRIANGLEFAN:
        return numVertices - 2;
    case GX_QUADS:
        return numVertices / 4;
    }
    return 0;
}

void GraphicsDevice::SetCopyFilter(int enable) {
    if (enable != 0) {
        GXSetCopyFilter(mRenderMode.aa, mRenderMode.sample_pattern, GX_TRUE, mRenderMode.vfilter);
    } else {
        GXSetCopyFilter(GX_FALSE, 0, GX_FALSE, 0);
    }
}

static const GXCompare sCompares[] = {GX_NEVER,   GX_LESS,   GX_LEQUAL, GX_EQUAL,
                                      GX_GREATER, GX_GEQUAL, GX_NEQUAL, GX_ALWAYS};
static const GXBlendFactor sBlendFactors[] = {GX_BL_ZERO,     GX_BL_ONE,         GX_BL_SRCCLR,   GX_BL_INVSRCCLR,
                                              GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_BL_DSTALPHA, GX_BL_INVDSTALPHA,
                                              GX_BL_DSTCLR,   GX_BL_INVDSTCLR};
static const GXCullMode sCullModes[] = {GX_CULL_NONE, GX_CULL_BACK, GX_CULL_FRONT};

void GraphicsDevice::ApplyRenderStates() {
    for (int i = 0; i < STATE_TYPE_NUM; i++) {
        if ((mChanged.mBits & (1 << i)) == 0) {
            continue;
        }
        switch (i) {
        case STATE_TYPE_ALPHA_TEST:
        case STATE_TYPE_ALPHA_FUNC:
        case STATE_TYPE_ALPHA_REF:
            if (mState.mAlphaTest) {
                GXSetAlphaCompare(sCompares[mState.mAlphaFunc], mState.mAlphaRef, GX_AOP_AND, GX_ALWAYS, 0);
                GXSetZCompLoc(GX_FALSE);
            } else {
                GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0);
                GXSetZCompLoc(GX_TRUE);
            }
            mChanged.mBits &= ~(1 << STATE_TYPE_ALPHA_TEST);
            mChanged.mBits &= ~(1 << STATE_TYPE_ALPHA_FUNC);
            mChanged.mBits &= ~(1 << STATE_TYPE_ALPHA_REF);
            break;
        case STATE_TYPE_BLEND:
        case STATE_TYPE_BLEND_SRC:
        case STATE_TYPE_BLEND_DST:
            if (mState.mBlend) {
                GXSetBlendMode(GX_BM_BLEND, sBlendFactors[mState.mBlendSrc], sBlendFactors[mState.mBlendDst],
                               GX_LO_SET);
            } else {
                GXSetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
            }
            mChanged.mBits &= ~(1 << STATE_TYPE_BLEND);
            mChanged.mBits &= ~(1 << STATE_TYPE_BLEND_SRC);
            mChanged.mBits &= ~(1 << STATE_TYPE_BLEND_DST);
            break;
        case STATE_TYPE_CULL_BACK:
            GXSetCullMode(sCullModes[mState.mCullBack]);
            break;
        case STATE_TYPE_FOG:
            break;
        case STATE_TYPE_DEPTH_TEST:
        case STATE_TYPE_DEPTH_FUNC:
        case STATE_TYPE_DEPTH_WRITE:
            ::GXSetZMode(mState.mDepthTest, sCompares[mState.mDepthFunc], mState.mDepthWrite);
            // The layer of the layouts that are placed in the world
            if (RenderManager::instance_ != 0 && RenderManager::instance_->GetLayerNo() == RenderManager::LAYER_3D_DEBUG) {
                tns::depth_tie::set(!mState.mDepthWrite);
            }
            mChanged.mBits &= ~(1 << STATE_TYPE_DEPTH_TEST);
            mChanged.mBits &= ~(1 << STATE_TYPE_DEPTH_FUNC);
            mChanged.mBits &= ~(1 << STATE_TYPE_DEPTH_WRITE);
            break;
        case STATE_TYPE_UPDATE:
            GXSetAlphaUpdate(mState.mUpdate & StateBlock::UPDATE_ALPHA);
            GXSetColorUpdate((mState.mUpdate & StateBlock::UPDATE_COLOR) != 0);
            break;
        }
    }
    mOldState = mState;
    mChanged.mBits = 0;
}

void GraphicsDevice::SetTexture(int map, const Texture* texture) {
    const GXTexObj* object = 0;
    if (texture != 0) {
        object = &texture->mTexObj;
    }
    LoadTexObj(object, map);
}

void GraphicsDevice::LoadTexObj(const GXTexObj* texture, int map) {
    if (mTextures[map] != texture) {
        mTextures[map] = texture;
        // Inferred: the member is read back, the registers of the functions that inline this ask for it.
        if (mTextures[map] != 0) {
            GXLoadTexObj(mTextures[map], (GXTexMapID)map);
        }
    }
}

void GraphicsDevice::SetLight(int index, const Light* light) {
    if (mLights[index] == light) {
        return;
    }
    mLights[index] = light;
    if (light == 0) {
        return;
    }
    const Matrix3x4& view = RenderManager::Order()->GetCamera().mViewMtx;
    if (index == 0) {
        Vector3 position(0.0f, 0.0f, 0.0f);
        Vector3 direction(4.0f, 4.0f, 4.0f);
        direction.Normalize();
        Vector3 lightDirection = light->GetDirection();
        const GXColor white = {255, 255, 255, 255};
        Vector3 farPosition = -lightDirection * 1000000.0f;
        position = farPosition * view;
        direction = -lightDirection;
        direction.Normalize();

        GXLightObj diffuse;
        GXLightObj highlight;
        GXInitLightColor(&diffuse, (GXColor)light->GetColor());
        GXInitLightPos(&diffuse, position.x, position.y, position.z);
        GXInitLightAttn(&diffuse, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
        GXInitLightDistAttn(&diffuse, 1.0f, 0.07f, GX_DA_OFF);
        GXLoadLightObjImm(&diffuse, GX_LIGHT0);

        Matrix3x4 normalMatrix = GetRotationMatrix(view);
        normalMatrix.Invert();
        normalMatrix.Transpose();
        direction.Transform(normalMatrix);
        direction.Normalize();
        GXInitLightColor(&highlight, white);
        GXInitSpecularDir(&highlight, -direction.x, -direction.y, -direction.z);
        GXInitLightAttn(&highlight, 0.0f, 0.0f, 1.0f, 8.0f, 0.0f, -7.0f);
        GXLoadLightObjImm(&highlight, GX_LIGHT1);
    } else {
        GXLightObj object;
        light->CreateLightObj(&object, view);
        GXLoadLightObjImm(&object, (GXLightID)(1 << index));
    }
}

void GraphicsDevice::SetRenderState(StateType type, int value) {
    switch (type) {
    case STATE_TYPE_ALPHA_TEST:
        mState.mAlphaTest = value;
        break;
    case STATE_TYPE_ALPHA_FUNC:
        mState.mAlphaFunc = value;
        break;
    case STATE_TYPE_ALPHA_REF:
        mState.mAlphaRef = value;
        break;
    case STATE_TYPE_BLEND:
        mState.mBlend = value;
        break;
    case STATE_TYPE_BLEND_SRC:
        mState.mBlendSrc = value;
        break;
    case STATE_TYPE_BLEND_DST:
        mState.mBlendDst = value;
        break;
    case STATE_TYPE_CULL_BACK:
        // BUG: the member has one bit, 2 (the front) becomes 0 (no culling).
        mState.mCullBack = value;
        break;
    case STATE_TYPE_FOG:
        mState.mFog = value;
        break;
    case STATE_TYPE_DEPTH_TEST:
        mState.mDepthTest = value;
        break;
    case STATE_TYPE_DEPTH_FUNC:
        mState.mDepthFunc = value;
        break;
    case STATE_TYPE_DEPTH_WRITE:
        mState.mDepthWrite = value;
        break;
    case STATE_TYPE_UPDATE:
        mState.mUpdate = value;
        break;
    }
    mChanged.mBits |= GetChange(mOldState, mState, type);
}

void GraphicsDevice::SetRenderStates(const StateBlock& state) {
    mState = state;
    StateDirtyFlags changed;
    changed.mBits |= GetChange(mOldState, mState, STATE_TYPE_ALPHA_TEST);
    changed.mBits |= GetChange(mOldState, mState, STATE_TYPE_ALPHA_FUNC);
    changed.mBits |= GetChange(mOldState, mState, STATE_TYPE_ALPHA_REF);
    changed.mBits |= GetChange(mOldState, mState, STATE_TYPE_BLEND);
    changed.mBits |= GetChange(mOldState, mState, STATE_TYPE_BLEND_SRC);
    changed.mBits |= GetChange(mOldState, mState, STATE_TYPE_BLEND_DST);
    changed.mBits |= GetChange(mOldState, mState, STATE_TYPE_CULL_BACK);
    changed.mBits |= GetChange(mOldState, mState, STATE_TYPE_FOG);
    changed.mBits |= GetChange(mOldState, mState, STATE_TYPE_DEPTH_TEST);
    changed.mBits |= GetChange(mOldState, mState, STATE_TYPE_DEPTH_FUNC);
    changed.mBits |= GetChange(mOldState, mState, STATE_TYPE_DEPTH_WRITE);
    changed.mBits |= GetChange(mOldState, mState, STATE_TYPE_UPDATE);
    mChanged = changed;
}

void GraphicsDevice::SetVertexDescriptor(const VertexDescriptor* descriptor) {
    if (descriptor == 0) {
        mDescriptor = descriptor;
        return;
    }
    if (mDescriptor != descriptor) {
        mDescriptor = descriptor;
        GXClearVtxDesc();
        GXSetVtxDescv(descriptor->mTypes);
        GXSetVtxAttrFmtv(GX_VTXFMT0, descriptor->mFormats);
    }
}

int GraphicsDevice::AddVertexDescriptor(const VertexDescriptor& descriptor) {
    int index = 0x100;
    for (int i = 0; i < 0x100; i++) {
        if (index == 0x100 && mDescriptors[i].mDescriptor == 0) {
            index = i;
        }
        if (mDescriptors[i].mDescriptor != 0 && descriptor.IsSame(mDescriptors[i].mDescriptor) != 0) {
            mDescriptors[i].mCount++;
            return i;
        }
    }
    // BUG: index is still 0x100, behind the table, if no place was free.
    mDescriptors[index].mDescriptor = new (MEMORY_TAG_6, "", "", 0) VertexDescriptor(descriptor);
    mDescriptors[index].mCount = 1;
    return index;
}

void GraphicsDevice::ReleaseVertexDescriptor(int index) {
    if (--mDescriptors[index].mCount <= 0) {
        delete mDescriptors[index].mDescriptor;
        mDescriptors[index].mDescriptor = 0;
    }
}

GXTexRegion* GraphicsDevice::GetTexRegion(const GXTexObj* texture, GXTexMapID map) {
    return instance_->mTextureCache->GetEntry(texture, map);
}

float GraphicsDevice::GetAspect() const {
    return (mIsWide != 0 ? 16.0f / 9.0f : 4.0f / 3.0f) * ((float)mRenderMode.efbHeight / (float)mRenderMode.xfbHeight);
}

}  // namespace atn
