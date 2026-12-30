#include "atn/EffDraw.h"

#include "atn/EffSystem.h"
#include "atn/GraphicsDevice.h"
#include "atn/Light.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/ModelBase.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/Scene.h"

#include <boost/function.hpp>
#include <macros.h>
#include <revolution/GX.h>
#include <string.h>

namespace atn {
namespace eff {

enum { BUCKET_NUM = 0x400, SCREEN_TEXTURE_NUM = 7 };

static int sStripMax = 0x800;         // 0x8087DBF8
static int sModelMax = 0x400;         // 0x8087DBFC
static int sScreenMax = 0x100;        // 0x8087DC00
static float sFadeNear = -15.0f;      // 0x8087DC04, name from the debug folder
static float sFadeNearWidth = 30.0f;  // 0x8087DC08, the same

static int sVertexMax = sStripMax * 8;  // 0x8087F378
static DrawItem** sBuckets;             // 0x8087F37C, lists by depth, used by the models and then by the strips
static float sStripMinDepth;            // 0x8087F380, depths of the strips
static float sStripMaxDepth;            // 0x8087F384
static DrawStrip* sStrips;              // 0x8087F388
static int sStripNum;                   // 0x8087F38C
static float sModelMinDepth;            // 0x8087F390
static float sModelMaxDepth;            // 0x8087F394
static DrawModel* sModels;              // 0x8087F398
static int sModelNum;                   // 0x8087F39C
static DrawStrip** sScreens;            // 0x8087F3A0, strips that change the picture behind them
static int sScreenNum;                  // 0x8087F3A4
static Vertex* sVertices;               // 0x8087F3A8
static int sNextVertex;                 // 0x8087F3AC
static int sVertexNum;                  // 0x8087F3B0, vertices of this frame

void CreateDrawLists(int stripNum, int modelNum, int screenNum, int vertexNum) {
    sStripMax = stripNum;
    sModelMax = modelNum;
    sScreenMax = screenNum;
    // BUG: a number that is not negative is ignored. The game always gives -1.
    if (vertexNum < 0) {
        sVertexMax = stripNum * 8;
    }
    sBuckets = new (MEMORY_TAG_7, "", "", 0) DrawItem*[BUCKET_NUM];
    sStrips = new (MEMORY_TAG_7, "", "", 0) DrawStrip[sStripMax];
    sModels = new (MEMORY_TAG_7, "", "", 0) DrawModel[sModelMax];
    // Only memory: no constructor is called for the vertices.
    sVertices = (Vertex*)new (MEMORY_TAG_7, "", "", 0) unsigned char[sizeof(Vertex) * sVertexMax];
    sScreens = new (MEMORY_TAG_7, "", "", 0) DrawStrip*[sScreenMax];
    sStripNum = 0;
    sModelNum = 0;
    sNextVertex = 0;
    sScreenNum = 0;
    if (RenderConfig::instance_ != 0) {
        MindowsFolder* folder = RenderConfig::instance_->mFolder->AddFolder("Effect");
        folder->AddFloat("FadeNear", &sFadeNear, -1000.0f, 0.0f, 1.0f, 0, 0);
        folder->AddFloat("FadeNearWidth", &sFadeNearWidth, 1.0f, 10000.0f, 1.0f, 0, 0);
    }
}

Vertex* AllocVertices(int num) {
    if (sNextVertex + num >= sVertexMax) {
        sNextVertex = 0;
    }
    if (sVertexNum + num >= sVertexMax) {
        return 0;
    }
    Vertex* vertices = &sVertices[sNextVertex];
    sNextVertex += num;
    sVertexNum += num;
    return vertices;
}

// Puts the elements into lists by their depth. The last list gets the farthest ones and is drawn first. The name is
// descriptive.
template <typename T>
void SortByDepth(DrawItem** buckets, T* items, int num, int bucketNum, float max, float min) {
    memset(buckets, 0, bucketNum * sizeof(DrawItem*));
    float range = max - min;
    if (0.0f == range) {
        range = 1.0f;
    }
    for (unsigned int i = 0; i < num; i++) {
        int index;
        if (items[i].mFlags & DRAW_FIRST) {
            index = bucketNum - 1;
        } else if (items[i].mFlags & DRAW_LAST) {
            index = 0;
        } else {
            float rate = (items[i].mDepth - min) / range;
            if (rate != rate) {
                rate = 1.0f;  // not a number: list 1, so that the index stays in bounds
            } else if (rate < 0.0f) {
                rate = 0.0f;
            } else if (rate > 1.0f) {
                rate = 1.0f;
            }
            rate = 1.0f - rate;
            index = (int)(rate * (bucketNum - 3)) + 1;
        }
        items[i].mNext = buckets[index];
        buckets[index] = &items[i];
    }
}

// Test and writing of the depth. The name is descriptive.
static inline void SetDepthState(unsigned int flags) {
    GraphicsDevice* device = GraphicsDevice::instance_;
    device->SetZMode((flags & DRAW_NO_DEPTH_TEST) == 0, 2, (flags & DRAW_NO_DEPTH_WRITE) == 0);
}

// Blending and textures of a strip. The name is descriptive.
static inline void SetStripBlend(const DrawStrip* strip) {
    int blend;
    switch (strip->mFlags & DRAW_BLEND_MASK) {
    case DRAW_BLEND_ADD:
        blend = GraphicsDevice::BLEND_ADD;
        break;
    case DRAW_BLEND_MULTIPLY:
        blend = GraphicsDevice::BLEND_MULTIPLY;
        break;
    case DRAW_BLEND_SCREEN:
        blend = GraphicsDevice::BLEND_SCREEN;
        break;
    case DRAW_BLEND_SUBTRACT:
        blend = GraphicsDevice::BLEND_SUBTRACT;
        break;
    case DRAW_BLEND_SUBTRACT2:
        blend = GraphicsDevice::BLEND_SUBTRACT2;
        break;
    default:
        blend = GraphicsDevice::BLEND_ALPHA;
        break;
    }
    GraphicsDevice::instance_->SetBlendMode(blend);
    GraphicsDevice::instance_->SetTexture(0, strip->mTexture);
    if ((strip->mFlags & DRAW_TEXTURE2) == DRAW_TEXTURE2 && strip->mTexture2 != 0) {
        GraphicsDevice::instance_->SetTexture(1, strip->mTexture2);
    }
}

// Inlined in eff::DrawEffects; its constants stand in front of those of eff::DrawScreenStrips. The name is descriptive.
void ClearDrawLists() {
    sStripNum = 0;
    sModelNum = 0;
    sVertexNum = 0;
    sStripMinDepth = 999999.0f;
    sStripMaxDepth = -999999.0f;
    sModelMinDepth = 999999.0f;
    sModelMaxDepth = -999999.0f;
}

// Draws a strip that is lit: the normals are made from its center. The game tests two values that are always 0 and 1
// here; what they stand for is not known, the names are descriptive.
static inline void DrawLitStrip(const DrawStrip* strip, int useCenter, int useCenter2) {
    if (RenderManager::instance_->GetLayerNo() == RenderManager::LAYER_REFLECT) {
        GXLoadPosMtxImm(strip->mView.m, GX_PNMTX0);
        GXLoadNrmMtxImm(GetTranspose(GetInverse(strip->mView)).m, GX_PNMTX0);
    }
    SendStrip(strip->mVertexNum, strip->mVertices, &strip->mColor, useCenter || useCenter2 ? &strip->mCenter : 0, 1);
}

void DrawModelsAndStrips() {
    DrawStrip* strip;
    DrawModel* item;
    if (sStripNum == 0 && sModelNum == 0) {
        return;
    }
    if (sModelNum != 0) {
        SortByDepth(sBuckets, sModels, sModelNum, BUCKET_NUM, sModelMaxDepth, sModelMinDepth);
        GraphicsDevice::instance_->SetDefaultState();
        int oldValue = RenderManager::instance_->GetQueueEnabled() != 0 &&
                       !RenderManager::instance_->mMeshCommands.full();
        RenderManager::instance_->SetQueueEnabled(0);
        ModelBase* model;
        for (int i = BUCKET_NUM - 1; i >= 0; i--) {
            for (item = static_cast<DrawModel*>(sBuckets[i]); item != 0;
                 item = static_cast<DrawModel*>(item->mNext)) {
                model = item->mModel;
                if (model == 0) {
                    continue;
                }
                model->SetTextureTrans(item->mTextureTrans[0], item->mTextureTrans[1]);
                model->SetMatrix(item->mMatrix);
                model->CalcMatrixStack(0, 0);
                model->SetColor(item->mColor);
                int mode;
                switch (item->mFlags & DRAW_BLEND_MASK) {
                case DRAW_BLEND_ADD:
                    mode = Material::MODE_ADD;
                    break;
                case DRAW_BLEND_MULTIPLY:
                    mode = Material::MODE_MULTIPLY;
                    break;
                case DRAW_BLEND_SCREEN:
                    mode = Material::MODE_SCREEN;
                    break;
                case DRAW_BLEND_SUBTRACT:
                    mode = Material::MODE_SUBTRACT;
                    break;
                case DRAW_BLEND_SUBTRACT2:
                    mode = Material::MODE_SUBTRACT2;
                    break;
                default:
                    mode = Material::MODE_SEMI;
                    break;
                }
                model->SetMaterialState(mode, (item->mFlags & DRAW_NO_LIGHT) == DRAW_NO_LIGHT,
                                        (item->mFlags & DRAW_FOG) == 0,
                                        (item->mFlags & DRAW_NO_DEPTH_TEST) == DRAW_NO_DEPTH_TEST,
                                        (item->mFlags & DRAW_NO_DEPTH_WRITE) == DRAW_NO_DEPTH_WRITE);
                if (RenderManager::instance_->GetLayerNo() == RenderManager::LAYER_REFLECT) {
                    model->SetAttribute(ModelBase::ATTRIBUTE_REFLECT | ModelBase::ATTRIBUTE_FORCE_REFLECT);
                } else {
                    model->ClearAttribute(ModelBase::ATTRIBUTE_REFLECT);
                    model->ClearAttribute(ModelBase::ATTRIBUTE_FORCE_REFLECT);
                }
                model->mScene = item->mScene;
                model->Prerender(RenderManager::instance_);
                model->Render(RenderManager::instance_);
            }
        }
        RenderManager::instance_->SetQueueEnabled(oldValue);
    }
    if (sStripNum != 0) {
        StateBlock state;
        state.mAlphaTest = 0;
        state.mAlphaFunc = 7;
        state.mAlphaRef = 0;
        state.mBlend = 1;
        state.mBlendSrc = 4;
        state.mBlendDst = 5;
        state.mCullBack = 1;
        state.mFog = 0;
        state.mDepthTest = 1;
        state.mDepthFunc = 2;
        state.mDepthWrite = 1;
        state.mUpdate = StateBlock::UPDATE_COLOR | StateBlock::UPDATE_ALPHA;
        GraphicsDevice::instance_->SetRenderStates(state);
        GraphicsDevice::instance_->SetRenderState(STATE_TYPE_CULL_BACK, 0);
        GraphicsDevice::instance_->SetBlend(4, 5);
        GXSetNumChans(1);
        GXSetNumTexGens(1);
        GXSetNumTevStages(1);
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
        GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
        GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
        GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0);
        GXSetTevKAlphaSel(GX_TEVSTAGE0, GX_TEV_KASEL_K0_A);
        GXSetTevDirect(GX_TEVSTAGE0);
        GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD1, GX_TEXMAP1, GX_COLOR0A0);
        GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_CPREV, GX_CC_ONE, GX_CC_ZERO);
        GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_APREV, GX_CA_TEXA, GX_CA_ZERO);
        GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevKColorSel(GX_TEVSTAGE1, GX_TEV_KCSEL_K0);
        GXSetTevKAlphaSel(GX_TEVSTAGE1, GX_TEV_KASEL_K0_A);
        GXSetTevDirect(GX_TEVSTAGE1);
        GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_RED);
        GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP1);
        GXSetChanAmbColor(GX_COLOR0A0, MakeGXColor(0, 0, 0, 0));
        GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
        GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
        GXSetTexCoordGen(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
        Matrix3x4 view = RenderManager::instance_->GetCamera().mViewMtx;
        GXLoadPosMtxImm(view.m, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
        GXClearVtxDesc();
        GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
        GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
        GXLightObj light;
        RenderManager::instance_->GetScene()->GetLight(0)->CreateLightObj(&light, view);
        GXLoadLightObjImm(&light, GX_LIGHT0);
        Matrix3x4 normal = GetTranspose(GetInverse(view));
        GXLoadNrmMtxImm(normal.m, GX_PNMTX0);

        SortByDepth(sBuckets, sStrips, sStripNum, BUCKET_NUM, sStripMaxDepth, sStripMinDepth);
        int isLit = 0;
        int hasTexture2 = 0;
        for (int i = BUCKET_NUM - 1; i >= 0; i--) {
            for (strip = static_cast<DrawStrip*>(sBuckets[i]); strip != 0;
                 strip = static_cast<DrawStrip*>(strip->mNext)) {
                if ((strip->mFlags & DRAW_WARP) == DRAW_WARP || (strip->mFlags & DRAW_BLUR) == DRAW_BLUR) {
                    if (sScreenNum < sScreenMax) {
                        sScreens[sScreenNum] = strip;
                        sScreenNum++;
                    }
                    continue;
                }
                if ((strip->mFlags & DRAW_NO_LIGHT) == DRAW_NO_LIGHT) {
                    if (isLit) {
                        GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE,
                                      GX_AF_NONE);
                        GXClearVtxDesc();
                        GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
                        GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
                        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
                        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
                        isLit = 0;
                    }
                    if ((strip->mFlags & DRAW_TEXTURE2) == DRAW_TEXTURE2) {
                        if (!hasTexture2) {
                            GXSetNumTevStages(2);
                            GXSetNumTexGens(2);
                            hasTexture2 = 1;
                        }
                    } else if (hasTexture2) {
                        GXSetNumTevStages(1);
                        GXSetNumTexGens(1);
                        hasTexture2 = 0;
                    }
                    SetDepthState(strip->mFlags);
                    SetStripBlend(strip);
                    if (RenderManager::instance_->GetLayerNo() == RenderManager::LAYER_REFLECT) {
                        GXLoadPosMtxImm(strip->mView.m, GX_PNMTX0);
                    }
                    SendStrip(strip->mVertexNum, strip->mVertices, &strip->mColor, 0, 0);
                } else {
                    if (!isLit) {
                        GXSetChanCtrl(GX_COLOR0, GX_TRUE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT0, GX_DF_CLAMP, GX_AF_NONE);
                        GXSetChanCtrl(GX_ALPHA0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE,
                                      GX_AF_NONE);
                        GXClearVtxDesc();
                        GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
                        GXSetVtxDesc(GX_VA_NRM, GX_DIRECT);
                        GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
                        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
                        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_NRM, GX_NRM_XYZ, GX_F32, 0);
                        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
                        isLit = 1;
                    }
                    // BUG: the number of the stages stays that of the last strip without light, with or without a
                    // second texture.
                    SetDepthState(strip->mFlags);
                    SetStripBlend(strip);
                    DrawLitStrip(strip, 0, 1);
                }
                // BUG: the strip has been sent already, so its fog is that of the strip before it.
                if ((strip->mFlags & DRAW_FOG) == DRAW_FOG) {
                    RenderManager::instance_->SetFog(strip->mScene->GetFog());
                } else {
                    RenderManager::instance_->ClearFog();
                }
            }
        }
        GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    }
}

