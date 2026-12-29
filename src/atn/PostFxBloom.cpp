#include "atn/PostFxBloom.h"

#include "atn/DrawHelper.h"
#include "atn/GraphicsDevice.h"
#include "atn/MatrixUtil.h"
#include "atn/PostFxManager.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"

#include <math.h>
#include <revolution/GX.h>

void BlurTexture(const GXTexObj* source, unsigned char* destination, int width, int height, int format,
                            float x, float y, const float* kernel, int isOneSided) {
    float defaultKernel[5] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    GXInvalidateTexAll();
    atn::GraphicsDevice::instance_->SetViewport(0, 0, width, height);
    if (kernel == 0) {
        kernel = defaultKernel;
    }

    GXTevKColorSel weights[5] = {GX_TEV_KCSEL_K0_R, GX_TEV_KCSEL_K0_G, GX_TEV_KCSEL_K0_B, GX_TEV_KCSEL_K0_A,
                                 GX_TEV_KCSEL_K1_R};

    float sum = 0.0f;
    for (int i = 0; i < 5; i++) {
        sum += kernel[i];
    }
    float scale = 1.0f / sum;
    GXColor color0 = (GXColor){(u8)(255.0f * kernel[0] * scale), (u8)(255.0f * kernel[1] * scale),
                      (u8)(255.0f * kernel[2] * scale), (u8)(255.0f * kernel[3] * scale)};
    GXColor color1 = (GXColor){(u8)(255.0f * kernel[4] * scale), 0, 0, 0};
    GXSetTevKColor(GX_KCOLOR0, color0);
    GXSetTevKColor(GX_KCOLOR1, color1);

    GXSetNumTevStages(5);
    GXSetNumChans(1);
    GXSetNumIndStages(0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumTexGens(5);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX0);
    GXSetTexCoordGen(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX1);
    GXSetTexCoordGen(GX_TEXCOORD2, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX2);
    GXSetTexCoordGen(GX_TEXCOORD3, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX3);
    GXSetTexCoordGen(GX_TEXCOORD4, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX4);

    x /= width;
    y /= height;
    if (isOneSided) {
        atn::Matrix3x4 matrix0;
        matrix0.SetIdentity();
        atn::Matrix3x4 matrix1 = atn::TransMatrix(x, y, 0.0f);
        atn::Matrix3x4 matrix2 = atn::TransMatrix(2.0f * x, 2.0f * y, 0.0f);
        atn::Matrix3x4 matrix3 = atn::TransMatrix(3.0f * x, 3.0f * y, 0.0f);
        atn::Matrix3x4 matrix4 = atn::TransMatrix(4.0f * x, 4.0f * y, 0.0f);
        GXLoadTexMtxImm(matrix0.m, GX_TEXMTX0, GX_MTX_2x4);
        GXLoadTexMtxImm(matrix1.m, GX_TEXMTX1, GX_MTX_2x4);
        GXLoadTexMtxImm(matrix2.m, GX_TEXMTX2, GX_MTX_2x4);
        GXLoadTexMtxImm(matrix3.m, GX_TEXMTX3, GX_MTX_2x4);
        GXLoadTexMtxImm(matrix4.m, GX_TEXMTX4, GX_MTX_2x4);
    } else {
        atn::Matrix3x4 matrix0;
        matrix0.SetIdentity();
        atn::Matrix3x4 matrix1 = atn::TransMatrix(-x, -y, 0.0f);
        atn::Matrix3x4 matrix2 = atn::TransMatrix(-2.0f * x, -2.0f * y, 0.0f);
        atn::Matrix3x4 matrix3 = atn::TransMatrix(x, y, 0.0f);
        atn::Matrix3x4 matrix4 = atn::TransMatrix(2.0f * x, 2.0f * y, 0.0f);
        GXLoadTexMtxImm(matrix0.m, GX_TEXMTX0, GX_MTX_2x4);
        GXLoadTexMtxImm(matrix1.m, GX_TEXMTX1, GX_MTX_2x4);
        GXLoadTexMtxImm(matrix2.m, GX_TEXMTX2, GX_MTX_2x4);
        GXLoadTexMtxImm(matrix3.m, GX_TEXMTX3, GX_MTX_2x4);
        GXLoadTexMtxImm(matrix4.m, GX_TEXMTX4, GX_MTX_2x4);
    }

    atn::GraphicsDevice::instance_->LoadTexObj(source, 0);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    for (int i = 0; i < 5; i++) {
        if (i > 0) {
            GXSetTevColorIn((GXTevStageID)i, GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, GX_CC_CPREV);
        } else {
            GXSetTevColorIn((GXTevStageID)i, GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, GX_CC_ZERO);
        }
        GXSetTevKColorSel((GXTevStageID)i, weights[i]);
        GXSetTevColorOp((GXTevStageID)i, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, i == 4, GX_TEVPREV);
        GXSetTevSwapMode((GXTevStageID)i, GX_TEV_SWAP0, GX_TEV_SWAP0);
        GXSetTevOrder((GXTevStageID)i, (GXTexCoordID)i, GX_TEXMAP0, GX_COLOR_NULL);
        GXSetTevDirect((GXTevStageID)i);
    }

    GXSetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_COPY);
    atn::RenderManager::instance_->DrawFullScreen();
    GXSetTexCopySrc(0, 0, width, height);
    GXSetTexCopyDst(width, height, (GXTexFmt)format, GX_FALSE);
    GXCopyTex(destination, GX_FALSE);
    GXPixModeSync();
    GXInvalidateTexAll();
}

