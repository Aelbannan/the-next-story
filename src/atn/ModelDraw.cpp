#include "atn/ModelDraw.h"

#include <algorithm>
#include <math.h>
#include <revolution/GX.h>
#include <revolution/MTX.h>

#include "atn/DrawHelper.h"
#include "atn/GraphicsDevice.h"
#include "atn/LayerShadow.h"
#include "atn/Light.h"
#include "atn/LightList.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/ModelChunk.h"
#include "atn/ModelMaterialSet.h"
#include "atn/NodeChunk.h"
#include "atn/RenderConfig.h"
#include "atn/Scene.h"
#include "atn/ShaderManager.h"
#include "atn/TextureMatrix.h"

namespace atn {

static unsigned char sShadowAlphaTest;  // 0x8087EF28: the shadow of the material needs its texture
static unsigned char sDepthPass;        // 0x8087EF29: only the depth is drawn, before the model itself
static const Material* sMaterial;       // 0x8087EF2C: the last one that was set

// Texture of the material for a slot of the shader; both lists are sorted by type.
// The index goes on from the last call.
static inline const MaterialTexture* FindTexture(const Material* material, const Shader::Slot& slot, int& index) {
    int type = slot.GetType();
    int num = material->GetNumTextures();
    while (index < num && material->GetTextureType(index) < type) {
        index++;
    }
    if (index < num && type == material->GetTextureType(index)) {
        return material->GetTexture(index++);
    }
    return slot.mDefault;
}

// The same by the number of the slot. Inferred: the registers of LoadTextureMatrices need the slot to be read here.
static inline const MaterialTexture* FindTexture(const Material* material, int slotNo, int& index) {
    int num = material->GetNumTextures();
    int type = material->GetShader()->mSlots[slotNo].GetType();
    while (index < num && material->GetTextureType(index) < type) {
        index++;
    }
    if (index < num && type == material->GetTextureType(index)) {
        return material->GetTexture(index++);
    }
    return material->GetShader()->mSlots[slotNo].mDefault;
}

// Texture matrix of a texture.
static inline void GetTextureMatrix(Matrix3x4& matrix, const MaterialTexture* texture) {
    float scaleX = texture->GetScaleX();
    float scaleY = texture->GetScaleY();
    float transX = texture->GetTransX();
    float transY = texture->GetTransY();
    float rotate = texture->GetRotate();
    if (0.0f != rotate) {
        CalcTextureMatrix(matrix, scaleX, scaleY, sinf(rotate), cosf(rotate), transX, transY);
    } else {
        matrix.m[0][0] = scaleX;
        matrix.m[0][1] = 0.0f;
        matrix.m[0][2] = 0.0f;
        matrix.m[0][3] = scaleX * -transX;
        matrix.m[1][0] = 0.0f;
        matrix.m[1][1] = scaleY;
        matrix.m[1][2] = 0.0f;
        matrix.m[1][3] = scaleY * (transY - 1.0f) + 1.0f;
        matrix.m[2][0] = 0.0f;
        matrix.m[2][1] = 0.0f;
        matrix.m[2][2] = 1.0f;
        matrix.m[2][3] = 0.0f;
    }
}

// The same for its indirect stage.
static inline void GetIndirectMatrix(Matrix3x4& matrix, const MaterialTexture* texture) {
    float scaleX = texture->GetIndScaleX();
    float scaleY = texture->GetIndScaleY();
    float transX = texture->GetIndTransX();
    float transY = texture->GetIndTransY();
    float rotate = texture->GetIndRotate();
    if (0.0f != rotate) {
        CalcTextureMatrix(matrix, scaleX, scaleY, sinf(rotate), cosf(rotate), transX, transY);
    } else {
        matrix.m[0][0] = scaleX;
        matrix.m[0][1] = 0.0f;
        matrix.m[0][2] = 0.0f;
        matrix.m[0][3] = scaleX * -transX;
        matrix.m[1][0] = 0.0f;
        matrix.m[1][1] = scaleY;
        matrix.m[1][2] = 0.0f;
        matrix.m[1][3] = scaleY * (transY - 1.0f) + 1.0f;
        matrix.m[2][0] = 0.0f;
        matrix.m[2][1] = 0.0f;
        matrix.m[2][2] = 1.0f;
        matrix.m[2][3] = 0.0f;
    }
}

void ModelDraw::Draw() {
    Matrix3x4 view = RenderManager::Order()->GetCamera().GetViewMtx();
    if ((mAttributes & ModelBase::ATTRIBUTE_Z_PRE_PASS) && !gIsDepthOnly) {
        sDepthPass = 1;
        DrawNodes(mChunk->mNodes[0]);
        sDepthPass = 0;
    }
    DrawNodes(mChunk->mNodes[0]);
}

// Loads a matrix for positions and its inverse transpose for normals, which the caller loads once more. Inlined twice
// in atn::LoadMeshMatrices, the name is descriptive.
static inline void LoadMatrix(const Matrix3x4* matrices, int no, Matrix3x4& normal, unsigned int id) {
    const Matrix3x4& matrix = matrices[no];
    GXLoadPosMtxImm(matrix.m, id);
    PSMTXInvXpose(matrix.m, normal.m);
    normal.ClearTranslation();
    GXLoadNrmMtxImm(normal.m, id);
}

// Loads the matrices of a part of a mesh, those that are not loaded already.
void LoadMeshMatrices(const Material* material, const MeshChunk* mesh, const SubMeshChunk* subMesh,
                        const Matrix3x4* matrices, int* loaded) {  // 0x8009B9E8, name descriptive
    if (mesh->mMatrixNo != -1) {
        Matrix3x4 normal;
        LoadMatrix(matrices, mesh->mMatrixNo, normal, GX_PNMTX0);
        GXLoadPosMtxImm(normal.m, GX_PNMTX1);
        GXSetCurrentMtx(GX_PNMTX0);
    } else if ((!sShadowAlphaTest && gIsDepthOnly) || RenderConfig::instance_->mShowMips) {
        for (int i = 0; i < 10; i++) {
            int no = subMesh->mMatrixNo[i];
            if (no == -1) {
                break;
            }
            if (no != loaded[i]) {
                loaded[i] = no;
                GXLoadPosMtxImm(matrices[no].m, i * 3);
            }
        }
    } else {
        for (int i = 0; i < 10; i++) {
            int no = subMesh->mMatrixNo[i];
            if (no == -1) {
                break;
            }
            if (no != loaded[i]) {
                loaded[i] = no;
                Matrix3x4 normal;
                LoadMatrix(matrices, no, normal, i * 3);
                GXLoadTexMtxImm(normal.m, i * 3 + GX_TEXMTX0, GX_MTX_3x4);
            }
        }
    }
}

// Loads the texture matrices.
// 0x8009BB9C, name descriptive
void LoadTextureMatrices(const Material* material, const MeshChunk* mesh, const Matrix3x4* matrices) {
    const MaterialChunk* chunk = material->GetShader()->GetChunk();
    int postMtx = GX_PTTEXMTX0;
    for (int i = 0; i < chunk->GetTexCoordNum(); i++) {
        const MaterialTextureMatrix* texMatrix = chunk->GetTexMatrices()[i];
        const MaterialTextureCoord* gen = chunk->mTexCoords[i];
        int index = 0;
        const MaterialTexture* texture = FindTexture(material, material->GetShader()->GetSlotNo(i), index);
        Matrix3x4 matrix;
        GetTextureMatrix(matrix, texture);
        int kind = texMatrix->mMappingType;
        bool hasMatrices = mesh->mMatrixNo == -1;
        int matrixNo = mesh->mMatrixNo;
        switch (kind) {
        case TEX_MATRIX_MAPPING_MODEL:
            if (!hasMatrices) {
                GXLoadTexMtxImm(matrix.m, gen->mMatrix, GX_MTX_2x4);
            } else {
                GXLoadTexMtxImm(matrix.m, postMtx, GX_MTX_3x4);
                postMtx += 3;
            }
            break;
        case TEX_MATRIX_MAPPING_ENVIRONMENT:
        case TEX_MATRIX_MAPPING_LIGHT:
        case TEX_MATRIX_MAPPING_HALF_VECTOR:
        case TEX_MATRIX_MAPPING_CAMERA: {
            if (!hasMatrices) {
                if (kind != TEX_MATRIX_MAPPING_CAMERA) {
                    Matrix3x4 normal = matrices[matrixNo];
                    normal.ClearTranslation();
                    GXLoadTexMtxImm(normal.m, gen->mMatrix, GX_MTX_3x4);
                } else {
                    GXLoadTexMtxImm(matrices[matrixNo].m, gen->mMatrix, GX_MTX_3x4);
                }
            }
            Matrix3x4 view = RenderManager::instance_->GetTextureMatrix(texMatrix->mMappingType, texMatrix->mCameraNo,
                                                                  texMatrix->mLightNo, 0);
            // The calculated coordinates have the translation in the third column.
            std::swap(matrix.m[0][2], matrix.m[0][3]);
            std::swap(matrix.m[1][2], matrix.m[1][3]);
            Matrix3x4 result;
            PSMTXConcat(matrix.m, view.m, result.m);
            GXLoadTexMtxImm(result.m, postMtx, GX_MTX_3x4);
            postMtx += 3;
            break;
        }
        }
    }
}

void SetChannels(const Material* material);  // 0x8009C508, name descriptive
void SetTextures(const Material* material);  // 0x8009C688, name descriptive
void SetIndirectMatrices(const Material* material);  // 0x8009C84C, name descriptive
void SetLightMap(const Material* material);  // 0x8009DCE0, name descriptive

// Colors that depend on the scene and on the model: the color of the material times that of the model, the ambient
// light of the scene times that of the material. Inline asm: the original reads and writes the bytes of the colors
// through GQR6, the same in both copies (0x8009C05C, 0x8009C2F8).
static inline void SetSceneColors(const Material* material, const Scene* scene, const Color& color) {
    GXColor matColor = material->GetMatColor();
    GXColor ambColor;
    Color matAmbient(material->GetAmbColor());
    register const Color* matAmb = &matAmbient;
    register GXColor* matCol = &matColor;
    register GXColor* ambCol = &ambColor;
    register const Color* modelColor = &color;
    register const Color* sceneAmb = &scene->mAmbient;
    OSSetGQR6(OS_GQR_TYPE_U8, 0);
    register float toFloat = 1.0f / 255.0f;
    register float toByte = 255.0f;
    asm {
        psq_l f2, 0(matCol), 0, 6
        psq_l f3, 2(matCol), 0, 6
        ps_muls0 f2, f2, toFloat
        psq_l f4, 0(modelColor), 0, 0
        ps_muls0 f3, f3, toFloat
        psq_l f5, 8(modelColor), 0, 0
        psq_l f6, 0(sceneAmb), 0, 0
        ps_mul f2, f2, f4
        psq_l f8, 0(matAmb), 0, 0
        ps_mul f3, f3, f5
        psq_l f7, 8(sceneAmb), 0, 0
        psq_l f9, 8(matAmb), 0, 0
        ps_mul f6, f6, f8
        ps_muls0 f2, f2, toByte
        ps_mul f7, f7, f9
        ps_muls0 f3, f3, toByte
        ps_muls0 f6, f6, toByte
        ps_muls0 f7, f7, toByte
        psq_st f2, 0(matCol), 0, 6
        psq_st f3, 2(matCol), 0, 6
        psq_st f6, 0(ambCol), 0, 6
        psq_st f7, 2(ambCol), 0, 6
    }
    GXSetChanMatColor(GX_COLOR0A0, matColor);
    if (material->mMatSrc == 1) {
        GXSetTevKColor(GX_KCOLOR1, matColor);
    } else {
        // Each inlined copy of this literal has its own constant (0x80880C50, 0x80880C54); a named local has only one.
        GXSetTevKColor(GX_KCOLOR1, (GXColor){0xFF, 0xFF, 0xFF, 0xFF});
    }
    GXSetTevKColor(GX_KCOLOR2, scene->mLightSurround);
    GXSetChanAmbColor(GX_COLOR0A0, ambColor);
    if (material->mLighting != 0) {
        GraphicsDevice* device = GraphicsDevice::instance_;
        device->SetLight(0, scene->GetLight(0));
    }
}

// Colors that depend on the material alone. An inline function of the original: its locals lie between those of the two
// uses of SetSceneColors on the stack (0x8009C1C4). The name is descriptive.
static inline void SetMaterialColors(const Material* material) {
    const MaterialChunk* chunk = material->mShader->mChunk;
    GXColor specular = material->GetSpecColor();
    sMaterial = material;
    GXSetChanMatColor(GX_COLOR1A1, specular);
    GXSetChanAmbColor(GX_COLOR1A1, chunk->mSpecAmbColor);
    GXColor konst = material->mShader->mChunk->mKonstColors[0];
    u8 red = material->mReflectivity;
    u8 green = material->mUnk40;
    konst.r = red;
    konst.g = green;
    GXSetTevKColor(GX_KCOLOR0, konst);
    GXSetTevColor(GX_TEVREG0, material->mRegColor[0]);
    GXSetTevColor(GX_TEVREG1, material->mRegColor[1]);
    GXSetTevColor(GX_TEVREG2, material->mRegColor[2]);
}

void SetMaterial(const MeshChunk* mesh, const Material* material, const Scene* scene, const Color& color) {
    if (material == 0) {
        sMaterial = 0;
        return;
    }
    if (material->mState.mFog) {
        RenderManager::instance_->SetFog(scene->mFog);
    } else {
        RenderManager::instance_->ClearFog();
    }
    if (material == sMaterial && RenderConfig::instance_->mMaterialDelta) {
        SetLightMap(material);
        SetSceneColors(material, scene, color);
        return;
    }
    SetMaterialColors(material);
    SetSceneColors(material, scene, color);
    SetChannels(material);
    SetTextures(material);
    SetIndirectMatrices(material);
    GraphicsDevice* device = GraphicsDevice::instance_;
    device->SetRenderStates(material->mState);
    GXSetTevSwapModeTable(GX_TEV_SWAP3, (GXTevColorChan)material->GetColorSwap().r,
                          (GXTevColorChan)material->GetColorSwap().g, (GXTevColorChan)material->GetColorSwap().b,
                          (GXTevColorChan)material->GetColorSwap().a);
    // The reflection turns the triangles around.
    if (RenderManager::instance_->mLayerNo == RenderManager::LAYER_REFLECT && material->IsCullBack() == 1) {
        device->SetRenderState(STATE_TYPE_CULL_BACK, 2);
    }
    GraphicsDevice::instance_->ApplyRenderStates();
}

// Sets the color channels and their lights.
void SetChannels(const Material* material) {
    const MaterialChunk* chunk = material->mShader->mChunk;
    for (int i = 0; i < chunk->mChannelNum; i++) {
        const MaterialChannelCtrl& channel = chunk->mChannels[i];
        GXAttnFn attenuation = GX_AF_SPOT;
        if (channel.mAttenuation == 0) {
            attenuation = GX_AF_SPEC;
        }
        int lights = GX_LIGHT0;
        bool isLit = false;
        if (material->mLighting == -1 || channel.IsAlpha()) {
            isLit = channel.mIsLit != 0;
        } else if (material->mLighting == 3) {
            isLit = true;
        } else if (attenuation == GX_AF_SPEC && (material->mLighting & 2)) {
            isLit = true;
        }
        if (RenderConfig::instance_->mForceLightingOff) {
            isLit = false;
        }
        if (isLit) {
            const NearLights& nearLights = LightList::instance_->FindNearLights();
            for (int j = 0; j < nearLights.mCount; j++) {
                lights |= 1 << (j + 2);
                GraphicsDevice::instance_->SetLight(j + 2, nearLights.mLights[j]);
            }
        }
        int matSrc;
        int ambSrc;
        if ((channel.mChannel & 1) == 0) {
            matSrc = material->mMatSrc;
            ambSrc = material->mAmbSrc;
        } else {
            matSrc = material->mSpecSrc;
            ambSrc = material->mSpecAmbSrc;
        }
        GXSetChanCtrl(channel.mChannel, isLit, (GXColorSrc)ambSrc, (GXColorSrc)matSrc,
                      attenuation != GX_AF_SPEC ? lights : GX_LIGHT1, (GXDiffuseFn)channel.mDiffuse,
                      attenuation);
    }
}

// Sets the textures.
void SetTextures(const Material* material) {
    const Shader* shader = material->GetShader();
    int index = 0;
    unsigned int num = shader->mSlots.size();
    for (int i = 0; i < num; i++) {
        const Shader::Slot& slot = shader->mSlots[i];
        const Texture* texture = 0;
        int type = slot.GetType();
        switch (type) {
        case TEXTURE_TYPE_REFLECT1:
            texture = &RenderManager::instance_->GetReflectTexture();
            break;
        case TEXTURE_TYPE_OUTLINE_MASK1:
            texture = &RenderManager::instance_->GetReflectTexture2();
            break;
        case TEXTURE_TYPE_FRAME_BUFFER1:
            texture = &RenderManager::instance_->mFrameBuffer;
            break;
        default: {
            const MaterialTexture* materialTexture = FindTexture(material, shader->mSlots[i], index);
            if (materialTexture != 0) {
                if (materialTexture->mTexture != 0 && materialTexture->mTexture->IsValid()) {
                    texture = materialTexture->mTexture;
                } else if (shader->mSlots[i].mDefault != 0) {
                    texture = shader->mSlots[i].mDefault->mTexture;
                }
            }
            break;
        }
        }
        if (type == TEXTURE_TYPE_LIGHT_MAP1 && RenderConfig::instance_->mDebugParam.mDisableLightMap) {
            texture = &DrawHelper::instance_->mGray;
        }
        if (texture == 0) {
            texture = DrawHelper::instance_->GetWhiteTexture();
        }
        GraphicsDevice::instance_->SetTexture(shader->mSlots[i].mMap, texture);
    }
}

// Sets the matrices of the indirect textures.
void SetIndirectMatrices(const Material* material) {
    const Shader* shader = material->GetShader();
    const MaterialChunk* chunk = shader->mChunk;
    for (int i = 0; i < chunk->mIndMatrixNum; i++) {
        MaterialIndirectStage stage = chunk->mIndStages[i];
        const Shader::Slot& slot = material->GetShader()->mSlots.GetData()[shader->mSlotNo[stage.mTexture]];
        int index = 0;
        const MaterialTexture* texture = FindTexture(material, slot, index);
        Matrix3x4 matrix;
        GetIndirectMatrix(matrix, texture);
        float indMatrix[2][3];
        indMatrix[0][0] = matrix.m[0][0];
        indMatrix[0][1] = matrix.m[0][1];
        indMatrix[0][2] = matrix.m[0][2];
        indMatrix[1][0] = matrix.m[1][0];
        indMatrix[1][1] = matrix.m[1][1];
        indMatrix[1][2] = matrix.m[1][2];
        // GX takes values from -1 to 1 and an exponent.
        int scale = 0;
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
            // BUG: only the largest value is tested, so a value below -1 is not noticed if another one is above it.
            if (max >= 1.0f || max < -1.0f) {
                for (int row = 0; row < 2; row++) {
                    for (int column = 0; column < 3; column++) {
                        indMatrix[row][column] *= 0.5f;
                    }
                }
                isScaled = true;
                if (!isFirst) {
                    scale++;
                }
                isFirst = false;
            }
        } while (isScaled);
        GXSetIndTexMtx((GXIndTexMtxID)(i + GX_ITM_0), indMatrix, scale);
    }
}