void DrawScreenStrips() {
    if (sScreenNum == 0) {
        return;
    }
    GraphicsDevice::instance_->SetBlendMode(GraphicsDevice::BLEND_ALPHA);
    RenderManager::instance_->CopyFrameBuffer(0);
    GXSetNumChans(1);
    GXSetNumTexGens(2);
    GXSetNumTevStages(1);
    GXSetNumIndStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_ONE, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0);
    GXSetTevKAlphaSel(GX_TEVSTAGE0, GX_TEV_KASEL_K0_A);
    GXSetTevIndWarp(GX_TEVSTAGE0, GX_INDTEXSTAGE0, GX_TRUE, GX_FALSE, GX_ITM_0);
    GXSetIndTexOrder(GX_INDTEXSTAGE0, GX_TEXCOORD1, GX_TEXMAP1);
    GXSetIndTexCoordScale(GX_INDTEXSTAGE0, GX_ITS_1, GX_ITS_1);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD1, GX_TEXMAP2, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_CPREV, GX_CC_ONE, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_APREV, GX_CA_TEXA, GX_CA_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevKColorSel(GX_TEVSTAGE1, GX_TEV_KCSEL_K0);
    GXSetTevKAlphaSel(GX_TEVSTAGE1, GX_TEV_KASEL_K0_A);
    GXSetTevDirect(GX_TEVSTAGE1);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_RED);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP1);
    GXSetChanAmbColor(GX_COLOR0A0, MakeGXColor(0, 0, 0, 0));
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetTexCoordGen(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX1, GX_IDENTITY);
    GXLoadPosMtxImm(RenderManager::instance_->GetCamera().mViewMtx.m, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX1, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX1, GX_TEX_ST, GX_F32, 0);
    GraphicsDevice::instance_->SetTexture(0, &RenderManager::instance_->GetFrameBuffer());
    float width = GraphicsDevice::instance_->GetWidth();
    float height = GraphicsDevice::instance_->GetHeight();
    float indMtx[2][3] = {{0.5f, 0.0f, 0.0f}, {0.0f, 0.5f, 0.0f}};
    for (int i = 0; i < sScreenNum; i++) {
        const DrawStrip* item = sScreens[i];
        const Vertex* vertices = item->mVertices;
        if ((item->mFlags & DRAW_WARP) != DRAW_WARP) {
            continue;
        }
        SetDepthState(item->mFlags);
        GraphicsDevice::instance_->SetTexture(1, item->mTexture);
        if ((item->mFlags & DRAW_TEXTURE2) == DRAW_TEXTURE2 && item->mTexture2 != 0) {
            GraphicsDevice::instance_->SetTexture(2, item->mTexture2);
            GXSetNumTevStages(2);
        } else {
            GXSetNumTevStages(1);
        }
        GXSetChanMatColor(GX_COLOR0A0, (GXColor)item->mColor);
        indMtx[0][0] = 0.2f * item->mColor.r;
        indMtx[1][1] = 0.2f * item->mColor.r;
        GXSetIndTexMtx(GX_ITM_0, indMtx, 1);
        GraphicsDevice::instance_->ApplyRenderStates();
        GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, item->mVertexNum);
        for (int j = 0; j < item->mVertexNum; j++) {
            Vector3 screen = RenderManager::instance_->GetFrameBufferPosition(
                Vector3(vertices->mPosition.x, vertices->mPosition.y, vertices->mPosition.z));
            GXPosition3f32(vertices->mPosition.x, vertices->mPosition.y, vertices->mPosition.z);
            GXTexCoord2f32(screen.x / width, screen.y / height);
            GXTexCoord2f32(vertices->mU, vertices->mV);
            vertices++;
        }
    }

    // The picture is added seven times, each time a little closer to the center of the strip.
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetNumChans(1);
    GXSetNumTexGens(SCREEN_TEXTURE_NUM + 1);
    GXSetNumTevStages(SCREEN_TEXTURE_NUM + 1);
    GXSetNumIndStages(0);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP1, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0_R);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_RED);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP1);
    for (int i = 0; i < SCREEN_TEXTURE_NUM; i++) {
        GXSetTevOrder((GXTevStageID)(i + 1), (GXTexCoordID)(i + 1), GX_TEXMAP0, GX_COLOR_NULL);
        GXSetTevColorIn((GXTevStageID)(i + 1), GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, GX_CC_CPREV);
        GXSetTevAlphaIn((GXTevStageID)(i + 1), GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
        GXSetTevColorOp((GXTevStageID)(i + 1), GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevAlphaOp((GXTevStageID)(i + 1), GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevKColorSel((GXTevStageID)(i + 1), GX_TEV_KCSEL_K0_R);
        GXSetTevDirect((GXTevStageID)(i + 1));
        GXSetTexCoordGen((GXTexCoordID)(i + 1), GX_TG_MTX2x4, (GXTexGenSrc)(GX_TG_TEX1 + i), GX_IDENTITY);
    }
    GXSetTevKColor(GX_KCOLOR0, Color(1.0f / SCREEN_TEXTURE_NUM, 0.0f, 0.0f, 0.0f));
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    for (int i = 0; i < SCREEN_TEXTURE_NUM; i++) {
        GXSetVtxDesc((GXAttr)(GX_VA_TEX1 + i), GX_DIRECT);
    }
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    for (int i = 0; i < SCREEN_TEXTURE_NUM; i++) {
        GXSetVtxAttrFmt(GX_VTXFMT0, (GXAttr)(GX_VA_TEX1 + i), GX_TEX_ST, GX_F32, 0);
    }
    for (int i = 0; i < sScreenNum; i++) {
        const DrawStrip* item = sScreens[i];
        const Vertex* vertices = item->mVertices;
        if ((item->mFlags & DRAW_BLUR) != DRAW_BLUR) {
            continue;
        }
        SetDepthState(item->mFlags);
        GXSetChanMatColor(GX_COLOR0A0, (GXColor)item->mColor);
        GraphicsDevice::instance_->SetTexture(1, item->mTexture2 != 0 ? item->mTexture2 : item->mTexture);
        Vector3 centerPosition = RenderManager::instance_->GetFrameBufferPosition(item->mCenter);
        Vector2 center(centerPosition.x / width, centerPosition.y / height);
        GraphicsDevice::instance_->ApplyRenderStates();
        GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, item->mVertexNum);
        for (int j = 0; j < item->mVertexNum; j++) {
            Vector3 position = RenderManager::instance_->GetFrameBufferPosition(
                Vector3(vertices->mPosition.x, vertices->mPosition.y, vertices->mPosition.z));
            Vector2 screen(position.x / width, position.y / height);
            Vector2 step = (center - screen) * item->mColor.r * (1.0f / SCREEN_TEXTURE_NUM);
            GXPosition3f32(vertices->mPosition.x, vertices->mPosition.y, vertices->mPosition.z);
            GXTexCoord2f32(vertices->mU, vertices->mV);
            for (int k = 0; k < SCREEN_TEXTURE_NUM; k++) {
                GXTexCoord2f32(step.x * k + screen.x, step.y * k + screen.y);
            }
            vertices++;
        }
    }
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    sScreenNum = 0;
}

void UpdateEffects(NB_EFF_DIRECTOR* director, float step) {
    director->Update(step);
    director->UpdateLights(step);
}

void DrawEffects(NB_EFF_DIRECTOR* director, int drawGroup) {
    GraphicsDevice::instance_->SetBlendMode(GraphicsDevice::BLEND_ALPHA);
    ClearDrawLists();
    director->DrawParticles(drawGroup);
    DrawModelsAndStrips();
    DrawScreenStrips();
    GraphicsDevice::instance_->SetBlendMode(GraphicsDevice::BLEND_ALPHA);
}

void SendStrip(int num, const Vertex* vertices, const Color* color, const Vector3* center, int hasNormal) {
    Vector3 camera;
    if (hasNormal) {
        camera = RenderManager::instance_->GetCamera().GetPosition();
    }
    GXSetChanMatColor(GX_COLOR0A0, *color);
    GraphicsDevice::instance_->ApplyRenderStates();
    GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, num);
    for (int i = 0; i < num; i++) {
        GXPosition3f32(vertices[i].mPosition.x, vertices[i].mPosition.y, vertices[i].mPosition.z);
        if (hasNormal) {
            Vector3 position(vertices[i].mPosition.x, vertices[i].mPosition.y, vertices[i].mPosition.z);
            Vector3 fromCenter = (position - *center).GetNormalize();
            Vector3 toCamera = (camera - position).GetNormalize();
            Vector3 normal = (fromCenter + toCamera).GetNormalize();
            GXNormal3f32(normal.x, normal.y, normal.z);
        }
        GXTexCoord2f32(vertices[i].mU, vertices[i].mV);
    }
}