namespace atn {

PostFxBloom::PostFxBloom() {}

void PostFxBloom::Render(RenderManager* render) {
    unsigned char* buffer0;
    unsigned char* buffer1;
    int width = GraphicsDevice::instance_->GetWidth();
    int height = GraphicsDevice::instance_->GetHeight();
    int size = 1 << RenderConfig::instance_->mBloom.mSize;
    int blurWidth = width / size;
    int blurHeight = height / size;

    buffer0 = PostFxManager::GetInstance()->AllocTextureBuffer(blurWidth, blurHeight, GX_TF_RGBA8);
    GXInitTexObj(&mTexture0, buffer0, blurWidth, blurHeight, GX_TF_RGBA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&mTexture0, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    buffer1 = PostFxManager::GetInstance()->AllocTextureBuffer(blurWidth, blurHeight, GX_TF_RGBA8);
    GXInitTexObj(&mTexture1, buffer1, blurWidth, blurHeight, GX_TF_RGBA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&mTexture1, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);

    unsigned char* halfBuffer = PostFxManager::GetInstance()->AllocTextureBuffer(width / 2, height / 2, GX_TF_RGBA8);
    GXTexObj halfTexture;
    GXInitTexObj(&halfTexture, halfBuffer, width / 2, height / 2, GX_TF_RGBA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&halfTexture, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);

    unsigned char* saveBuffer = PostFxManager::GetInstance()->AllocTextureBuffer(blurWidth * 2, blurHeight * 2,
                                                                                 GX_TF_RGBA8);
    GXTexObj saveTexture;
    GXInitTexObj(&saveTexture, saveBuffer, blurWidth * 2, blurHeight * 2, GX_TF_RGBA8, GX_CLAMP, GX_CLAMP, GX_FALSE);

    // Saves the corner of the frame buffer that is drawn over.
    GXSetTexCopySrc(0, 0, (u16)blurWidth * 2, (u16)blurHeight * 2);
    GXSetTexCopyDst((u16)blurWidth * 2, (u16)blurHeight * 2, GX_TF_RGBA8, GX_FALSE);
    GXCopyTex(saveBuffer, GX_FALSE);

    GXSetTexCopySrc(0, 0, width, height);
    GXSetTexCopyDst((u16)width / 2, (u16)height / 2, GX_TF_RGBA8, GX_TRUE);
    GXCopyTex(halfBuffer, GX_FALSE);
    GXPixModeSync();

    GXSetNumTexGens(1);
    GXSetNumChans(0);
    GXSetNumTevStages(1);
    GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_COPY);
    GraphicsDevice::instance_->LoadTexObj(&halfTexture, 0);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GraphicsDevice::instance_->SetViewport(0, 0, blurWidth * 2, blurHeight * 2);
    RenderManager::instance_->DrawFullScreen();
    GXSetTexCopySrc(0, 0, (u16)blurWidth * 2, (u16)blurHeight * 2);
    GXSetTexCopyDst(blurWidth, blurHeight, GX_TF_RGBA8, GX_TRUE);
    GXCopyTex(buffer0, GX_TRUE);
    GXPixModeSync();

    GXSetNumTexGens(1);
    GXSetNumChans(0);
    GXSetNumTevStages(1);
    GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_COPY);
    GraphicsDevice::instance_->LoadTexObj(&mTexture0, 0);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GraphicsDevice::instance_->SetViewport(0, 0, blurWidth, blurHeight);
    RenderManager::instance_->DrawFullScreen();

