#include "atn/PostFxGamma.h"

#include "atn/DrawHelper.h"
#include "atn/GraphicsDevice.h"
#include "atn/MathUtil.h"
#include "atn/Matrix3x4.h"
#include "atn/PostFxManager.h"
#include "atn/RenderManager.h"
#include "tns/frame_rate.hpp"

#include <algorithm>
#include <macros.h>
#include <math.h>
#include <revolution/GX.h>

namespace atn {

// Halves the matrix until GX takes its values, which must be smaller than 1. The exponent is one lower than the number
// of times.
static void ScaleIndMatrix(float matrix[2][3], int* exponent) {  // 0x800ACFC8, name descriptive
    *exponent = 0;
    bool isFirst = true;
    bool isScaled;
    do {
        isScaled = false;
        float max = matrix[0][0];
        for (int row = 0; row < 2; row++) {
            for (int column = 0; column < 3; column++) {
                max = std::max(max, matrix[row][column]);
            }
        }
        // BUG: max is taken with the sign, a value below -1 is missed when another one is greater.
        if (fabsf(max) >= 1.0f) {
            for (int row = 0; row < 2; row++) {
                for (int column = 0; column < 3; column++) {
                    matrix[row][column] *= 0.5f;
                }
            }
            isScaled = true;
            if (!isFirst) {
                (*exponent)++;
            }
            isFirst = false;
        }
    } while (isScaled);
}

// Number of the highest bit that is set. The name is descriptive.
static inline int GetLog2(int value) {
    const int masks[] = {0x2, 0xC, 0xF0, 0xFF00, static_cast<int>(0xFFFF0000)};
    const int shifts[] = {1, 2, 4, 8, 16};
    int result = 0;
    for (int i = 4; i >= 0; i--) {
        if (value & masks[i]) {
            value >>= shifts[i];
            result |= shifts[i];
        }
    }
    return result;
}

PostFxGamma::PostFxGamma() : mLumFrameNum(0), mLumFrameNo(0) {
    mAverageLum.Create(1, 1, GX_TF_I8, 1, "AverageLum");
    GXInitTexObjLOD(mAverageLum.GetTexObj(), GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    for (int i = 0; i < 8; i++) {
        mLumFrame[i].Create(1, 1, GX_TF_I8, 1, "LumFrame");
        GXInitTexObjLOD(mLumFrame[i].GetTexObj(), GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE,
                        GX_ANISO_1);
    }
    mGammaLut.Create(64, 1, GX_TF_I8, 1, "GammaLut");
    GXInitTexObjLOD(mGammaLut.GetTexObj(), GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    mGammaRamp.Create(64, 8, GX_TF_I8, 1, "GammaRamp");
    GXInitTexObjLOD(mGammaRamp.GetTexObj(), GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    mSettings = RenderConfig::instance_->GetGamma();
    CalcGammaRamp();
}

void PostFxGamma::Update() {
    bool isChanged = false;
    for (int i = 0; i < 8; i++) {
        isChanged = isChanged || mSettings.mGamma[i] != RenderConfig::Order()->GetGamma().mGamma[i];
    }
    // BUG: the other settings are not compared, a change of them alone is not taken over.
    if (isChanged) {
        mSettings = RenderConfig::Order()->GetGamma();
        CalcGammaRamp();
    }
}

void PostFxGamma::CalcGammaRamp() {
    unsigned char* data = mGammaRamp.mBuffer;
    for (int i = 0; i < mGammaRamp.GetHeight(); i++) {
        for (int j = 0; j < mGammaRamp.GetWidth(); j++) {
            float x = j / 63.0f;
            float y = MAX(powf(x, mSettings.mGamma[i]), 0.001f);
            data[i * 64 + j] = 255.0f * Clamp(x / y / 4.0f, 0.0f, 1.0f);
        }
    }
    int height = mGammaRamp.GetHeight();
    int width = mGammaRamp.GetWidth();
    EncodeTexture(data, mGammaRamp.GetFormat(), width, height);
}

void PostFxGamma::CalcAverageLum() {
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetNumTexGens(8);
    GXSetNumChans(0);
    GXSetNumTevStages(8);
    GXSetNumIndStages(0);
    GXSetTevKColor(GX_KCOLOR0, Color(0.125f, 0.125f, 0.125f, 0.125f));
    for (int i = 0; i < 8; i++) {
        GraphicsDevice::instance_->LoadTexObj(mLumFrame[(i + mLumFrameNo) % 8].GetTexObj(), i);
        if (i > 0) {
            GXSetTevColorIn((GXTevStageID)i, GX_CC_ZERO, GX_CC_KONST, GX_CC_TEXC, GX_CC_CPREV);
        } else {
            GXSetTevColorIn((GXTevStageID)i, GX_CC_ZERO, GX_CC_KONST, GX_CC_TEXC, GX_CC_ZERO);
        }
        GXSetTevKColorSel((GXTevStageID)i, GX_TEV_KCSEL_K0);
        GXSetTevColorOp((GXTevStageID)i, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevOrder((GXTevStageID)i, GX_TEXCOORD0, (GXTexMapID)i, GX_COLOR_NULL);
        GXSetTevDirect((GXTevStageID)i);
    }
    GraphicsDevice::instance_->SetViewport(0, 0, 1, 1);
    RenderManager::instance_->DrawFullScreen();
    GXPixModeSync();
    GXSetTexCopySrc(0, 0, 1, 1);
    GXSetTexCopyDst(1, 1, GX_CTF_R8, GX_FALSE);
    GXCopyTex(mAverageLum.mBuffer, GX_TRUE);
}

void PostFxGamma::Render(RenderManager* render) {
    if (RenderConfig::instance_->GetGamma().mEnabled == 0) {
        return;
    }
    GXPixModeSync();
    RenderManager::instance_->CopyFrameBuffer(0);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP2, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP3, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE3, GX_TEV_SWAP0, GX_TEV_SWAP0);

    int screenWidth = GraphicsDevice::Order()->GetWidth();
    int screenHeight = GraphicsDevice::Order()->GetHeight();
    unsigned char* buffers[8];
    int textureNum = 0;
    GXSetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_COPY);
    int width = screenWidth / 2;
    int height = screenHeight / 2;
    if (mSettings.mPriority > 0.0f) {
        GXSetNumTexGens(1);
        GXSetNumChans(0);
        GXSetNumTevStages(1);
        GXSetNumIndStages(0);
        GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
        GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
        GXSetTevDirect(GX_TEVSTAGE0);
        GraphicsDevice::instance_->LoadTexObj(RenderManager::instance_->GetFrameBuffer().GetTexObj(), 0);
        GraphicsDevice::instance_->SetViewport(0, 0, width << 1, height << 1);
        RenderManager::instance_->DrawFullScreen();
        GXPixModeSync();
    }
    GXSetTexCopySrc(0, 0, (u16)width * 2, (u16)height * 2);
    GXSetTexCopyDst(width, height, GX_TF_I8, GX_TRUE);
    buffers[textureNum] = PostFxManager::GetInstance()->AllocTextureBuffer(width, height, GX_TF_I8);
    GXInitTexObj(&mTexObjs[textureNum], buffers[textureNum], width, height, GX_TF_I8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&mTexObjs[textureNum], GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    GXCopyTex(buffers[textureNum], GX_TRUE);

    int sizeX = MIN(1 << GetLog2(width), 1 << GetLog2(height));
    int sizeY = sizeX;
    const int lumFrameNo = mLumFrameNo;
    while (sizeX >= mAverageLum.GetWidth()) {
        textureNum++;
        int size = sizeX < sizeY ? sizeX : sizeY;
        GXPixModeSync();
        GXInvalidateTexAll();
        GXSetNumTexGens(1);
        GXSetNumChans(0);
        GXSetNumTevStages(1);
        GXSetNumIndStages(0);
        GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
        GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
        GXSetTevDirect(GX_TEVSTAGE0);
        GraphicsDevice::instance_->SetViewport(0, 0, size << 1, sizeY << 1);
        RenderManager::instance_->DrawFullScreen();
        GXPixModeSync();
        GXSetTexCopySrc(0, 0, (u16)size * 2, (u16)sizeY * 2);
        GXSetTexCopyDst(size, sizeY, GX_CTF_R8, GX_TRUE);
        if (mAverageLum.GetWidth() >= size) {
            GXCopyTex(mLumFrame[mLumFrameNo++].mBuffer, GX_TRUE);
            mLumFrameNum = mLumFrameNo < 8 ? mLumFrameNo : 8;
            mLumFrameNo %= 8;
            break;
        }
        buffers[textureNum] = PostFxManager::GetInstance()->AllocTextureBuffer(size, sizeY, GX_TF_I8);
        GXCopyTex(buffers[textureNum], GX_TRUE);
        GXTexObj* texture = &mTexObjs[textureNum];
        GXInitTexObj(texture, buffers[textureNum], size, sizeY, GX_TF_I8, GX_CLAMP, GX_CLAMP, GX_FALSE);
        GXInitTexObjLOD(texture, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
        GraphicsDevice::instance_->LoadTexObj(texture, 0);
        size >>= 2;
        sizeY >>= 2;
        sizeX = size < 1 ? 1 : size;
        sizeY = sizeY < 1 ? 1 : sizeY;
    }
    GXPixModeSync();
    GXInvalidateTexAll();
    CalcAverageLum();
    if (tns::frame_rate::isBetween()) {
        mLumFrameNo = lumFrameNo;  // the picture of the update takes the same place
    }

    // The line of the ramp that belongs to the average luminance.
    GXSetNumTexGens(2);
    GXSetNumChans(0);
    GXSetNumTevStages(1);
    GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_COPY);
    GraphicsDevice::instance_->LoadTexObj(mGammaRamp.GetTexObj(), 0);
    GraphicsDevice::instance_->LoadTexObj(mAverageLum.GetTexObj(), 1);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX0);
    GXSetTexCoordGen(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    Matrix3x4 matrix;
    matrix.SetIdentity();
    matrix.m[1][1] = 0.0f;
    GXLoadTexMtxImm(matrix.m, GX_TEXMTX0, GX_MTX_2x4);
    GXSetNumIndStages(1);
    GXSetIndTexOrder(GX_INDTEXSTAGE0, GX_TEXCOORD1, GX_TEXMAP1);
    GXSetIndTexCoordScale(GX_INDTEXSTAGE0, GX_ITS_1, GX_ITS_1);
    GXSetTevIndirect(GX_TEVSTAGE0, GX_INDTEXSTAGE0, GX_ITF_8, GX_ITB_NONE, GX_ITM_0, GX_ITW_OFF, GX_ITW_OFF, GX_FALSE,
                     GX_FALSE, GX_ITBA_OFF);
    float indMatrix[2][3];
    indMatrix[0][0] = 0.0f;
    indMatrix[0][1] = 0.0f;
    indMatrix[0][2] = 0.0f;
    indMatrix[1][0] = mSettings.mLutScale;
    indMatrix[1][1] = 0.0f;
    indMatrix[1][2] = 0.0f;
    int exponent = 0;
    ScaleIndMatrix(indMatrix, &exponent);
    GXSetIndTexMtx(GX_ITM_0, indMatrix, exponent);
    GraphicsDevice::instance_->SetViewport(0, 0, 64, 1);
    RenderManager::instance_->DrawFullScreen();
    GXPixModeSync();
    GXSetTexCopySrc(0, 0, 64, 1);
    GXSetTexCopyDst(64, 1, GX_CTF_R8, GX_FALSE);
    GXCopyTex(mGammaLut.mBuffer, GX_TRUE);
    GXPixModeSync();
    GXInvalidateTexAll();

    // Multiplies the picture by it.
    GXSetNumTexGens(3);
    GXSetNumChans(0);
    GXSetNumTevStages(2);
    GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_COPY);
    GraphicsDevice::instance_->LoadTexObj(RenderManager::instance_->GetFrameBuffer().GetTexObj(), 0);
    GraphicsDevice::instance_->LoadTexObj(mGammaLut.GetTexObj(), 1);
    GraphicsDevice::instance_->LoadTexObj(&mTexObjs[0], 2);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetTexCoordGen(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX0);
    GXSetTexCoordGen(GX_TEXCOORD2, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    Matrix3x4 lutMatrix;
    lutMatrix.SetIdentity();
    lutMatrix.m[0][0] = 0.0f;
    lutMatrix.m[1][1] = 0.0f;
    GXLoadTexMtxImm(lutMatrix.m, GX_TEXMTX0, GX_MTX_2x4);
    GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_CPREV, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_4, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD1, GX_TEXMAP1, GX_COLOR_NULL);
    GXSetNumIndStages(1);
    GXSetIndTexOrder(GX_INDTEXSTAGE0, GX_TEXCOORD2, GX_TEXMAP2);
    GXSetIndTexCoordScale(GX_INDTEXSTAGE0, GX_ITS_1, GX_ITS_1);
    GXSetTevIndirect(GX_TEVSTAGE1, GX_INDTEXSTAGE0, GX_ITF_8, GX_ITB_NONE, GX_ITM_0, GX_ITW_OFF, GX_ITW_OFF, GX_FALSE,
                     GX_FALSE, GX_ITBA_OFF);
    float lutIndMatrix[2][3];
    lutIndMatrix[0][0] = mSettings.mGammaScale;
    lutIndMatrix[0][1] = 0.0f;
    lutIndMatrix[0][2] = 0.0f;
    lutIndMatrix[1][0] = 0.0f;
    lutIndMatrix[1][1] = 0.0f;
    lutIndMatrix[1][2] = 0.0f;
    int lutExponent = 0;
    ScaleIndMatrix(lutIndMatrix, &lutExponent);
    GXSetIndTexMtx(GX_ITM_0, lutIndMatrix, lutExponent);
    GraphicsDevice::instance_->ResetViewport();
    GXSetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_COPY);
    RenderManager::instance_->DrawFullScreen();

    if (RenderConfig::instance_->GetGamma().mDebug != 0) {
        float x = 8.0f;
        for (int i = 0; i < textureNum; i++) {
            DrawHelper::instance_->DrawD2(x, 16.0f, 0.0f, 64.0f, 64.0f, 0xFFFFFFFF, &mTexObjs[i], false);
            x += 72.0f;
        }
        DrawHelper::instance_->DrawD2(8.0f, screenHeight - 96.0f, 0.0f, 64.0f, 64.0f, 0xFFFFFFFF,
                                      &mAverageLum.mTexObj, false);
        DrawHelper::instance_->DrawD2(80.0f, screenHeight - 96.0f, 0.0f, 64.0f, 64.0f, 0xFFFFFFFF,
                                      &mGammaRamp.mTexObj, false);
        DrawHelper::instance_->DrawD2(152.0f, screenHeight - 96.0f, 0.0f, 64.0f, 8.0f, 0xFFFFFFFF,
                                      &mGammaLut.mTexObj, false);
    }
}

}  // namespace atn