void AddStrip(int num, const Vertex* vertices, const Texture* texture, const Texture* texture2,
                            const Color* color, unsigned int flags, float arg6, int billboard, const Matrix3x4* view,
                            const Scene* scene) {
    if (sStripNum >= sStripMax) {
        return;
    }
    Vector3 position(0.0f, 0.0f, 0.0f);
    Vector3 center(0.0f, 0.0f, 0.0f);
    float depth = 999999.0f;
    for (int i = 0; i < num; i++) {
        center += vertices[i].mPosition;
    }
    center.x /= num;
    center.y /= num;
    center.z /= num;
    if (billboard) {
        position = *view * center;
        depth = position.z;
    } else {
        for (int i = 0; i < num; i++) {
            position = *view * vertices[i].mPosition;
            if (position.z < depth) {
                depth = position.z;
            }
        }
    }
    float fadeNear = (flags & DRAW_FADE_FAR) == DRAW_FADE_FAR ? 6.0f * sFadeNear : sFadeNear;
    if ((flags & DRAW_FADE_NEAR) == DRAW_FADE_NEAR && depth >= fadeNear) {
        return;
    }
    DrawStrip* strip = &sStrips[sStripNum];
    strip->mDepth = depth;
    strip->mNext = 0;
    strip->mTexture = texture;
    strip->mTexture2 = texture2;
    strip->mVertices = vertices;
    strip->mFlags = flags;
    strip->mVertexNum = num;
    strip->mColor = *color;
    if ((flags & DRAW_FADE_NEAR) == DRAW_FADE_NEAR) {
        float rate = -(depth - fadeNear) / sFadeNearWidth;
        strip->mColor.a = color->a * MIN(1.0f, rate);
    }
    strip->mCenter = center;
    strip->mUnk38 = arg6;
    strip->mView = *view;
    strip->mScene = scene;
    if (sStripMinDepth > depth) {
        sStripMinDepth = depth;
    }
    if (sStripMaxDepth < depth) {
        sStripMaxDepth = depth;
    }
    sStripNum++;
}