// Sets the material for the shadow, a color that gets lighter with the distance. The model of the shadow LOD has no
// alpha test.
void SetShadowMaterial(const MeshChunk* mesh, const Material* material, const Shader* shader, bool isShadowLod,
                        float distance) {  // 0x8009CC28, name descriptive
    static float sFadeStart = 0.8f;  // 0x8087D818

    RenderManager::instance_->ClearFog();
    Color color = RenderConfig::instance_->mShadow.mColor;
    int kind = RenderConfig::instance_->mShadow.mMode;
    if (RenderManager::instance_->mScene->mHasShadow) {
        color = RenderManager::instance_->mScene->mShadow.mColor;
        kind = RenderManager::instance_->mScene->mShadow.mMode;
    }
    float end = RenderConfig::instance_->mShadow.mCullDistance;
    float start = end * sFadeStart;
    float rate = 0.0f;
    if (distance > start) {
        rate = (distance - start) / (end - start);
    }
    color.r = (1.0f - color.r) * (1.0f - rate);
    color.g = (1.0f - color.g) * (1.0f - rate);
    color.b = (1.0f - color.b) * (1.0f - rate);
    if (kind == 1) {
        color.r = 1.0f - color.r;
        color.g = 1.0f - color.g;
        color.b = 1.0f - color.b;
        color.a = 1.0f;
    }
    GXColor matColor = color;
    int alphaTest = !isShadowLod;
    if (alphaTest) {
        alphaTest = material->IsAlphaTest();
    }
    sShadowAlphaTest = alphaTest != 0;
    GXSetChanMatColor(GX_COLOR0A0, matColor);
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_CLAMP, GX_AF_NONE);
    GraphicsDevice* device = GraphicsDevice::instance_;
    if (alphaTest) {
        device->SetRenderState(STATE_TYPE_BLEND, 1);
        device->SetRenderState(STATE_TYPE_ALPHA_TEST, 1);
        device->SetRenderState(STATE_TYPE_ALPHA_FUNC, GX_GREATER);
        device->SetRenderState(STATE_TYPE_ALPHA_REF, 0x40);
        device->ApplyRenderStates();
        const MaterialTexture* texture = material->GetTextureByType(TEXTURE_TYPE_ALPHA1);
        if (texture == 0) {
            texture = material->GetTextureByType(TEXTURE_TYPE_COLOR1);
        }
        device->SetTexture(0, texture->mTexture);
        Matrix3x4 matrix;
        GetTextureMatrix(matrix, texture);
        bool hasMatrices = mesh->mMatrixNo == -1;
        GXSetNumTevStages(1);
        GXSetNumTexGens(1);
        GXSetTevSwapModeTable(GX_TEV_SWAP3, (GXTevColorChan)material->GetColorSwap().r,
                              (GXTevColorChan)material->GetColorSwap().g, (GXTevColorChan)material->GetColorSwap().b,
                              (GXTevColorChan)material->GetColorSwap().a);
        GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP3);
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
        GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC);
        GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_TEXA);
        GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        if (!hasMatrices) {
            GXLoadTexMtxImm(matrix.m, GX_TEXMTX0, GX_MTX_2x4);
            GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX0, GX_FALSE, GX_PTIDENTITY);
        } else {
            GXLoadTexMtxImm(matrix.m, GX_PTTEXMTX0, GX_MTX_3x4);
            GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTTEXMTX0);
        }
    } else {
        device->SetRenderState(STATE_TYPE_BLEND, 0);
        device->SetRenderState(STATE_TYPE_ALPHA_TEST, 0);
        device->ApplyRenderStates();
        GXSetNumTevStages(1);
        GXSetNumTexGens(0);
        GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
        GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    }
}

