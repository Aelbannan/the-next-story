#include "atn/PostFxGodRay.h"

#include "atn/DrawHelper.h"
#include "atn/GraphicsDevice.h"
#include "atn/MathUtil.h"
#include "atn/MatrixUtil.h"
#include "atn/PostFxManager.h"
#include "atn/RenderManager.h"
#include "atn/Scene.h"
#include "tns/frame_rate.hpp"
#include "atn/Sphere.h"

#include <algorithm>
#include <math.h>
#include <revolution/GX.h>

namespace atn {

// Copies the texture and stretches it away from a point. The scale of the offsets is that of the radial texture.
static void StretchTexture(GXTexObj* source, unsigned char* destination, int width, int height, int format, float x,
                           float y, float offsetX, float offsetY, float scale) {  // 0x800AE568, name descriptive
    static Texture sRadial;
    if (!sRadial.IsValid()) {
        sRadial.LoadRequestWait("common/radial.texture");
    }
    GXInvalidateTexAll();
    float texelWidth = 1.0f / width;
    float texelHeight = 1.0f / height;
    GXSetNumTevStages(4);
    GXSetNumChans(1);
    GXSetNumIndStages(3);
    GXSetIndTexOrder(GX_INDTEXSTAGE0, GX_TEXCOORD1, GX_TEXMAP1);
    GXSetIndTexCoordScale(GX_INDTEXSTAGE0, GX_ITS_1, GX_ITS_1);
    GXSetTevIndWarp(GX_TEVSTAGE1, GX_INDTEXSTAGE0, GX_TRUE, GX_FALSE, GX_ITM_0);
    GXSetIndTexOrder(GX_INDTEXSTAGE1, GX_TEXCOORD1, GX_TEXMAP1);
    GXSetIndTexCoordScale(GX_INDTEXSTAGE1, GX_ITS_1, GX_ITS_1);
    GXSetTevIndWarp(GX_TEVSTAGE2, GX_INDTEXSTAGE1, GX_TRUE, GX_FALSE, GX_ITM_1);
    GXSetIndTexOrder(GX_INDTEXSTAGE2, GX_TEXCOORD1, GX_TEXMAP1);
    GXSetIndTexCoordScale(GX_INDTEXSTAGE2, GX_ITS_1, GX_ITS_1);
    GXSetTevIndWarp(GX_TEVSTAGE3, GX_INDTEXSTAGE2, GX_TRUE, GX_FALSE, GX_ITM_2);
    for (int i = 0; i < 3; i++) {
        float indMatrix[2][3];
        indMatrix[0][0] = texelWidth * offsetX * (i + 1);
        indMatrix[0][1] = 0.0f;
        indMatrix[0][2] = 0.0f;
        indMatrix[1][0] = 0.0f;
        indMatrix[1][1] = texelHeight * offsetY * (i + 1);
        indMatrix[1][2] = 0.0f;
        // GX takes values from -1 to 1 and an exponent.
        int exponent = 0;
        bool isFirst = true;
        bool isScaled;
        do {
            isScaled = false;
            float max = indMatrix[0][0];
            for (int row = 0; row < 2; row++) {
                for (int column = 0; column < 3; column++) {
                    max = std::max(max, indMatrix[row][column]);
                }
            }
            if (max >= 1.0f || max < -1.0f) {
                for (int row = 0; row < 2; row++) {
                    for (int column = 0; column < 3; column++) {
                        indMatrix[row][column] *= 0.5f;
                    }
                }
                isScaled = true;
                if (!isFirst) {
                    exponent++;
                }
                isFirst = false;
            }
        } while (isScaled);
        GXSetIndTexMtx((GXIndTexMtxID)(i + GX_ITM_0), indMatrix, exponent);
    }
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumTexGens(2);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX0);
    GXSetTexCoordGen(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX1);
    Matrix3x4 matrix;
    matrix.SetIdentity();
    Matrix3x4 radialMatrix = ScaleMatrix(scale, scale, 1.0f);
    radialMatrix.SetTranslation(0.5f - x * scale, 0.5f - y * scale, 0.0f);
    GXLoadTexMtxImm(matrix.m, GX_TEXMTX0, GX_MTX_2x4);
    GXLoadTexMtxImm(radialMatrix.m, GX_TEXMTX1, GX_MTX_2x4);
    GraphicsDevice::instance_->LoadTexObj(source, 0);
    GraphicsDevice::instance_->LoadTexObj(sRadial.GetTexObj(), 1);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXColor quarter = {0x3F, 0x3F, 0x3F, 0x3F};
    GXSetTevKColor(GX_KCOLOR0, quarter);

    GXSetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevKColorSel(GX_TEVSTAGE1, GX_TEV_KCSEL_K0);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, GX_CC_CPREV);
    GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevKColorSel(GX_TEVSTAGE2, GX_TEV_KCSEL_K0);
    GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevColorIn(GX_TEVSTAGE2, GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, GX_CC_CPREV);
    GXSetTevColorOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE2, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevKColorSel(GX_TEVSTAGE3, GX_TEV_KCSEL_K0);
    GXSetTevSwapMode(GX_TEVSTAGE3, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevColorIn(GX_TEVSTAGE3, GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, GX_CC_CPREV);
    GXSetTevColorOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_FALSE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE3, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_COPY);
    GraphicsDevice::instance_->SetViewport(0, 0, width, height);
    RenderManager::instance_->DrawFullScreen();
    GXSetTexCopySrc(0, 0, width, height);
    GXSetTexCopyDst(width, height, (GXTexFmt)format, GX_FALSE);
    GXCopyTex(destination, GX_FALSE);
    GXPixModeSync();
    GXInvalidateTexAll();
    GXSetTevDirect(GX_TEVSTAGE1);
    GXSetTevDirect(GX_TEVSTAGE2);
    GXSetTevDirect(GX_TEVSTAGE3);
}

// Clears a texture except for its last pixel. The second argument is not used.
static void ClearTexture(Texture* texture, float) {  // 0x800AECD4, name descriptive
    unsigned char* data = texture->mBuffer;
    int height = texture->GetHeight();
    int width = texture->GetWidth();
    for (int i = 0; i < height; i++) {
        for (int j = 0; j < width; j++) {
            data[i * width + j] = 0;
        }
    }
    data[width * height - 1] = 0xFF;
    EncodeTexture(texture->mBuffer, texture->GetFormat(), texture->GetWidth(),
                  texture->GetHeight());
    GXInitTexObj(texture->GetTexObj(), texture->mBuffer, texture->GetWidth(),
                 texture->GetHeight(), texture->GetFormat(), GX_CLAMP, GX_CLAMP,
                 GX_FALSE);
    GXInitTexObjLOD(texture->GetTexObj(), GX_NEAR, GX_NEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
}

PostFxGodRay::PostFxGodRay()
    : mSettings(0), mColor(0.0f, 0.0f, 0.0f, 0.0f), mUnk68(0.0f), mPosition(0.5f, 0.5f), mStrength(0.0f) {
    mDofDepthRamp.Create(256, 256, GX_TF_I8, 1, "DoFDepthRamp");
    ClearTexture(&mDofDepthRamp, mUnk68);
    mSettings = &RenderConfig::instance_->GetGodRay();
}

int PostFxGodRay::IsEnabled() const {
    return mSettings != 0 ? mSettings->mEnabled : 0;
}

void PostFxGodRay::Update() {
    RenderManager* render = RenderManager::Order();
    mSettings = &RenderConfig::Order()->GetGodRay();
    const Scene* scene = render->FindCameraScene();
    if (scene->mHasGodRay != 0) {
        mSettings = &scene->GetGodRay();
    }
    float width = GraphicsDevice::Order()->GetWidth();
    float height = GraphicsDevice::Order()->GetHeight();
    const RenderConfig::GodRay* settings = mSettings;
    switch (settings->mMode) {
    case RenderConfig::GodRay::MODE_POINT: {
        Vector3 position;
        position = settings->mPosition;
        if (settings->mDirectional != 0) {
            Vector3 direction = settings->mPosition;
            if (direction.IsZero()) {
                direction = Vector3(0.0f, 1.0f, 0.0f);
            }
            position = RenderManager::Order()->GetCamera().GetPosition() + direction.GetNormalize() * 800.0f;
        }
        Sphere sphere;
        sphere.mCenter = position;
        sphere.mRadius = settings->mRadius;
        Vector3 screen = RenderManager::Order()->GetFrameBufferPosition(position);
        Vector2 screenPosition;
        screenPosition.x = screen.x / width;
        screenPosition.y = screen.y / height;
        mPosition = screenPosition;
        Vector3 toLight;
        toLight = position - RenderManager::Order()->GetCamera().GetPosition();
        toLight.Normalize();
        Vector3 view;
        view = RenderManager::Order()->GetCamera().GetDirection();
        view.Normalize();
        float dot = toLight.Dot(view);
        if (dot < 0.01) {
            mStrength = 0.0f;
        } else {
            mStrength = dot;
            if (settings->mDebug != 0) {
                float left = Clamp(screen.x - sphere.mRadius, 0.0f, width);
                float top = Clamp(screen.y - sphere.mRadius, 0.0f, height);
                float right = Clamp(screen.x + sphere.mRadius, 0.0f, width);
                float bottom = Clamp(screen.y + sphere.mRadius, 0.0f, height);
                DrawHelper::instance_->DrawD2LineRect(left, top, 0.0f, right - left, bottom - top, 0xFFFF0000);
            }
        }
        break;
    }
    case RenderConfig::GodRay::MODE_DIRECTION: {
        mStrength = 1.0f;
        Vector3 direction = settings->mPosition;
        if (direction.IsZero()) {
            direction = Vector3(0.0f, 1.0f, 0.0f);
        }
        direction.Normalize();
        Matrix3x4 matrix = GetRotationMatrix(RenderManager::Order()->GetCamera().mViewMtx);
        matrix.Invert();
        matrix.Transpose();
        Vector3 view = matrix * direction;
        mPosition = Vector2(view.x, view.y);
        break;
    }
    case RenderConfig::GodRay::MODE_CAMERA: {
        mStrength = 1.0f;
        Vector3 direction = settings->mPosition;
        if (direction.IsZero()) {
            direction = Vector3(0.5f, 0.5f, 0.0f);
        }
        mPosition = Vector2(direction.x, direction.y);
        break;
    }
    }
}

static float sIndScale = 0.5f;  // 0x8087D868
static int sIndExponent = 1;    // 0x8087D86C

void PostFxGodRay::Render(RenderManager* render) {
    GXSetZMode(GX_FALSE, GX_LEQUAL, GX_FALSE);
    const RenderConfig::GodRay* settings = mSettings;
    if (mStrength < 0.05f) {
        return;
    }
    GXInvalidateTexAll();
    int screenWidth = GraphicsDevice::Order()->GetWidth();
    int screenHeight = GraphicsDevice::Order()->GetHeight();
    unsigned char* buffer0;
    int width = screenWidth >> settings->mSizeShift;
    int height = screenHeight >> settings->mSizeShift;
    GXTexFmt format = GX_TF_I8;
    GXTexFmt copyFormat = GX_CTF_R8;
    if (settings->mUseColor != 0) {
        format = GX_TF_RGB565;
        copyFormat = GX_TF_RGB565;
    }
    buffer0 = PostFxManager::GetInstance()->AllocTextureBuffer(width, height, format);
    GXInitTexObj(&mFarTexObj, buffer0, width, height, format, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&mFarTexObj, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    unsigned char* buffer1 = PostFxManager::GetInstance()->AllocTextureBuffer(width, height, format);
    GXTexObj texture1;
    GXInitTexObj(&texture1, buffer1, width, height, format, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&texture1, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);

    // The parts of the picture that are far away.
    RenderManager::instance_->CopyFrameBuffer(1);
    if (settings->mUseColor != 0) {
        GXSetNumTevStages(2);
        GXSetNumTexGens(3);
        GXSetNumChans(1);
        GXSetNumIndStages(1);
        GraphicsDevice::instance_->LoadTexObj(RenderManager::instance_->GetFrameBuffer().GetTexObj(), 2);
        GXSetTexCoordGen(GX_TEXCOORD2, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    } else {
        GXSetNumTevStages(1);
        GXSetNumTexGens(2);
        GXSetNumChans(1);
        GXSetNumIndStages(1);
    }
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GraphicsDevice::instance_->LoadTexObj(mDofDepthRamp.GetTexObj(), 0);
    GraphicsDevice::instance_->LoadTexObj(&RenderManager::instance_->mDepthTexture, 1);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetTexCoordGen(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetIndTexOrder(GX_INDTEXSTAGE0, GX_TEXCOORD1, GX_TEXMAP1);
    GXSetIndTexCoordScale(GX_INDTEXSTAGE0, GX_ITS_1, GX_ITS_1);
    GXSetTevIndWarp(GX_TEVSTAGE0, GX_INDTEXSTAGE0, GX_FALSE, GX_TRUE, GX_ITM_0);
    float indMatrix[2][3];
    indMatrix[0][0] = sIndScale;
    indMatrix[0][1] = 0.0f;
    indMatrix[0][2] = 0.0f;
    indMatrix[1][0] = 0.0f;
    indMatrix[1][1] = sIndScale;
    indMatrix[1][2] = 0.0f;
    GXSetIndTexMtx(GX_ITM_0, indMatrix, sIndExponent);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    if (settings->mUseColor != 0) {
        GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_TEXC, GX_CC_CPREV, GX_CC_ZERO);
        GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD2, GX_TEXMAP2, GX_COLOR_NULL);
        GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    }
    GXSetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_COPY);
    if (settings->mSizeShift > 0) {
        GraphicsDevice::instance_->SetViewport(0, 0, width << 1, height << 1);
    } else {
        GraphicsDevice::instance_->SetViewport(0, 0, width, height);
    }
    RenderManager::instance_->DrawFullScreen();
    if (settings->mSizeShift > 0) {
        GXSetTexCopySrc(0, 0, (u16)width * 2, (u16)height * 2);
        GXSetTexCopyDst(width, height, copyFormat, GX_TRUE);
    } else {
        GXSetTexCopySrc(0, 0, width, height);
        GXSetTexCopyDst(width, height, copyFormat, GX_FALSE);
    }
    GXCopyTex(buffer0, GX_TRUE);
    GXPixModeSync();
    GraphicsDevice::instance_->ResetViewport();

    BlurTexture(&mFarTexObj, buffer1, width, height, copyFormat, 1.0f, 0.0f);
    BlurTexture(&texture1, buffer0, width, height, copyFormat, 0.0f, 1.0f);
    if (settings->mMode == RenderConfig::GodRay::MODE_POINT || settings->mMode == RenderConfig::GodRay::MODE_CAMERA) {
        for (int i = 0; i < settings->mIterations; i++) {
            StretchTexture(&mFarTexObj, buffer0, width, height, copyFormat, mPosition.x, mPosition.y,
                           settings->mBlurWidth, settings->mBlurHeight, settings->mRadialScale);
        }
    } else if (settings->mMode == RenderConfig::GodRay::MODE_DIRECTION) {
        for (int i = 0; i < settings->mIterations; i++) {
            BlurTexture(&mFarTexObj, buffer0, width, height, copyFormat, mPosition.x * settings->mBlurWidth,
                        mPosition.y * settings->mBlurHeight, 0, 1);
        }
    }

    // Adds them to the picture.
    GXSetNumTexGens(2);
    GXSetNumChans(0);
    GXSetNumTevStages(2);
    GXSetNumIndStages(0);
    const Color lastColor = mColor;
    float differenceR = settings->mColor.r - mColor.r;
    float differenceG = settings->mColor.g - mColor.g;
    float differenceB = settings->mColor.b - mColor.b;
    float differenceA = settings->mColor.a - mColor.a;
    float rate = 1.0f / 15.0f;
    float epsilon = 0.5f / 255.0f;
    if (fabsf(differenceR) > epsilon) {
        mColor.r += differenceR * rate;
    } else {
        mColor.r = settings->mColor.r;
    }
    if (fabsf(differenceG) > epsilon) {
        mColor.g += differenceG * rate;
    } else {
        mColor.g = settings->mColor.g;
    }
    if (fabsf(differenceB) > epsilon) {
        mColor.b += differenceB * rate;
    } else {
        mColor.b = settings->mColor.b;
    }
    if (fabsf(differenceA) > epsilon) {
        mColor.a += differenceA * rate;
    } else {
        mColor.a = settings->mColor.a;
    }
    GXSetTevKColor(GX_KCOLOR0, mColor * mStrength);
    if (tns::frame_rate::isBetween()) {
        mColor = lastColor;  // it fades with the update itself
    }
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevKColorSel(GX_TEVSTAGE1, GX_TEV_KCSEL_K0);
    GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, GX_CC_CPREV);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD1, GX_TEXMAP1, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE1);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetTexCoordGen(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GraphicsDevice::instance_->LoadTexObj(RenderManager::instance_->GetFrameBuffer().GetTexObj(), 0);
    GraphicsDevice::instance_->LoadTexObj(&mFarTexObj, 1);
    GXSetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_COPY);
    GraphicsDevice::instance_->SetViewport(0, 0, screenWidth, screenHeight);
    RenderManager::instance_->DrawFullScreen();

    if (RenderConfig::instance_->GetGodRay().mDebug != 0) {
        DrawHelper::instance_->DrawD2(16.0f, 16.0f, 0.0f, screenWidth / 3.0f, screenHeight / 3.0f, 0xFFFFFFFF,
                                      &RenderManager::instance_->mDepthTexture, false);
        DrawHelper::instance_->DrawD2(16.0f, 32.0f + screenHeight / 3.0f, 0.0f, screenWidth / 3.0f,
                                      screenHeight / 3.0f, 0xFFFFFFFF, &mFarTexObj, false);
    }
}

}  // namespace atn
