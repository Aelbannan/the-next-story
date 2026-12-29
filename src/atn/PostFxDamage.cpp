#include "atn/PostFxDamage.h"

#include "atn/DrawHelper.h"
#include "atn/GraphicsDevice.h"
#include "atn/MatrixUtil.h"
#include "atn/PostFxManager.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/Texture.h"
#include "atn/TextureMatrix.h"

#include <macros.h>
#include <math.h>
#include <revolution/GX.h>

void BlurTextureRotate(const GXTexObj* source, unsigned char* destination, int width, int height, int format,
                            float angle, float zoom, const float* kernel = 0) {  // 0x800AB774, name descriptive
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
    // What the rounding leaves goes to the first weight.
    int rest = 255;
    for (int i = 0; i < 5; i++) {
        rest -= (int)(255.0f * kernel[0] * scale);  // BUG: kernel[i] was meant
    }
    color0.r += (u8)rest;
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

    float texelX = 1.0f / width;
    float texelY = 1.0f / height;
    float scaleX = zoom * texelX;
    float scaleY = zoom * texelY;
    atn::Matrix3x4 matrix0;
    matrix0.SetIdentity();
    atn::Matrix3x4 matrix1;
    atn::CalcTextureMatrix(matrix1, 1.0f + scaleX, 1.0f + scaleY, sinf(angle), cosf(angle), 0.5f * scaleX,
                0.5f * scaleY);
    atn::Matrix3x4 matrix2;
    atn::CalcTextureMatrix(matrix2, 1.0f + 2.0f * scaleX, 1.0f + 2.0f * scaleY, sinf(2.0f * angle), cosf(2.0f * angle),
                           0.5f * (2.0f * scaleX), 0.5f * (2.0f * scaleY));
    atn::Matrix3x4 matrix3;
    atn::CalcTextureMatrix(matrix3, 1.0f + 3.0f * scaleX, 1.0f + 3.0f * scaleY, sinf(-1.0f * angle),
                           cosf(-1.0f * angle), 0.5f * (3.0f * scaleX), 0.5f * (3.0f * scaleY));
    atn::Matrix3x4 matrix4;
    atn::CalcTextureMatrix(matrix4, 1.0f + 4.0f * scaleX, 1.0f + 4.0f * scaleY, sinf(-2.0f * angle),
                           cosf(-2.0f * angle), 0.5f * (4.0f * scaleX), 0.5f * (4.0f * scaleY));
    GXLoadTexMtxImm(matrix0.m, GX_TEXMTX0, GX_MTX_2x4);
    GXLoadTexMtxImm(matrix1.m, GX_TEXMTX1, GX_MTX_2x4);
    GXLoadTexMtxImm(matrix2.m, GX_TEXMTX2, GX_MTX_2x4);
    GXLoadTexMtxImm(matrix3.m, GX_TEXMTX3, GX_MTX_2x4);
    GXLoadTexMtxImm(matrix4.m, GX_TEXMTX4, GX_MTX_2x4);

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

PostFxDamage::PostFxDamage() {}

void PostFxDamage::Render(RenderManager* render) {
    static int isLoaded = 0;
    static Texture edgeTexture;
    static GXTexObj blurTexture;
    if (!isLoaded) {
        edgeTexture.LoadRequestWait("slime_edge.texture");
        isLoaded = 1;
    }

    unsigned char* buffer0;
    int width = GraphicsDevice::instance_->GetWidth();
    int height = GraphicsDevice::instance_->GetHeight();
    int blurWidth = width / 8;
    int blurHeight = height / 8;

    buffer0 = PostFxManager::GetInstance()->AllocTextureBuffer(blurWidth, blurHeight, GX_TF_RGBA8);
    GXInitTexObj(&blurTexture, buffer0, blurWidth, blurHeight, GX_TF_RGBA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&blurTexture, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);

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

    BlurTextureRotate(&blurTexture, buffer0, blurWidth, blurHeight, GX_TF_RGBA8,
                      RenderConfig::instance_->GetDamage().mAngle, RenderConfig::instance_->GetDamage().mScale);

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

    GXSetNumTexGens(2);
    GXSetNumChans(0);
    GXSetNumTevStages(2);
    GXSetNumIndStages(0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetChanCtrl(GX_COLOR1A1, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GraphicsDevice::instance_->LoadTexObj(edgeTexture.GetTexObj(), 0);
    GraphicsDevice::instance_->LoadTexObj(&blurTexture, 1);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX0);
    GXSetTexCoordGen(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);

    // The texture of the edges gets smaller by the zoom and stays in the middle.
    float zoom = RenderConfig::instance_->GetDamage().mZoom;
    float offset = 0.5 * ((1.0f + zoom) - 1.0f);
    Matrix3x4 matrix;
    matrix.SetIdentity();
    matrix.m[0][0] = 1.0f + zoom;
    matrix.m[1][1] = 1.0f + zoom;
    matrix.m[0][3] = -offset;
    matrix.m[1][3] = -offset;
    GXLoadTexMtxImm(matrix.m, GX_TEXMTX0, GX_MTX_2x4);

    // The constants of the TEV go up to 1; the first stage scales the product.
    Color color = RenderConfig::instance_->GetDamage().mColor;
    float max = MAX(color.r, MAX(color.b, color.g));
    GXTevScale scale = max > 2.0f ? GX_CS_SCALE_4 : max > 1.0f ? GX_CS_SCALE_2 : GX_CS_SCALE_1;
    float rate = 1.0f / (1 << scale);
    color.r *= rate;
    color.g *= rate;
    color.b *= rate;
    color.a = 1.0f;
    GXSetTevKColor(GX_KCOLOR0, color);

    GXSetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, scale, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD1, GX_TEXMAP1, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE0);

    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV);
    GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevKAlphaSel(GX_TEVSTAGE1, GX_TEV_KASEL_K0_A);
    GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_KONST, GX_CA_ZERO, GX_CA_TEXA, GX_CA_ZERO);
    GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE1);

    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_COPY);
    GraphicsDevice::instance_->ResetViewport();
    RenderManager::instance_->DrawFullScreen();
    GXSetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_COPY);

    if (RenderConfig::instance_->GetDamage().mDebug) {
        DrawHelper::instance_->DrawD2(16.0f, 16.0f, 0.0f, width / 3.0f, height / 3.0f, 0xFFFFFFFF, &blurTexture, false);
        DrawHelper::instance_->DrawD2(16.0f, 32.0f + height / 3.0f, 0.0f, width / 3.0f, height / 3.0f, 0xFFFFFFFF,
                                      &edgeTexture, false);
    }
}

}  // namespace atn