// Sets a texture that shows the level of the mipmaps instead of the material.
void SetMipmapMaterial(const Material* material) {  // 0x8009D1A4, name descriptive
    GXColor white = {0xFF, 0xFF, 0xFF, 0xFF};
    GXSetChanMatColor(GX_COLOR0A0, white);
    GXSetChanMatColor(GX_COLOR1A1, white);
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_CLAMP, GX_AF_NONE);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GXSetNumTexGens(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);  // the same call again
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);

    static int isLoaded = 0;
    static Texture mip64;
    static Texture mip128;
    static Texture mip256;
    static Texture mip512;
    static Texture mip1024;
    if (!isLoaded) {
        isLoaded = 1;
        mip64.LoadRequestWait("common/mip64.texture");
        mip128.LoadRequestWait("common/mip128.texture");
        mip256.LoadRequestWait("common/mip256.texture");
        mip512.LoadRequestWait("common/mip512.texture");
        mip1024.LoadRequestWait("common/mip1024.texture");
    }
    int width = 0;
    for (int i = 0; i < material->mShader->mChunk->mTexMapNum; i++) {
        const MaterialTexture* texture = material->GetTexture(i);
        if (texture->mType == TEXTURE_TYPE_COLOR1) {
            if (texture->GetTexture()->IsValid()) {
                width = GXGetTexObjWidth(&texture->GetTexture()->mTexObj);
            }
            break;
        }
    }
    Texture* texture;
    if (width > 512) {
        texture = &mip1024;
    } else if (width > 256) {
        texture = &mip512;
    } else if (width > 128) {
        texture = &mip256;
    } else if (width > 64) {
        texture = &mip128;
    } else {
        texture = &mip64;
    }
    int anisotropy = RenderConfig::instance_->mTexAnisotropy;
    int edgeLod = 0;
    if (anisotropy != 0) {
        edgeLod = RenderConfig::instance_->mTexEdgeFilter;
    }
    float lodBias = RenderConfig::instance_->mTexMipBias;
    int maxLod = texture->GetNumMipLevels() - 1;
    GXInitTexObjLOD(&texture->mTexObj, GX_LIN_MIP_LIN, GX_LINEAR, 0.0f, maxLod, lodBias, GX_FALSE, edgeLod,
                    (GXAnisotropy)anisotropy);
    GraphicsDevice::instance_->SetTexture(0, texture);
}