    const RenderConfig::Bloom& bloom = RenderConfig::instance_->GetBloom();
    for (int i = 0; i < 3; i++) {
        GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, GX_CC_ZERO);
        GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, (GXTevBias)bloom.mBias[i], (GXTevScale)bloom.mScale[i], GX_TRUE,
                        GX_TEVPREV);
        GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
        GXSetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0);
        GXSetTevDirect(GX_TEVSTAGE0);
        GXSetTevKColor(GX_KCOLOR0, (GXColor)bloom.mColor[i]);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_DSTCLR, GX_BL_ZERO, GX_LO_COPY);
        RenderManager::instance_->DrawFullScreen();
    }
    GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_COPY);
    GXSetTexCopySrc(0, 0, blurWidth, blurHeight);
    GXSetTexCopyDst(blurWidth, blurHeight, GX_TF_RGBA8, GX_FALSE);
    GXCopyTex(buffer1, GX_FALSE);
    GXPixModeSync();

    BlurTexture(&mTexture1, buffer0, blurWidth, blurHeight, GX_TF_RGBA8,
                cosf(RenderConfig::instance_->mBloom.mBlurAngle) * RenderConfig::instance_->mBloom.GetBlurWidth(),
                -sinf(RenderConfig::instance_->mBloom.mBlurAngle) * RenderConfig::instance_->mBloom.GetBlurWidth(),
                RenderConfig::instance_->mBloom.GetKernel());
    BlurTexture(&mTexture0, buffer0, blurWidth, blurHeight, GX_TF_RGBA8,
                -sinf(RenderConfig::instance_->mBloom.mBlurAngle) * RenderConfig::instance_->mBloom.GetBlurHeight(),
                cosf(RenderConfig::instance_->mBloom.mBlurAngle) * RenderConfig::instance_->mBloom.GetBlurHeight(),
                RenderConfig::instance_->mBloom.GetKernel());

    // Puts the corner back.
    GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_COPY);
    GXSetNumTexGens(1);
    GXSetNumChans(1);
    GXSetNumTevStages(1);
    GraphicsDevice::instance_->LoadTexObj(&saveTexture, 0);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetTevOp(GX_TEVSTAGE0, GX_MODULATE);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT0, GX_DF_NONE, GX_AF_NONE);
    GXSetTevDirect(GX_TEVSTAGE0);
    GraphicsDevice::instance_->SetViewport(0, 0, blurWidth * 2, blurHeight * 2);
    RenderManager::instance_->DrawFullScreen();

    GraphicsDevice::instance_->ResetViewport();
    GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ONE, GX_LO_COPY);
    float strength = RenderConfig::instance_->mBloom.mStrengthScale;
    Color color(strength, strength, strength, 1.0f);
    GraphicsDevice::instance_->LoadTexObj(&mTexture0, 0);
    for (int i = 1; i <= RenderConfig::instance_->mBloom.mStrength; i++) {
        RenderManager::instance_->DrawScreenQuad(0.0f, 0.0f, color);
    }
    GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_COPY);

    if (RenderConfig::instance_->mBloom.mDebug) {
        DrawHelper::instance_->DrawD2(16.0f, 16.0f, 0.0f, width / 3.0f, height / 3.0f, 0xFFFFFFFF, &mTexture1, false);
        DrawHelper::instance_->DrawD2(16.0f, 32.0f + height / 3.0f, 0.0f, width / 3.0f, height / 3.0f, 0xFFFFFFFF,
                                      &mTexture0, false);
    }
}

}  // namespace atn