void AddModel(const Matrix3x4* matrix, ModelBase* model, const Color* color, unsigned int flags,
                            const float* textureTrans, const Matrix3x4* view, Scene* scene) {
    if (sModelNum >= sModelMax) {
        return;
    }
    Vector3 position = matrix->GetTranslation();
    position.Transform(*view);
    float depth = position.z;
    float fadeNear = (flags & DRAW_FADE_FAR) == DRAW_FADE_FAR ? 6.0f * sFadeNear : sFadeNear;
    if ((flags & DRAW_FADE_NEAR) == DRAW_FADE_NEAR && depth >= fadeNear) {
        return;
    }
    DrawModel* item = &sModels[sModelNum];
    item->mDepth = depth;
    item->mNext = 0;
    item->mModel = model;
    item->mMatrix = *matrix;
    item->mColor = *color;
    if ((flags & DRAW_FADE_NEAR) == DRAW_FADE_NEAR) {
        float rate = -(depth - fadeNear) / sFadeNearWidth;
        item->mColor.a = color->a * MIN(1.0f, rate);
    }
    item->mFlags = flags;
    item->mTextureTrans[0] = textureTrans[0];
    item->mTextureTrans[1] = textureTrans[1];
    item->mScene = scene;
    if (sModelMinDepth > depth) {
        sModelMinDepth = depth;
    }
    if (sModelMaxDepth < depth) {
        sModelMaxDepth = depth;
    }
    sModelNum++;
}

}  // namespace eff
}  // namespace atn