void ModelDraw::DrawMesh(const NodeChunk* node, const NodeDisplayList* displayList, int hasShadow) {
    int materialNo = mMaterialNo->size() != 0 ? (*mMaterialNo)[displayList->mMaterialNo] : displayList->mMaterialNo;
    const MeshChunk* mesh = mChunk->mMeshes[displayList->mMeshNo];
    const Material* material;
    if (materialNo >= 0) {
        if (mMaterialVisible != 0 && !mMaterialVisible[materialNo]) {
            return;
        }
        material = mMaterialSet->mMaterials[materialNo];
    } else {
        material = ShaderManager::instance_->GetSystemMaterial(materialNo);
    }
    if (material == 0) {
        return;
    }
    if (sDepthPass && !HasFlag(material->mFlags, Material::FLAG_Z_PRE_PASS)) {
        return;
    }
    const IRenderLayer* layer = RenderManager::instance_->GetLayer(RenderManager::instance_->mLayerNo);
    unsigned char pass = material->mPass;
    if (!gIsDepthOnly && (pass & layer->GetPassMask()) != pass) {
        return;
    }

    int flags = 0;
    if (mesh->mMatrixNo == -1) {
        flags |= GraphicsDevice::MATERIAL_FLAG_FIXED_COORDS;
    }
    const RenderConfig* config = RenderConfig::instance_;
    if (config->mForceCoverage) {
        flags |= GraphicsDevice::MATERIAL_FLAG_COVERAGE;
    } else if ((TestAttribute(ModelBase::ATTRIBUTE_SHADOW_RECEIVER) && config->mShadow.mEnabled) ||
               config->mSelfShadow) {
        if (hasShadow) {
            if (config->mForceDepth) {
                flags |= GraphicsDevice::MATERIAL_FLAG_DEPTH_SHADOW;
            } else if (config->mForceProject) {
                flags |= GraphicsDevice::MATERIAL_FLAG_PROJECTED_SHADOW;
            } else if (TestAttribute(ModelBase::ATTRIBUTE_SHADOW_PROJ) ||
                       HasFlag(material->mFlags, Material::FLAG_PROJECT_SHADOW)) {
                flags |= GraphicsDevice::MATERIAL_FLAG_PROJECTED_SHADOW;
            } else {
                flags |= GraphicsDevice::MATERIAL_FLAG_DEPTH_SHADOW;
            }
        }
        if (config->mNoDepth) {
            flags &= ~GraphicsDevice::MATERIAL_FLAG_DEPTH_SHADOW;
        }
    } else if (TestAttribute(ModelBase::ATTRIBUTE_COVERAGE_RECEIVER) && config->mEnableCoverage) {
        flags |= GraphicsDevice::MATERIAL_FLAG_COVERAGE;
    }
    if (config->mCloudsEnabled) {
        // The shadow of the clouds, on characters or on the background.
        bool hasClouds = (HasFlag(mScene->mCloudTargets, Scene::CLOUD_TARGET_CHARA) &&
                          TestAttribute(ModelBase::ATTRIBUTE_COVERAGE_RECEIVER)) ||
                         (HasFlag(mScene->mCloudTargets, Scene::CLOUD_TARGET_MAP) &&
                          TestAttribute(ModelBase::ATTRIBUTE_SHADOW_RECEIVER)) ||
                         TestAttribute(ModelBase::ATTRIBUTE_CLOUD_MAP);
        hasClouds = hasClouds && !TestAttribute(ModelBase::ATTRIBUTE_NO_CLOUD_MAP);
        if (hasClouds) {
            if (mScene->GetCloudMap() != 0) {
                flags |= GraphicsDevice::MATERIAL_FLAG_CLOUDS;
            }
        }
    }
    if (TestAttribute(ModelBase::ATTRIBUTE_TEXTURE_PROJECT)) {
        flags |= GraphicsDevice::MATERIAL_FLAG_PROJECTION;
        if ((flags & GraphicsDevice::MATERIAL_FLAG_CLOUDS) && (flags & GraphicsDevice::MATERIAL_FLAG_COVERAGE)) {
            flags &= ~GraphicsDevice::MATERIAL_FLAG_COVERAGE;
        }
    }
    flags &= layer->GetFlagMask();
    if (mIsShadowLod) {
        flags |= GraphicsDevice::MATERIAL_FLAG_SHADOW_LOD;
    }

    const StreamArrayDesc* arrays = mesh->mHeader.mVersion >= 2 ? mesh->mArrays
                                                                 : mModel->GetStreamArrays(displayList->mMeshNo);
    int priority = !gIsDepthOnly ? material->mSortPriority : 0;
    DeferredMeshCommand command(flags, material, mesh, mDrawMtx, mScene,
                                mModel->GetVertexDescriptor(displayList->mMeshNo), arrays, 0, *mColor, mProjection,
                                mSwapParamPack);
    command.mName = mChunk->mMaterialNames[displayList->mMaterialNo].name;
    float distance = 0.0f;
    if (gIsDepthOnly) {
        const LayerShadow* shadow =
            static_cast<const LayerShadow*>(RenderManager::instance_->mLayers[RenderManager::LAYER_SHADOW]);
        distance = (shadow->GetCamera().GetPosition() - mSphere.mCenter).GetLength();
    }
    if (flags & GraphicsDevice::MATERIAL_FLAG_COVERAGE) {
        command.mCoverageMap = mLightCoverage != 0 ? mLightCoverage : mScene->GetCoverageMap(mSphere);
    }
    if (RenderManager::instance_->HasQueue() &&
        (RenderConfig::instance_->mDeferred || RenderManager::instance_->mLayerNo == RenderManager::LAYER_3D_ALPHA)) {
        RenderManager::instance_->AddMeshCommand(command);
    } else if (priority > 0) {
        RenderManager::instance_->AddMeshCommand(command);
    } else {
        DrawMeshCommand(&command, distance);
    }
}

