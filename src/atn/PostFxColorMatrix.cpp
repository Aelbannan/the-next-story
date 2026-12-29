#include "atn/PostFxColorMatrix.h"

#include "atn/GraphicsDevice.h"
#include "atn/MathUtil.h"
#include "atn/RenderManager.h"
#include "atn/Scene.h"

#include <macros.h>
#include <revolution/GX.h>

namespace atn {

// Inlined twice in PostFxColorMatrix::Update, the name is descriptive.
static inline float SmoothStep(float rate) {
    return 3.0f * (rate * rate) - 2.0f * (rate * rate * rate);
}

PostFxColorMatrix::PostFxColorMatrix() : mScene(0), mRate(0.0f) {}

void PostFxColorMatrix::Update() {
    Scene* scene = RenderManager::instance_->FindCameraScene();
    const RenderConfig::ColorMatrix& matrix = scene->GetColorMatrix();

    mRate += 0.05f;
    if (mRate >= 1.0f) {
        mScene = 0;
    }
    mRate = Clamp(mRate, 0.0f, 1.0f);

    if (mScene == 0 || RenderConfig::instance_->GetColorMatrix().mEnabled == 0) {
        mRate = 0.0f;
        mScene = scene;
        mCurrent = matrix;
        mTarget = mCurrent;
        mStart = mTarget;
    }
    if (mScene != scene) {
        mRate = 0.0f;
        mScene = scene;
        mStart = mCurrent;
    }
    mTarget = matrix;

    float rate = SmoothStep(mRate);
    for (int i = 0; i < 4; i++) {
        mCurrent.mRow[i] = mStart.mRow[i] * (1.0f - rate) + mTarget.mRow[i] * rate;
    }

    if (RenderConfig::instance_->GetColorMatrix().mMonoEnable) {
        float gray = SmoothStep(MAX(0.0f, MIN(1.0f, RenderConfig::instance_->GetColorMatrix().mMonoRate)));
        float scale = MAX(1.0f, RenderConfig::instance_->GetColorMatrix().mMonoRate);
        float luminance[4] = {0.298912f * scale, 0.586611f * scale, 0.114478f * scale};
        for (int i = 0; i < 4; i++) {
            Vector4 row(luminance[i], luminance[i], luminance[i], luminance[i]);
            mCurrent.mRow[i] = mCurrent.mRow[i] * MAX(0.0f, 1.0f - gray) + row * gray;
        }
    }
}

void PostFxColorMatrix::Reset() {
    mScene = 0;
}

void PostFxColorMatrix::Render(RenderManager* render) {
    RenderManager::instance_->CopyFrameBuffer(1);
    GXInvalidateTexAll();
    GXSetNumTexGens(1);
    GXSetNumChans(0);
    GXSetNumTevStages(4);
    GXSetNumIndStages(0);
    GraphicsDevice::instance_->LoadTexObj(RenderManager::instance_->GetFrameBuffer().GetTexObj(), 0);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);

    float alpha = 0.0f;
    Color rows[4];
    for (int i = 0; i < 4; i++) {
        rows[i].r = mCurrent.mRow[i].x;
        rows[i].g = mCurrent.mRow[i].y;
        rows[i].b = mCurrent.mRow[i].z;
        rows[i].a = alpha;
    }

    // The constants of the TEV go up to 1; the last stage scales the sum.
    int scale = 0;
    for (int i = 0; i < 3; i++) {
        Color color(rows[i].r, rows[i].g, rows[i].b, rows[i].a);
        if (color.r > 2.0f) {
            scale = MAX(scale, 2);
        } else if (color.r > 1.0f) {
            scale = MAX(scale, 1);
        }
        if (color.g > 2.0f) {
            scale = MAX(scale, 2);
        } else if (color.g > 1.0f) {
            scale = MAX(scale, 1);
        }
        if (color.b > 2.0f) {
            scale = MAX(scale, 2);
        } else if (color.b > 1.0f) {
            scale = MAX(scale, 1);
        }
        if (color.a > 2.0f) {
            scale = MAX(scale, 2);
        } else if (color.a > 1.0f) {
            scale = MAX(scale, 1);
        }
    }

    Color constants[4];
    float rate = 1.0f / (float)(1 << scale);
    for (int i = 0; i < 3; i++) {
        Color color(rows[i].r, rows[i].g, rows[i].b, rows[i].a);
        color.r = Clamp(color.r * rate, 0.0f, 1.0f);
        color.g = Clamp(color.g * rate, 0.0f, 1.0f);
        color.b = Clamp(color.b * rate, 0.0f, 1.0f);
        color.a = Clamp(color.a * rate, 0.0f, 1.0f);
        constants[i] = Color((GXColor)Color(color.r, color.g, color.b, color.a));
    }
    Color offset;
    offset.r = mCurrent.mRow[3].x;
    offset.g = mCurrent.mRow[3].y;
    offset.b = mCurrent.mRow[3].z;
    offset.a = mCurrent.mRow[3].w;
    offset.r = 0.5f + offset.r;
    offset.g = 0.5f + offset.g;
    offset.b = 0.5f + offset.b;
    offset.a = 0.5f + offset.a;
    constants[3] = offset;
    GXSetTevKColor(GX_KCOLOR0, constants[0]);
    GXSetTevKColor(GX_KCOLOR1, constants[1]);
    GXSetTevKColor(GX_KCOLOR2, constants[2]);
    GXSetTevKColor(GX_KCOLOR3, constants[3]);

    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_RED);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_GREEN, GX_CH_GREEN, GX_CH_GREEN, GX_CH_GREEN);
    GXSetTevSwapModeTable(GX_TEV_SWAP2, GX_CH_BLUE, GX_CH_BLUE, GX_CH_BLUE, GX_CH_BLUE);

    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_KONST, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE0);

    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP1, GX_TEV_SWAP1);
    GXSetTevKColorSel(GX_TEVSTAGE1, GX_TEV_KCSEL_K1);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_KONST, GX_CC_TEXC, GX_CC_CPREV);
    GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE1);

    GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP2, GX_TEV_SWAP2);
    GXSetTevKColorSel(GX_TEVSTAGE2, GX_TEV_KCSEL_K2);
    GXSetTevColorIn(GX_TEVSTAGE2, GX_CC_ZERO, GX_CC_KONST, GX_CC_TEXC, GX_CC_CPREV);
    GXSetTevColorOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, (GXTevScale)scale, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE2, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE2);

    GXSetTevKColorSel(GX_TEVSTAGE3, GX_TEV_KCSEL_K3);
    GXSetTevColorIn(GX_TEVSTAGE3, GX_CC_KONST, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV);
    GXSetTevColorOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_SUBHALF, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE3, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevDirect(GX_TEVSTAGE3);

    GXSetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_COPY);
    RenderManager::instance_->DrawFullScreen();

    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP2, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP3, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE3, GX_TEV_SWAP0, GX_TEV_SWAP0);
}

}  // namespace atn