// Sets only the light map.
void SetLightMap(const Material* material) {
    const Shader* shader = material->mShader;
    int index = 0;
    for (int i = 0; i < shader->mSlots.size(); i++) {
        int map = shader->mSlots[i].GetMap();
        int type = shader->mSlots[i].GetType();
        if (type == TEXTURE_TYPE_LIGHT_MAP1) {
            const MaterialTexture* materialTexture = FindTexture(material, shader->mSlots[i], index);
            const Texture* texture = 0;
            if (materialTexture != 0) {
                if (materialTexture->mTexture != 0 && materialTexture->mTexture->IsValid()) {
                    texture = materialTexture->mTexture;
                } else if (shader->mSlots[i].mDefault != 0) {
                    texture = shader->mSlots[i].mDefault->mTexture;
                }
            }
            if (type == TEXTURE_TYPE_LIGHT_MAP1 && RenderConfig::instance_->mDebugParam.mDisableLightMap) {
                texture = &DrawHelper::instance_->mGray;
            }
            if (texture == 0) {
                texture = DrawHelper::instance_->GetWhiteTexture();
            }
            GraphicsDevice::instance_->SetTexture(map, texture);
        }
    }
}

void DrawMeshCommand(const DeferredMeshCommand* command, float distance) {
    int flags = command->mFlags;
    const Material* material = command->mMaterial;
    const MeshChunk* mesh = command->mMesh;
    const VertexDescriptor* descriptor = command->mDescriptor;
    const StreamArrayDesc* arrays = command->mArrays;
    Scene* scene = command->mScene;
    const Matrix3x4* matrices = command->mMatrices;
    const Shader* shader = material->GetShader();
    RenderManager::instance_->SetScene(scene);
    if (command->mSwapParamPack.mBeginFunc != 0) {
        command->mSwapParamPack.mBeginFunc(command->mSwapParamPack.mInstance, command->mSwapParamPack.mModel);
    }
    if (gIsDepthOnly) {
        SetShadowMaterial(mesh, material, shader, (flags & GraphicsDevice::MATERIAL_FLAG_SHADOW_LOD) != 0, distance);
    } else if (RenderConfig::instance_->mShowMips) {
        SetMipmapMaterial(material);
    } else {
        SetMaterial(mesh, material, scene, command->mColor);
        if ((flags & GraphicsDevice::MATERIAL_FLAG_PROJECTION) == GraphicsDevice::MATERIAL_FLAG_PROJECTION &&
            (command->mProjection->mFlags & TextureProjectEffect::FLAG_ALPHA_TEST)) {
            GraphicsDevice* device = GraphicsDevice::instance_;
            device->SetRenderState(STATE_TYPE_ALPHA_TEST, 1);
            device->SetRenderState(STATE_TYPE_ALPHA_FUNC, GX_GREATER);
            device->SetRenderState(STATE_TYPE_ALPHA_REF, 0xC0);
            device->ApplyRenderStates();
        }
        CoverageMap* coverageMap = command->mCoverageMap;
        if (mesh->mNormalNo != -1) {
            RenderConfig::instance_->mSimpleProject = 0;
        } else {
            RenderConfig::instance_->mSimpleProject = 1;
        }
        GraphicsDevice::instance_->SetMaterialStages(shader->mChunk, flags, coverageMap, scene->GetCloudMap(),
                                                     command->mProjection);
        const MaterialChunk* chunk = shader->mChunk;
        int stage = chunk->mStageNum - 1;
        const TEVStageColor& last = chunk->mStages[stage].mColor;
        GXSetTevColorOp((GXTevStageID)stage, (GXTevOp)last.mOp, (GXTevBias)last.mBias,
                        (GXTevScale)material->mBrightness, last.mClamp, (GXTevRegID)last.mReg);
    }

    GraphicsDevice::instance_->SetVertexDescriptor(descriptor);
    while (arrays->mAttr != GX_VA_NULL) {
        GXSetArray(arrays->mAttr, arrays->mData, arrays->mStride);
        arrays++;
    }
    if (!gIsDepthOnly && !RenderConfig::instance_->mShowMips) {
        LoadTextureMatrices(material, mesh, matrices);
    }
    int loaded[10];
    for (int i = 0; i < 10; i++) {
        loaded[i] = -1;
    }
    if (sDepthPass) {
        GraphicsDevice* device = GraphicsDevice::instance_;
        device->SetRenderState(STATE_TYPE_UPDATE, 0);
        device->SetZMode(1, 2, true);
        device->ApplyRenderStates();
        for (int i = 0; i < mesh->mSubMeshNum; i++) {
            const SubMeshChunk* subMesh = mesh->mSubMeshes[i];
            LoadMeshMatrices(material, mesh, subMesh, matrices, loaded);
            GXCallDisplayList(subMesh->mDisplayList->mData, subMesh->mDisplayList->mSize);
        }
        device->SetRenderStates(material->mState);
        device->ApplyRenderStates();
    } else {
        for (int i = 0; i < mesh->mSubMeshNum; i++) {
            const SubMeshChunk* subMesh = mesh->mSubMeshes[i];
            LoadMeshMatrices(material, mesh, subMesh, matrices, loaded);
            GXCallDisplayList(subMesh->mDisplayList->mData, subMesh->mDisplayList->mSize);
        }
    }
    if (command->mSwapParamPack.mEndFunc != 0) {
        command->mSwapParamPack.mEndFunc(command->mSwapParamPack.mInstance, command->mSwapParamPack.mModel);
    }
    sShadowAlphaTest = 0;
}

}  // namespace atn
