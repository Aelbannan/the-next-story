#include "atn/Model.h"

#include <algorithm>
#include <float.h>
#include <math.h>
#include <revolution/MTX.h>
#include <revolution/OS.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <boost/bind.hpp>

#include "atn/CompositeIntensityTintMulti.h"
#include "atn/Crc.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/ErrorMessage.h"
#include "atn/File.h"
#include "atn/GraphicsDevice.h"
#include "atn/MathUtil.h"
#include "atn/MemoryManager.h"
#include "atn/ModelDraw.h"
#include "atn/NodeMatrixParam.h"
#include "atn/PBoneBasic.h"
#include "atn/PBoneOutForce.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/Scene.h"
#include "atn/ShaderManager.h"
#include "atn/StringUtil.h"
#include "atn/Vector2.h"

#include "Random.h"
#include "std/map.h"
#include "tns/draw_distance.hpp"
#include "tns/frame_rate.hpp"

namespace atn {

ModelMaterialSet::~ModelMaterialSet() {
    for (unsigned int i = 0; i < mMaterials.size(); i++) {
        delete mMaterials[i];
    }
}

void ModelMaterialSet::ReleaseTextures() {
    for (unsigned int i = 0; i < mMaterials.size(); i++) {
        for (int j = 0; j < mMaterials[i]->GetNumTextures(); j++) {
            Texture* texture = mMaterials[i]->GetTexture(j)->GetTexture();
            if (texture != 0) {
                texture->Release();
            }
        }
    }
}

int ModelMaterialSet::HasValidTexture() const {
    for (unsigned int i = 0; i < mMaterials.size(); i++) {
        for (int j = 0; j < mMaterials[i]->GetNumTextures(); j++) {
            if (mMaterials[i]->GetTexture(j)->GetTexture() != 0 &&
                mMaterials[i]->GetTexture(j)->GetTexture()->IsValid()) {
                return 1;
            }
        }
    }
    return 0;
}

// Inlined in ModelBase::IsLoading, removed by the linker. The names of the two are descriptive.
int ModelMaterialSet::IsTextureLoading() const {
    int loading = 0;
    for (unsigned int i = 0; i < mMaterials.size(); i++) {
        for (int j = 0; j < mMaterials[i]->GetNumTextures(); j++) {
            Texture* texture = mMaterials[i]->GetTexture(j)->GetTexture();
            if (texture != 0 && texture->IsLoading()) {
                loading = 1;
            }
        }
    }
    return loading;
}

void ModelMaterialSet::InitMaterials() {
    for (unsigned int i = 0; i < mMaterials.size(); i++) {
        mMaterials[i]->UpdateTextures();
    }
}

ModelBase::Lod::Lod() : mChunk(0), mDistance(0.0f) {}

ModelBase::Lod::~Lod() {
    mHandle.Release();
}

void ModelNodeVariation::Set(const char* name, const Vector3& translation, const Vector3& rotation,
                             const Vector3& scale, unsigned int flags) {
    mNameCrc = crc32(name);
    mTranslation = translation;
    mRotation = rotation;
    mScale = scale;
    mFlags = flags;
    if (!(fabsf(translation.x) < FLT_EPSILON && fabsf(translation.y) < FLT_EPSILON &&
          fabsf(translation.z) < FLT_EPSILON)) {
        mFlags |= FLAG_TRANSLATION;
    }
    if (!(fabsf(rotation.x) < FLT_EPSILON && fabsf(rotation.y) < FLT_EPSILON && fabsf(rotation.z) < FLT_EPSILON)) {
        mFlags |= FLAG_ROTATION;
    }
    if (!(fabsf(scale.x - 1.0f) < FLT_EPSILON && fabsf(scale.y - 1.0f) < FLT_EPSILON &&
          fabsf(scale.z - 1.0f) < FLT_EPSILON)) {
        mFlags |= FLAG_SCALE;
    }
}

void ModelNodeVariation::Parse(CsvTab& csv) {
    char name[256];
    strcpy(name, csv.GetNextCell());
    float x = atof(csv.GetNextCell());
    float y = atof(csv.GetNextCell());
    float z = atof(csv.GetNextCell());
    Vector3 translation(x, y, z);
    x = atof(csv.GetNextCell());
    y = atof(csv.GetNextCell());
    z = atof(csv.GetNextCell());
    Vector3 rotation(x, y, z);
    x = atof(csv.GetNextCell());
    y = atof(csv.GetNextCell());
    z = atof(csv.GetNextCell());
    Vector3 scale(x, y, z);
    unsigned int flags = atoi(csv.GetNextCell());
    Set(name, translation, rotation, scale, flags);
}

void ModelNodeVariationList::Parse(const char* text, unsigned int size) {
    CsvTab csv(text, size);
    do {
        if (strcmp(csv.GetNextCell(), "NODE_EDIT") == 0) {
            ModelNodeVariation variation;
            variation.Parse(csv);
            mVariations.push_back(variation);
        }
    } while (csv.NextLine());
}

// Buffers for the motion sets that are blended, and one for the result.
static MotionBuffer* sMotionBuffers;  // 4 times 256

// The buffer of one motion set, 3 is the result. Inlined in Model::UpdateMotion, the name is descriptive.
static inline MotionBuffer* GetSharedBuffer(int no) {
    MotionBuffer* buffer = &sMotionBuffers[no * 256];
    return buffer;
}

// Inlined in the constructor of Model. It stands here because the empty string of the allocation (0x80732372) and the
// constructor of MotionBuffer (0x8008A4B0) come before LoadRequest and the constructor of ModelBase;
// the name is descriptive.
void Model::CreateSharedBuffers() {
    if (sMotionBuffers == 0) {
        sMotionBuffers = new (MEMORY_TAG_6, "", "", 0) MotionBuffer[4 * 256];
    }
}

ModelBase::ModelBase(unsigned int attributes)
    : mAttributes(attributes), mScale(1.0f), mDrawMtx(0), mCacheLodNo(0), mUnk094(6), mPriority(0.0f), mUnk134(0),
      mCurrentMaterialSet(0), mOutlineColor(1.0f, 1.0f, 0.0f, 1.0f), mOutlineMaterialSet(0),
      mOutlineColorMaterialSet(0), mScene(0), mLightCoverage(0), mTreeHandle(0, 0), mLoadStep(0), mLodNum(1),
      mSavedLodNo(0), mOnlyOpNodes(0), mIsVisible(1), mIsDrawn(1), mHasShadowLod(0), mUseShadowLod(0),
      mSkipTextures(0), mReloadTextures(0), mKeepFirstLod(0), mHasMaterialAnimation(0) {
    mBoundCenter.Set(0.0f, 0.0f, 0.0f);
    mBoundRadius = 0.0f;
    mBoundScale = 1.0f;
    mBoundNodeNo = -1;
    mBoundNodeNo2 = -1;
}

ModelBase::~ModelBase() {
    ReleaseFiles();
}

void ModelBase::ReleaseFiles() {
    mLoadStep = 0;
    for (unsigned int i = 0; i < mUsedShaderLods.size(); i++) {
        mUsedShaderLods[i]->mRefCount--;
    }
    for (unsigned int i = 0; i < mShaderLods.size(); i++) {
        delete mShaderLods[i]->mShaders[0].mShader;
        delete mShaderLods[i];
    }
    for (unsigned int i = 0; i < mTextureOverrides.size(); i++) {
        if (mTextureOverrides[i]->mCompositor != 0) {
            delete mTextureOverrides[i]->mCompositor;
            mTextureOverrides[i]->mCompositor = 0;
        }
        mTextureOverrides[i]->mHandle.Release();
        delete mTextureOverrides[i];
    }
    if (mOutlineMaterialSet != 0) {
        delete mOutlineMaterialSet;
    }
    if (mOutlineColorMaterialSet != 0) {
        delete mOutlineColorMaterialSet;
    }
    if (mDrawMtx != 0) {
        MemoryManager::Instance()->Free(mDrawMtx);
        mDrawMtx = 0;
    }
}

void ModelBase::LoadRequest(const char* name, const char* material) {
    mLoadStep = 1;
    mLod[0].mHandle.LoadRequest(name);
    std::string materialName;
    if (material == 0) {
        materialName = name;
        materialName = FileChangeExtension(materialName, "material");
    } else {
        materialName = material;
    }
    if (FileExist(materialName.c_str())) {
        mMaterialHandle.LoadRequest(materialName.c_str());
    }
    unsigned int low = crc32(FileGetLeaf(name).c_str());
    unsigned int high = crc32(FileGetLeaf(name).c_str());
    mPriority = 0.00001f * ((low & 0xFF) | (high & 0xFF00));
}

const char* ModelBase::GetName() const {
    return mLod[0].mHandle.GetName();
}

unsigned int ModelBase::GetNameCrc() const {
    return mLod[0].mHandle.GetFileNameCrc();
}

int ModelBase::IsLoading() {
    switch (mLoadStep) {
        case 1:
            if (mLod[0].mHandle.IsLoading()) {
                return 1;
            }
            if (mLod[0].mHandle.GetState() == LoadHandle::STATE_READY) {
                mLoadStep = 5;
            } else {
                mLoadStep = 9;
                break;
            }
        case 5: {
            if (IsLodLoading()) {
                return 1;
            }
            InitLods();
            if (mKeepFirstLod) {
                for (int i = 1; i < mLodNum; i++) {
                    AssignLodMaterials(i);
                }
                mLoadStep = 8;
                mKeepFirstLod = 0;
                break;
            }
            CreateNodeBuffers();
            if (IsAnyOccluder()) {
                if (mLod[0].mChunk != 0 && mLod[0].mChunk->mMatrixChunk->mMatrixCount != 1) {
                    char text[256];
                    sprintf(text, "WARNING Occlusion '%s' was build with motion\n", GetName());
                    text[255] = 0;
                    ErrorMessage::instance_->AddError(text);
                }
                mLoadStep = 8;
                break;
            }
            mLoadStep = 2;
        }
        case 2:
            if (mTextureOverrides.size() != 0) {
                int loading = 0;
                for (unsigned int i = 0; i < mTextureOverrides.size(); i++) {
                    if (mTextureOverrides[i]->mCompositor != 0 && mTextureOverrides[i]->mCompositor->IsLoading()) {
                        loading = 1;
                    }
                }
                if (loading || RenderManager::Order()->mLists[1] != 0) {
                    return 1;
                }
                for (unsigned int i = 0; i < mTextureOverrides.size(); i++) {
                    ITextureCompositor* compositor = mTextureOverrides[i]->mCompositor;
                    if (compositor != 0) {
                        if (compositor->HasStarted() == 0) {
                            compositor->Composite();
                            return 1;
                        }
                        if (!compositor->IsComposited()) {
                            return 1;
                        }
                        if (mTextureOverrides[i]->mCompositor != 0) {
                            delete mTextureOverrides[i]->mCompositor;
                            mTextureOverrides[i]->mCompositor = 0;
                        }
                    }
                }
            }
            mLoadStep = 3;
        case 3:
            if (mTextureOverrides.size() != 0) {
                int composited = 1;
                for (unsigned int i = 0; i < mTextureOverrides.size(); i++) {
                    if (mTextureOverrides[i]->mCompositor != 0 && !mTextureOverrides[i]->mCompositor->IsComposited()) {
                        composited = 0;
                    }
                }
                if (!composited) {
                    return 1;
                }
                for (unsigned int i = 0; i < mTextureOverrides.size(); i++) {
                    if (mTextureOverrides[i]->mCompositor != 0) {
                        delete mTextureOverrides[i]->mCompositor;
                    }
                    mTextureOverrides[i]->mCompositor = 0;
                }
            }
            mLoadStep = 7;
        case 7:
            if (mMaterialHandle.IsLoading()) {
                return 1;
            }
            CreateMaterials();
            SetMaterialAttributes(&mMaterialSet);
            if (!mSkipTextures) {
                LoadTextures();
            }
            mLoadStep = 4;
        case 4: {
            if (mMaterialSet.IsTextureLoading()) {
                return 1;
            }
            mMaterialSet.InitMaterials();
            if (mReloadTextures) {
                mReloadTextures = 0;
                mLoadStep = 8;
            } else {
                mLoadStep = 6;
            }
        }
        case 6:
            if (IsLoadingMotion()) {
                return 1;
            }
            mLoadStep = 8;
            CreateMotionBuffers();
            break;
    }
    return 0;
}

int ModelBase::IsLoadingMotion() {
    return 0;
}

void ModelBase::CreateMotionBuffers() {}

void ModelBase::LoadTexturesOrSkip(int skipTextures) {
    mSkipTextures = skipTextures;
    if (!mSkipTextures) {
        LoadTextures();
        mLoadStep = 4;
        mReloadTextures = 1;
    }
}

void ModelBase::LoadTextures() {
    std::string path = FileGetBranchPath(GetName());
    for (unsigned int i = 0; i < mMaterialSet.mMaterials.size(); i++) {
        mMaterialSet.mMaterials[i]->LoadTextures(path, boost::bind(&ModelBase::FindTextureOverride, this, _1));
    }
}

void ModelBase::CreateMaterials() {
    int materialCount = mLod[0].mChunk->mMaterialCount;
    if (materialCount > 254) {
        char text[256];
        sprintf(text, "WARNING Too many materials (%d) in '%s'\n", materialCount, GetName());
        text[255] = 0;
        ErrorMessage::instance_->AddError(text);
    }
    mUsedShaderLods.Create(materialCount, MEMORY_TAG_6);
    mMaterialSet.mMaterials.Create(materialCount, MEMORY_TAG_6);
    if (TestAttribute(ATTRIBUTE_MATERIAL_VISIBLE)) {
        mMaterialVisible.Create(materialCount, MEMORY_TAG_6);
    }
    for (int i = 0; i < materialCount; i++) {
        mUsedShaderLods[i] = 0;
        mMaterialSet.mMaterials[i] = 0;
        if (mMaterialVisible.size() != 0) {
            mMaterialVisible[i] = true;
        }
    }
    if (mMaterialHandle.GetState() == LoadHandle::STATE_READY) {
        if (mMaterialHandle.GetMaterialNum() > 254) {
            char text[256];
            const char* name = mMaterialHandle.GetName();
            sprintf(text, "WARNING Too many materials (%d) in '%s'\n", mMaterialHandle.GetMaterialNum(), name);
            text[255] = 0;
            ErrorMessage::instance_->AddError(text);
        }
        if (mLod[0].mHandle.HasColors() == 0) {
            for (int i = 0; i < mMaterialHandle.GetMaterialNum(); i++) {
                Material* material = mMaterialHandle.GetMaterials()[i];
                if (material->mMatSrc == 1) {
                    material->mMatSrc = 0;
                }
                if (material->mSpecSrc == 1) {
                    material->mSpecSrc = 0;
                }
                if (material->mAmbSrc == 1) {
                    material->mAmbSrc = 0;
                }
                if (material->mSpecAmbSrc == 1) {
                    material->mSpecAmbSrc = 0;
                }
            }
        }
        for (int i = 0; i < materialCount; i++) {
            Material* source = 0;
            const char* name = mLod[0].mChunk->mMaterialNames[i].name;
            unsigned int crc = crc32(name);
            for (int j = 0; j < mMaterialHandle.GetMaterialNum(); j++) {
                if (crc == mMaterialHandle.GetMaterials()[j]->GetNameCrc()) {
                    source = mMaterialHandle.GetMaterials()[j];
                    break;
                }
            }
            ShaderLod* shader;
            if (source == 0) {
                char text[256];
                sprintf(text, "WARNING Material '%s' was not matched in model '%s'\n", name, GetName());
                text[255] = 0;
                ErrorMessage::instance_->AddError(text);
                shader = ShaderManager::instance_->FindShaderLod("error_unmatched_material");
            } else {
                shader = ShaderManager::instance_->FindShaderLod(source->mShaderCrc);
            }
            if (shader == 0) {
                char text[256];
                sprintf(text, "WARNING Shader was not found for model '%s'\n", GetName());
                text[255] = 0;
                ErrorMessage::instance_->AddError(text);
                shader = ShaderManager::instance_->FindShaderLod("error_missing_shader");
            }
            mUsedShaderLods[i] = shader;
            shader->mRefCount++;
            if (source != 0) {
                mMaterialSet.mMaterials[i] = new (MEMORY_TAG_6, "", "", 0) Material(shader->mShaders[0].mShader);
                mMaterialSet.mMaterials[i]->CopyParams(source);
            } else {
                mMaterialSet.mMaterials[i] = new (MEMORY_TAG_6, "", "", 0) Material(shader->mShaders[0].mShader);
                mMaterialSet.mMaterials[i]->SetTextureNames(shader->mShaders[0].mShader->mChunk);
            }
        }
    } else {
        char text[256];
        sprintf(text, "WARNING no material file found: '%s'\n", GetName());
        text[255] = 0;
        ErrorMessage::instance_->AddError(text);
        Lod& lod = mLod[0];
        mShaderLods.Create(lod.mChunk->mMaterialCount, MEMORY_TAG_6);
        if (lod.mChunk->mMaterials != 0) {
            for (int i = 0; i < lod.mChunk->mMaterialCount; i++) {
                Shader* shader = new (MEMORY_TAG_6, "", "", 0) Shader(&lod.mHandle, lod.mChunk->mMaterials[i]);
                ShaderLod* shaderLod = new (MEMORY_TAG_6, "", "", 0) ShaderLod;
                shaderLod->AddShader(shader, 0.0f);
                mShaderLods[i] = shaderLod;
                mUsedShaderLods[i] = shaderLod;
                shaderLod->mRefCount++;
                shaderLod->CreateMaterial(&mMaterialSet.mMaterials[i]);
                mMaterialSet.mMaterials[i]->SetTextureNames(mLod[0].mChunk->mMaterials[i]);
            }
        } else {
            // BUG: mUsedShaderLods is not filled here, ReleaseFiles goes through its null pointers.
            ShaderLod* shader = ShaderManager::instance_->FindShaderLod("error_missing_material");
            for (int i = 0; i < lod.mChunk->mMaterialCount; i++) {
                shader->mRefCount++;
                shader->CreateMaterial(&mMaterialSet.mMaterials[i]);
            }
        }
    }
    mMaterialSet.mLodMaterialNo[0].Create(materialCount, MEMORY_TAG_6);
    mMaterialSet.mProjectedTextureNos.Create(materialCount, MEMORY_TAG_6);
    for (unsigned int i = 0; i < mMaterialSet.mMaterials.size(); i++) {
        mMaterialSet.mLodMaterialNo[0][i] = i;
        mMaterialSet.mProjectedTextureNos[i] = mMaterialSet.mMaterials[i]->GetTextureNo(TEXTURE_TYPE_LIGHT_MAP1);
        if (mMaterialSet.mMaterials[i]->mAnimationNum != 0) {
            mHasMaterialAnimation = 1;
        }
    }
    for (int i = 1; i < mLodNum; i++) {
        AssignLodMaterials(i);
    }
    if (TestAttribute(ATTRIBUTE_ADD_MINDOWS)) {
        MindowsFolder* folder =
            mMindows.CreateFolder(RenderConfig::instance_->mFolder, FileGetLeaf(GetName()).c_str());
        for (unsigned int i = 0; i < mMaterialSet.mMaterials.size(); i++) {
            const char* materialName = 0;
            if (mMaterialHandle.GetState() == LoadHandle::STATE_READY) {
                const char* name = mLod[0].mChunk->mMaterialNames[i].name;
                unsigned int crc = crc32(name);
                for (int j = 0; j < mMaterialHandle.GetMaterialNum(); j++) {
                    if (crc == mMaterialHandle.GetMaterials()[j]->GetNameCrc()) {
                        materialName = name;
                        break;
                    }
                }
            }
            mMaterialSet.mMaterials[i]->AddMindows(folder, materialName);
        }
    }
}

void ModelBase::AssignLodMaterials(int lodNo) {
    Lod& lod = mLod[lodNo];
    int lodMaterialCount = lod.mChunk->mMaterialCount;
    mMaterialSet.mLodMaterialNo[lodNo].Create(mLod[0].mChunk->mMaterialCount, MEMORY_TAG_6);
    for (int i = 0; i < lodMaterialCount; i++) {
        const char* name = lod.mChunk->mMaterialNames[i].name;
        unsigned int crc = crc32(name);
        int materialNo = -1;
        for (unsigned int j = 0; j < mMaterialSet.mMaterials.size(); j++) {
            if (crc == mMaterialSet.mMaterials[j]->GetNameCrc()) {
                materialNo = j;
                break;
            }
        }
        if (materialNo < 0) {
            char text[256];
            sprintf(text, "Lod \"%s\" material \"%s\" not matched\n", FileGetLeaf(lod.mHandle.GetName()).c_str(), name);
            text[255] = 0;
            ErrorMessage::instance_->AddError(text);
            materialNo = -4;
        }
        mMaterialSet.mLodMaterialNo[lodNo][i] = materialNo;
    }
}

void ModelBase::SetCurrentMaterialSet(ModelMaterialSet* set) {
    if (set != mCurrentMaterialSet) {
        mCurrentMaterialSet = set;
        if (set != 0) {
            SetMaterialAttributes(set);
        } else {
            SetMaterialAttributes(&mMaterialSet);
        }
    }
}

void ModelBase::SetMaterialAttributes(const ModelMaterialSet* set) {
    ClearAttribute(ATTRIBUTE_USE_FRAME_BUFFER);
    ClearAttribute(ATTRIBUTE_USE_REFLECTION);
    ClearAttribute(ATTRIBUTE_TRANSPARENT);
    ClearAttribute(ATTRIBUTE_OPAQUE);
    ClearAttribute(ATTRIBUTE_Z_PRE_PASS);
    for (unsigned int i = 0; i < set->mMaterials.size(); i++) {
        Material* material = set->mMaterials[i];
        if (material->IsTransparent()) {
            SetAttribute(ATTRIBUTE_TRANSPARENT);
        } else {
            SetAttribute(ATTRIBUTE_OPAQUE);
        }
        if (material->HasTexture(TEXTURE_TYPE_FRAME_BUFFER1)) {
            SetAttribute(ATTRIBUTE_USE_FRAME_BUFFER);
        }
        if (material->HasTexture(TEXTURE_TYPE_REFLECT1)) {
            SetAttribute(ATTRIBUTE_USE_REFLECTION);
        }
        if (material->mFlags & Material::FLAG_Z_PRE_PASS) {
            SetAttribute(ATTRIBUTE_Z_PRE_PASS);
        }
    }
}

void ModelBase::CreateNodeBuffers() {
    Lod& lod = mLod[0];
    if (lod.mChunk == 0) {
        return;
    }
    mPose.mNodeMtx.Create(lod.mChunk->mNodeCount, MEMORY_TAG_6);
    int size = lod.mChunk->mNodeCount * sizeof(Matrix3x4);
    if (size > 0x1800) {
        char text[256];
        sprintf(text, "Model %s: too many nodes (%d, max %d)", GetName(), lod.mChunk->mNodeCount.get(), 128);
        ErrorMessage::instance_->AddError(text);
    }
    unsigned int drawMtxSize = (lod.mChunk->mMatrixChunk->mMatrixCount * sizeof(Matrix3x4) + 31) & ~31;
    mDrawMtx = (Matrix3x4*)MemoryManager::Instance()->Alloc(drawMtxSize, 32, MEMORY_TAG_9, "", "", 0);
    mNodeVariationNo.Create(lod.mChunk->mNodeCount, MEMORY_TAG_6);
    mNodeVisible.Create(lod.mChunk->mNodeCount, MEMORY_TAG_6);
    for (int i = 0; i < lod.mChunk->mNodeCount; i++) {
        mNodeVariationNo[i] = -1;
        mNodeVisible[i] = true;
    }
    mInverseBind = lod.mHandle.GetInverseBind();
    mBoundCenter = (lod.mChunk->GetMax() + lod.mChunk->GetMin()) * 0.5f;
    mBoundRadius = 0.5f * (lod.mChunk->GetMax() - lod.mChunk->GetMin()).GetLength();
    CalcMatrixStack(0, 0);
}

// Removed by the linker. Reconstructed from mInverseBind, which 0x8008C950 sets and which nothing else reads, and from
// the weak copy constructor and operator= of Matrix3x4 and 0x8008CD50, which stand here and which 0x8008C950 does not
// use. The model is the same calculation in 0x80095300; the name and body are not proven.
Matrix3x4 ModelBase::GetSkinMatrix(int nodeNo) {
    Matrix3x4 matrix = mPose.mMtx;
    if (nodeNo >= 0) {
        matrix = mInverseBind[nodeNo].GetPreMultiplied(mPose.mNodeMtx[nodeNo]);
    }
    return matrix;
}

void ModelBase::DrawRegister() {
    if (mLod[0].mHandle.GetOccluderTree()) {
        RenderManager::instance_->AddRender(this, RenderManager::LAYER_OCCLUSION_CPU, mPriority);
        return;
    }
    if (mLod[0].mChunk == 0) {
        return;
    }
    RenderManager::instance_->AddRender(this, RenderManager::LAYER_PRERENDER, 0.0f);
    if (IsSceneAutomatic()) {
        mScene = RenderManager::instance_->FindScene(GetBoundSphere());
    }
    if (TestAttribute(ATTRIBUTE_400000)) {
        RenderManager::instance_->AddRender(this, RenderManager::LAYER_2D_3D, mPriority);
        return;
    }
    if (IsAnyOccluder()) {
        RenderManager::instance_->AddRender(this, RenderManager::LAYER_OCCLUSION_CPU, mPriority);
    } else if (RenderConfig::instance_->mDebugParam.mModelDrawOff == 0) {
        if (TestAttribute(ATTRIBUTE_SHADOW_CASTER)) {
            RenderManager::instance_->AddRender(this, RenderManager::LAYER_SHADOW, mPriority);
        }
        if (IsReflected()) {
            RenderManager::instance_->AddRender(this, RenderManager::LAYER_REFLECT, mPriority);
        }
        if ((mAttributes & ATTRIBUTE_OFF_RENDER_3D_OBJECT) != ATTRIBUTE_OFF_RENDER_3D_OBJECT &&
            TestAttribute(ATTRIBUTE_TRANSPARENT)) {
            RenderManager::instance_->AddRender(this, RenderManager::LAYER_3D_ALPHA, mPriority);
        }
        if ((mAttributes & ATTRIBUTE_OFF_RENDER_3D_OBJECT) != ATTRIBUTE_OFF_RENDER_3D_OBJECT &&
            TestAttribute(ATTRIBUTE_OPAQUE)) {
            RenderManager::instance_->AddRender(this, RenderManager::LAYER_3D_OBJECT, mPriority);
        }
        if (TestAttribute(ATTRIBUTE_OUTLINE)) {
            RenderManager::instance_->AddRender(this, RenderManager::LAYER_3D_OUTLINE, mPriority);
            RenderManager::instance_->AddRender(this, RenderManager::LAYER_OUTLINE_COLOR, mPriority);
        }
        if (TestAttribute(ATTRIBUTE_USE_FRAME_BUFFER)) {
            RenderManager::instance_->AddRender(this, RenderManager::LAYER_POST_3D, mPriority);
        }
    }
    if (RenderConfig::instance_->mDebugParam.mDrawModelBone != 0) {
        for (int i = 0; i < GetNodeNum(); i++) {
            const Matrix3x4* matrix = GetNodeMatrix(i);
            const NodeChunk* node = mLod[0].mChunk->mNodes[i];
            DrawHelper::instance_->DrawLineSphere(GetTranslation(*matrix), 0.5f, mPriority, -1);
            if (node->mParentNo >= 0) {
                const Matrix3x4* parent = GetNodeMatrix(node->mParentNo);
                DrawHelper::instance_->DrawLine(GetTranslation(*parent), GetTranslation(*matrix), mPriority, -1);
            }
        }
    }
    if (RenderConfig::instance_->mDebugParam.mDrawModelBounding != 0) {
        Sphere sphere = GetBoundSphere();
        DrawHelper::instance_->DrawLineSphere(sphere.mCenter, sphere.mRadius, mPriority, -1);
    }
}

void ModelBase::Prerender(RenderManager* render) {
    if (mLoadStep == 8) {
        UpdateVisible(render);
        if (mIsDrawn) {
            CalcDrawMatrices(render->GetCamera().mViewMtx, mLod[GetPose().mLodNo].mNodeRemap.GetData());
        }
        if (mHasMaterialAnimation && !tns::frame_rate::isBetween()) {
            UpdateMaterialAnimations();
        }
    }
}

bool ModelBase::TestVisible(RenderManager* render, const Frustum& frustum) {
    Sphere sphere = GetBoundSphere();
    int isVisible =
        mTreeHandle.mTree != 0 && mTreeHandle.mNode != 0 ? mTreeHandle.mTree->IsVisible(mTreeHandle.mNode) : 1;
    if (isVisible && !frustum.IsInside(sphere)) {
        isVisible = 0;
        if (mHasShadowLod && mUseShadowLod) {
            Sphere shadowSphere = GetShadowSphere();
            if (frustum.IsInside(shadowSphere)) {
                isVisible = 1;
            }
        }
    }
    if (isVisible && !IsAnyOccluder()) {
        if (RenderConfig::instance_->mOcclusionEnabled != 0 &&
            render->GetLayerNo() != RenderManager::LAYER_OCCLUSION_CPU &&
            (mAttributes & ATTRIBUTE_NO_OCCLUSION) != ATTRIBUTE_NO_OCCLUSION) {
            AABB box;
            if (HasMotions()) {
                box.mMin = sphere.mCenter - Vector3(sphere.mRadius, sphere.mRadius, sphere.mRadius);
                box.mMax = sphere.mCenter + Vector3(sphere.mRadius, sphere.mRadius, sphere.mRadius);
            } else {
                box = GetBoundBox();
            }
            isVisible = RenderManager::instance_->IsBoxVisible(box);
        }
    } else if (isVisible && IsAnyOccluder()) {
        if (render->GetCamera().GetPosition().GetDistance(sphere.mCenter) - sphere.mRadius >
            RenderConfig::instance_->mOcclusionCullDist) {
            isVisible = 0;
        } else {
            AABB screen = GetBoundBox().ProjectWorldToScreen();
            float minArea = RenderConfig::instance_->mOcclusionCullArea * RenderConfig::instance_->mOcclusionCullArea;
            float width = screen.mMax.x - screen.mMin.x;
            float height = screen.mMax.y - screen.mMin.y;
            if (width * height < minArea) {
                isVisible = 0;
            }
        }
    }
    if (!isVisible && IsReflected() && TestAttribute(ATTRIBUTE_REFLECT)) {
        Sphere reflected;
        reflected.mCenter = sphere.mCenter * GetScene()->mReflectMatrix;
        reflected.mRadius = sphere.mRadius;
        if (frustum.IsInside(reflected)) {
            isVisible = 1;
        }
    }
    return isVisible != 0;
}

void ModelBase::UpdateVisible(RenderManager* render) {
    // The second picture of a split screen comes after the first one: the game wants to know if one of them has it
    const bool wasVisible = render->mIsSecondPicture && mIsVisible;
    const bool isInThisView = TestVisible(render, render->GetCamera().GetFrustum());
    mIsVisible = wasVisible || isInThisView ? 1 : 0;
    mIsDrawn = isInThisView ? 1 : 0;
    // A model whose motion waits until the game sees it has no pose to draw
    if (!isInThisView && render->IsDrawnFurther() && (mIsVisible || !TestAttribute(ATTRIBUTE_SKIP_HIDDEN_MOTION))) {
        mIsDrawn = TestVisible(render, render->GetDrawCamera().GetFrustum()) ? 1 : 0;
    }
    if (mIsDrawn && TestAttribute(ATTRIBUTE_USE_REFLECTION)) {
        render->mReflectionEnabled = 1;
    }
    if (TestAttribute(ATTRIBUTE_400000)) {
        mIsVisible = 1;
        mIsDrawn = 1;
    }
}

inline void ModelBase::RenderVisible(RenderManager* render) {
    int lodNo = mPose.mLodNo;
    Sphere sphere = GetBoundSphere();
    if (render->GetLayerNo() == RenderManager::LAYER_SHADOW || render->GetLayerNo() == RenderManager::LAYER_REFLECT) {
        int lodBias = RenderConfig::instance_->mLodBias;
        mPose.mLodNo += lodBias;
        if (mPose.mLodNo >= mLodNum) {
            mPose.mLodNo = mLodNum - 1;
        }
    }
    Matrix3x4 view = render->GetCamera().mViewMtx;
    if (TestAttribute(ATTRIBUTE_REFLECT) && render->GetLayerNo() == RenderManager::LAYER_REFLECT) {
        view = view * GetScene()->GetReflectMatrix();
    }
    if (render->GetLayerNo() != RenderManager::LAYER_3D_OUTLINE) {
        UpdateDrawMatrices(view);
    }
    DrawMeshes(render);
    const int* remap = mLod[mPose.mLodNo].mNodeRemap.GetData();
    if (render->GetLayerNo() == RenderManager::LAYER_3D_OUTLINE) {
        // It would put the nodes where the update has them, instead of on their way there
        if (!tns::frame_rate::isBetween()) {
            CalcMatrixStack(0, 0);
        }
        CalcDrawMatrices(render->GetCamera().mViewMtx, remap);
    }
    mPose.mLodNo = lodNo;
}

void ModelBase::Render(RenderManager* render) {
    if (mLoadStep == 8 && mIsDrawn) {
        RenderVisible(render);
    }
}

void ModelBase::DrawMeshes(RenderManager* render) {
    Pose& pose = GetPose();
    Lod* lod = &mLod[pose.mLodNo];
    if (mHasShadowLod && mUseShadowLod && RenderManager::instance_->GetLayerNo() == RenderManager::LAYER_SHADOW) {
        lod = &mShadowLod;
    }
    const int* remap = lod->mNodeRemap.GetData();
    if (render->GetLayerNo() == RenderManager::LAYER_3D_OUTLINE) {
        static float sColorStep = 0.01f;
        static float sColorDirection = 1.0f;
        static float sColorRate;
        float rate = sColorStep * sColorDirection + sColorRate;
        if (rate > 1.0f || rate < 0.0f) {
            sColorDirection *= -1.0f;
        }
        sColorRate = Clamp(rate, 0.0f, 1.0f);
        mOutlineMaterialSet->mMaterials[0]->SetMatColor(ToGXColor(mOutlineColor));
    }
    ModelMaterialSet* materialSet = &mMaterialSet;
    SimpleArray<int>* materialNo = &mMaterialSet.mLodMaterialNo[pose.mLodNo];
    ModelMaterialSet* current = mCurrentMaterialSet;
    if (current != 0) {
        materialSet = current;
        materialNo = &materialSet->mLodMaterialNo[pose.mLodNo];
    }
    if (render->GetLayerNo() == RenderManager::LAYER_OUTLINE_COLOR) {
        materialSet = mOutlineColorMaterialSet;
        materialNo = &materialSet->mLodMaterialNo[pose.mLodNo];
    } else if (render->GetLayerNo() == RenderManager::LAYER_3D_OUTLINE) {
        materialSet = mOutlineMaterialSet;
        materialNo = &materialSet->mLodMaterialNo[pose.mLodNo];
    }
    ModelDraw draw(&lod->mHandle, &pose.mMtx, mDrawMtx, pose.mNodeMtx.GetData(), &pose.mColor, materialSet, materialNo,
                   GetBoundSphere(), remap, mAttributes, GetScene(), mProjectEffect.get(), mSwapParamPack);
    draw.SetNodeVisible(mNodeVisible.GetData(), mOnlyOpNodes);
    if (mHasShadowLod && mUseShadowLod && RenderManager::instance_->GetLayerNo() == RenderManager::LAYER_SHADOW) {
        draw.mMaterialVisible = 0;
    } else {
        draw.mMaterialVisible = mMaterialVisible.GetData();
    }
    draw.SetMeshNodes(lod->mHandle.GetMeshNodes(), lod->mHandle.GetMeshNodeNum());
    if (lod == &mShadowLod) {
        draw.mIsShadowLod = 1;
    }
    draw.mLightCoverage = mLightCoverage;
    int layerNo = RenderManager::instance_->GetLayerNo();
    if (layerNo == RenderManager::LAYER_3D_ALPHA) {
        draw.mMode = 2;
    } else if (layerNo == RenderManager::LAYER_3D_OUTLINE) {
        draw.mMode = 1;
    } else if (layerNo == RenderManager::LAYER_3D_OBJECT) {
        draw.mMode = 1;
    } else if (layerNo == RenderManager::LAYER_POST_3D) {
        draw.mMode = 4;
    } else if (layerNo == RenderManager::LAYER_OCCLUSION_CPU) {
        if (TestAttribute(ATTRIBUTE_INVERTED)) {
            GraphicsDevice::instance_->SetRenderState(STATE_TYPE_CULL_BACK, 2);
        } else {
            GraphicsDevice::instance_->SetRenderState(STATE_TYPE_CULL_BACK, 1);
        }
    }
    draw.Draw();
}

void ModelBase::AddVisibleNodes(const NodeChunk* node, const Matrix3x4* matrix, const Frustum* frustum, AABB* box) {
    const Lod* lod = &mLod[mPose.mLodNo];
    while (node != 0) {
        if (node->HasBox()) {
            Sphere sphere;
            sphere.mCenter = (node->GetMin() + node->GetMax()) * 0.5f;
            sphere.mRadius = 0.5f * (node->GetMin() - node->GetMax()).GetLength();
            sphere.mRadius *= mBoundScale;
            sphere.mCenter.Transform(mPose.mNodeMtx[node->mNodeNo]);
            if (frustum->IsInside(sphere)) {
                AABB nodeBox;
                nodeBox.mMin = node->GetMin();
                nodeBox.mMax = node->GetMax();
                nodeBox = nodeBox.GetScaled(mBoundScale);
                nodeBox = nodeBox.GetTransformed(mPose.mNodeMtx[node->mNodeNo]);
                *box = box->GetUnion(nodeBox);
            }
        }
        if (node->mChildNo != -1) {
            AddVisibleNodes(lod->mChunk->mNodes[node->mChildNo], matrix, frustum, box);
        }
        if (node->mNextNo != -1) {
            node = lod->mChunk->mNodes[node->mNextNo];
        } else {
            node = 0;
        }
    }
}

int ModelBase::IsShadowVisible(const Matrix3x4* matrix, const Vector3* position, const Frustum* frustum, AABB* box) {
    const Lod* lod = &mLod[mPose.mLodNo];
    Sphere sphere;
    if (mHasShadowLod && mUseShadowLod && RenderManager::instance_->GetLayerNo() == RenderManager::LAYER_SHADOW) {
        sphere = GetShadowSphere();
    } else {
        sphere = GetBoundSphere();
    }
    if (!frustum->IsInside(sphere)) {
        return 0;
    }
    if (position->GetDistance(sphere.mCenter) > RenderConfig::instance_->GetShadowParams().mCullDistance) {
        return 0;
    }
    if (box != 0) {
        if (sphere.mRadius < 15.0f * mBoundScale) {
            AABB sphereBox;
            sphereBox.mMin = sphere.mCenter - Vector3(sphere.mRadius, sphere.mRadius, sphere.mRadius);
            sphereBox.mMax = sphere.mCenter + Vector3(sphere.mRadius, sphere.mRadius, sphere.mRadius);
            *box = sphereBox;
        } else {
            const NodeChunk* root = lod->mChunk->mNodes[0];
            box->mMin = Vector3(1e16f, 1e16f, 1e16f);
            box->mMax = Vector3(-1e16f, -1e16f, -1e16f);
            AddVisibleNodes(root, matrix, frustum, box);
        }
    }
    return 1;
}

void ModelBase::VFunc05() {}

void ModelBase::CalcMatrixStack(const MotionBuffer* buffer, NodeCallback callback) {
    Pose& pose = GetPose();
    const ModelChunk* chunk = mLod[pose.mLodNo].mChunk;
    const int* remap = mLod[pose.mLodNo].mNodeRemap.GetData();
    if (chunk == 0) {
        return;
    }
    NodeMatrixParam param(chunk, pose.mNodeMtx.GetData(), remap, mNodeCallback, mCallbackNodes.GetData(),
                          mCallbackNodes.size());
    if (!callback.empty()) {
        param.SetAllNodeCallback(callback);
    }
    if (mNodeVariations.size() != 0) {
        param.SetVariations(mNodeVariations.GetData(), mNodeVariations.size(), mNodeVariationNo.GetData());
    }
    if (buffer == 0) {
        CalcNodeMatrices(&param, &pose.mMtx);
    } else {
        CalcNodeMatrices(&param, &pose.mMtx, buffer);
    }
}

void ModelBase::MoveNodeMatrices(const Matrix3x4& matrix) {
    Pose& pose = GetPose();
    const ModelChunk* chunk = mLod[pose.mLodNo].mChunk;
    const int* remap = mLod[pose.mLodNo].mNodeRemap.GetData();
    Matrix3x4 move = pose.mMtx * matrix;
    if (remap != 0) {
        for (int i = chunk->mNodeCount; i > 0; i--, remap++) {
            Matrix3x4& nodeMtx = pose.mNodeMtx[*remap];
            PSMTXConcat(move.m, nodeMtx.m, nodeMtx.m);
        }
    } else {
        int nodeNo = 0;
        for (int i = chunk->mNodeCount; i > 0; i--, nodeNo++) {
            Matrix3x4& nodeMtx = pose.mNodeMtx[nodeNo];
            PSMTXConcat(move.m, nodeMtx.m, nodeMtx.m);
        }
    }
}

void CalcPaletteRemapped(Matrix3x4* out, const Matrix3x4* inverseBind, const Matrix3x4* nodeMtx, const int* remap, unsigned int count,
                         const Matrix3x4& view) {  // 0x80090834, name descriptive
    for (unsigned int i = 0; i < count; i++) {
        out[i] = view * (nodeMtx[remap[i]] * inverseBind[i]);
    }
}

void CalcPalette(Matrix3x4* out, const Matrix3x4* inverseBind, const Matrix3x4* nodeMtx, unsigned int count,
                 const Matrix3x4& view) {  // 0x800908FC, name descriptive
    for (unsigned int i = 0; i < count; i++) {
        out[i] = view * (nodeMtx[i] * inverseBind[i]);
    }
}

// 0x800909B0, name descriptive
void BlendMatrices(Matrix3x4* out, const Matrix3x4* matrices, MatrixWeightT<2>* blends, int count) {
    for (int i = 0; i < count; i++) {
        *out = blends->mWeights[0].mWeight * matrices[blends->mWeights[0].mNodeNo];
        *out += blends->mWeights[1].mWeight * matrices[blends->mWeights[1].mNodeNo];
        out++;
        blends++;
    }
}

// 0x80090C58, name descriptive
void BlendMatrices(Matrix3x4*& out, const Matrix3x4* matrices, const MatrixWeightT<3>* blends, int count) {
    for (int i = 0; i < count; i++) {
        *out = blends->mWeights[0].mWeight * matrices[blends->mWeights[0].mNodeNo];
        *out += blends->mWeights[1].mWeight * matrices[blends->mWeights[1].mNodeNo];
        *out += blends->mWeights[2].mWeight * matrices[blends->mWeights[2].mNodeNo];
        out++;
        blends++;
    }
}

// 0x800910D4, name descriptive
void BlendMatrices(Matrix3x4*& out, const Matrix3x4* matrices, const MatrixWeightT<4>* blends, int count) {
    for (int i = 0; i < count; i++) {
        *out = blends->mWeights[0].mWeight * matrices[blends->mWeights[0].mNodeNo];
        *out += blends->mWeights[1].mWeight * matrices[blends->mWeights[1].mNodeNo];
        *out += blends->mWeights[2].mWeight * matrices[blends->mWeights[2].mNodeNo];
        *out += blends->mWeights[3].mWeight * matrices[blends->mWeights[3].mNodeNo];
        out++;
        blends++;
    }
}

void ModelBase::CalcDrawMatrices(const Matrix3x4& view, const int* remap) {
    Pose& pose = GetPose();
    mCacheView = view;
    mCacheLodNo = pose.mLodNo;
    const Lod* lod = &mLod[pose.mLodNo];
    if (mUseShadowLod && mHasShadowLod && RenderManager::Order()->GetLayerNo() == RenderManager::LAYER_SHADOW) {
        mCacheLodNo = -1;
        lod = &mShadowLod;
    }
    bool fits = pose.mNodeMtx.size() * sizeof(Matrix3x4) <= 0x1800;
    const MatrixChunk* matrixChunk = lod->mChunk->mMatrixChunk;
    const Matrix3x4* nodeMtx = pose.mNodeMtx.GetData();
    const Matrix3x4* inverseBind = lod->mHandle.GetInverseBind();
    Matrix3x4* out = mDrawMtx;
    DCZeroRange(out, matrixChunk->mMatrixCount * sizeof(Matrix3x4));
    Matrix3x4* work = (Matrix3x4*)tnsLockedCacheBase();
    if (fits) {
        if (remap != 0) {
            CalcPaletteMatrices(work, inverseBind, nodeMtx, remap, lod->mChunk->mNodeCount, &mCacheView);
            for (int i = 0; i < matrixChunk->mWeight1Count; i++) {
                *out = nodeMtx[remap[matrixChunk->mWeight1s[i].mNodeNo]].GetPreMultiplied(mCacheView);
                out++;
            }
        } else {
            CalcPaletteMatrices(work, inverseBind, nodeMtx, pose.mNodeMtx.size(), &mCacheView);
            for (int i = 0; i < matrixChunk->mWeight1Count; i++) {
                *out = nodeMtx[matrixChunk->mWeight1s[i].mNodeNo].GetPreMultiplied(mCacheView);
                out++;
            }
        }
        if (matrixChunk->mWeight2Count != 0 || matrixChunk->mWeight3Count != 0 || matrixChunk->mWeight4Count != 0) {
            CalcBlendPalette(out, work, matrixChunk->mWeight2s, matrixChunk->mWeight2Count);
            out += matrixChunk->mWeight2Count;
            CalcBlendPalette(&out, work, matrixChunk->mWeight3s, matrixChunk->mWeight3Count);
            out += matrixChunk->mWeight3Count;
            BlendMatrices(out, work, matrixChunk->mWeight4s, matrixChunk->mWeight4Count);
        }
    } else {
        if (remap != 0) {
            CalcPaletteRemapped(work, inverseBind, nodeMtx, remap, lod->mChunk->mNodeCount, mCacheView);
            for (int i = 0; i < matrixChunk->mWeight1Count; i++) {
                *out = nodeMtx[remap[matrixChunk->mWeight1s[i].mNodeNo]].GetPreMultiplied(mCacheView);
                out++;
            }
        } else {
            CalcPalette(work, inverseBind, nodeMtx, pose.mNodeMtx.size(), mCacheView);
            for (int i = 0; i < matrixChunk->mWeight1Count; i++) {
                *out = nodeMtx[matrixChunk->mWeight1s[i].mNodeNo].GetPreMultiplied(mCacheView);
                out++;
            }
        }
        if (matrixChunk->mWeight2Count != 0 || matrixChunk->mWeight3Count != 0 || matrixChunk->mWeight4Count != 0) {
            BlendMatrices(out, work, matrixChunk->mWeight2s, matrixChunk->mWeight2Count);
            out += matrixChunk->mWeight2Count;
            BlendMatrices(out, work, matrixChunk->mWeight3s, matrixChunk->mWeight3Count);
            out += matrixChunk->mWeight3Count;
            BlendMatrices(out, work, matrixChunk->mWeight4s, matrixChunk->mWeight4Count);
        }
    }
}

void ModelBase::UpdateDrawMatrices(const Matrix3x4& view) {
    if (mUseShadowLod && mHasShadowLod && RenderManager::instance_->GetLayerNo() == RenderManager::LAYER_SHADOW) {
        CalcDrawMatrices(view, mShadowLod.mNodeRemap.GetData());
    } else if (mCacheLodNo != mPose.mLodNo) {
        CalcDrawMatrices(view, mLod[mPose.mLodNo].mNodeRemap.GetData());
    } else if (!(mCacheView == view)) {
        Matrix3x4 change = GetInverse(mCacheView);
        PSMTXConcat(view.m, change.m, change.m);
        mCacheView = view;
        Matrix3x4* drawMtx = mDrawMtx;
        if (mLod[0].mChunk->mMatrixChunk->mMatrixCount > 1) {
            PSMTXConcatArray(change.m, drawMtx->m, drawMtx->m, mLod[0].mChunk->mMatrixChunk->mMatrixCount);
        } else {
            PSMTXConcat(change.m, drawMtx->m, drawMtx->m);
        }
    }
}

// Removed by the linker. Reconstructed from the weak operator[] const of the node matrices, which stands here
// (0x80091C00) although 0x80091A90 does not use it: a function here read the matrices of a const model. The model is
// the next function; the name and body are not proven.
void ModelBase::CopyNodeMatrices(const ModelBase& model) {
    for (int i = 0; i < GetNodeNum(); i++) {
        mPose.mNodeMtx[i] = model.mPose.mNodeMtx[i];
    }
}

void ModelBase::CopyNodeMatrices(const ModelBase& model, const int* nodes, int identity) {
    const ModelChunk* chunk = mLod[0].mChunk;
    for (int i = 0; i < chunk->mNodeCount; i++) {
        int nodeNo = nodes[i];
        const NodeChunk* node = chunk->mNodes[i];
        if (nodeNo == -1) {
            if (identity) {
                mPose.mNodeMtx[node->mNodeNo].SetIdentity();
            }
        } else {
            mPose.mNodeMtx[node->mNodeNo] = *model.GetNodeMatrix(nodeNo);
        }
    }
}

void ModelBase::AddCallbackNode(const char* nodeName) {
    AddCallbackNodeByCrc(crc32(nodeName));
}

void ModelBase::AddCallbackNodeByCrc(unsigned int crc) {
    int nodeNo = GetNodeNoByCrc(crc, 0);
    if (nodeNo >= 0) {
        for (unsigned int i = 0; i < mCallbackNodes.size(); i++) {
            if (nodeNo == mCallbackNodes[i]) {
                return;
            }
        }
        mCallbackNodes.push_back(nodeNo);
        std::less<unsigned int> less;
        std::sort<unsigned int*, std::less<unsigned int>&>(mCallbackNodes.begin(), mCallbackNodes.end(), less);
    }
}

int ModelBase::GetNodeNoByName(const char* name, int lodNo) const {
    return GetNodeNoByCrc(crc32(name), lodNo);
}

int ModelBase::GetNodeNoByCrc(unsigned int crc, int lodNo) const {
    if (mLod[lodNo].mChunk == 0) {
        return -1;
    }
    for (int i = 0; i < mLod[lodNo].mChunk->mNodeCount; i++) {
        if (crc == mLod[lodNo].mChunk->mNodes[i]->mNameCrc) {
            return i;
        }
    }
    return -1;
}

int ModelBase::GetMaterialNoByCrc(unsigned int crc) const {
    for (unsigned int i = 0; i < mMaterialSet.mMaterials.size(); i++) {
        if (crc == mMaterialSet.mMaterials[i]->GetNameCrc()) {
            return i;
        }
    }
    return -1;
}

Material* ModelBase::FindMaterial(const char* name) const {
    return FindMaterialByCrc(crc32(name));
}

Material* ModelBase::FindMaterialByCrc(unsigned int crc) const {
    for (unsigned int i = 0; i < mMaterialSet.mMaterials.size(); i++) {
        Material* material = mMaterialSet.mMaterials[i];
        if (crc == material->GetNameCrc()) {
            return material;
        }
    }
    return 0;
}

void ModelBase::SetReflectivity(float rate) {
    for (unsigned int i = 0; i < mMaterialSet.mMaterials.size(); i++) {
        mMaterialSet.mMaterials[i]->mReflectivity = 255.0f * rate;
    }
}

void ModelBase::UpdateLod() {
    if (mLodNum > 1) {
        Sphere sphere = GetBoundSphere();
        // Both pictures of a split screen show the same model: the closer camera decides.
        const Camera& camera = RenderManager::instance_->GetCamera();
        float distance = sqrtf(RenderManager::instance_->GetViewSquareDistance(sphere.mCenter)) - sphere.mRadius;
        mSavedLodNo = mPose.mLodNo;
        distance = 0.0f > distance ? 0.0f : distance;
        float scale = tanf(camera.GetAngleOfView()) / tanf((float)M_PI / 3.0f);
        distance *= scale;
        for (mPose.mLodNo = mLodNum - 1; mPose.mLodNo != 0; mPose.mLodNo--) {
            float lodDistance = mLod[mPose.mLodNo].mDistance;
            if (fabsf(lodDistance) < FLT_EPSILON) {
                lodDistance = RenderConfig::instance_->mLodDistance[mPose.mLodNo - 1];
            }
            if (tns::draw_distance::scaleLodDistance(lodDistance) <= distance) {
                break;
            }
        }
    }
}

void ModelBase::LoadShadowModel(const char* name) {
    mHasShadowLod = 1;
    mUseShadowLod = 1;
    mShadowLod.LoadRequest(name, 0.0f);
}

void ModelBase::AddLod(const char* name, const char* material, float distance) {
    mLod[mLodNum++].LoadRequest(name, distance);
}

void ModelBase::ReleaseLods() {
    for (int i = 1; i < mLodNum; i++) {
        Lod* lod = &mLod[i];
        lod->mHandle.Release();
        lod->mChunk = 0;
    }
    mLodNum = 1;
}

void ModelBase::ReloadLods(int keepFirst) {
    mKeepFirstLod = keepFirst;
    if (mKeepFirstLod) {
        mLoadStep = 5;
    }
}

void ModelBase::InitLods() {
    for (int i = mKeepFirstLod != 0; i < mLodNum; i++) {
        mLod[i].mChunk = mLod[i].mHandle.GetChunk();
    }
    for (int i = mKeepFirstLod != 0; i < mLodNum; i++) {
        Lod* lod = &mLod[i];
        if (lod->mChunk != 0) {
            CreateNodeRemap(lod);
        }
    }
    if (mHasShadowLod && !mKeepFirstLod) {
        mShadowLod.mChunk = mShadowLod.mHandle.GetChunk();
        CreateNodeRemap(&mShadowLod);
    }
}

void ModelBase::CreateNodeRemap(Lod* lod) {
    Lod* first = &mLod[0];
    std::string leaf = FileGetLeaf(lod->mHandle.GetName());
    leaf = leaf.substr(0, leaf.find_first_of('.'));
    if (lod != first) {
        lod->mNodeRemap.Create(lod->mChunk->mNodeCount, MEMORY_TAG_6);
    }
    std::string firstLeaf = FileGetLeaf(first->mHandle.GetName());
    firstLeaf = firstLeaf.substr(0, firstLeaf.find_first_of('.'));
    int rootNo = GetNodeNoByName(firstLeaf.c_str(), 0);
    for (int i = 0; i < lod->mChunk->mNodeCount; i++) {
        const NodeChunk* node = lod->mChunk->mNodes[i];
        if (lod != first) {
            lod->mNodeRemap[i] = -1;
            for (int j = 0; j < GetNodeNum(); j++) {
                if (node->mNameCrc == mLod[0].mChunk->mNodes[j]->mNameCrc) {
                    lod->mNodeRemap[i] = j;
                    break;
                }
            }
            if (lod->mNodeRemap[i] == -1 && leaf == node->mName.get()) {
                lod->mNodeRemap[i] = rootNo;
            }
            if (lod->mNodeRemap[i] == -1) {
                char text[256];
                sprintf(text, "LOD Node '%s' not found in model %s", node->mName.get(), GetName());
                ErrorMessage::instance_->AddError(text);
            }
        }
    }
}

void ModelBase::SetNodeVisible(const char* name, int visible) {
    SetNodeVisibleCrc(crc32(name), visible);
}

void ModelBase::SetNodeVisibleCrc(unsigned int crc, int visible) {
    int nodeNo = GetNodeNoByCrc(crc, 0);
    if (nodeNo >= 0) {
        mNodeVisible[nodeNo] = visible != 0;
    }
}

void ModelBase::SetNodeTreeVisibleCrc(unsigned int crc, int visible, int children, int siblings) {
    SetNodeTreeVisible(GetNodeNoByCrc(crc, 0), visible, children, siblings);
}

void ModelBase::SetNodeTreeVisible(int nodeNo, int visible, int children, int siblings) {
    while (nodeNo >= 0) {
        const NodeChunk* node = mLod[0].mChunk->mNodes[nodeNo];
        SetNodeVisibleCrc(node->mNameCrc, visible);
        if (children && node->mChildNo >= 0) {
            SetNodeTreeVisible(node->mChildNo, visible, 1, 1);
        }
        if (!siblings) {
            break;
        }
        nodeNo = node->mNextNo;
    }
}

void ModelBase::ClearNodeVisible(const char* name) {
    ClearNodeVisibleCrc(crc32(name));
}

void ModelBase::ClearNodeVisibleCrc(unsigned int crc) {
    int nodeNo = GetNodeNoByCrc(crc, 0);
    if (nodeNo >= 0) {
        mNodeVisible[nodeNo] = true;
    }
}

int ModelBase::GetNodeVisible(const char* name) const {
    return GetNodeVisibleCrc(crc32(name));
}

int ModelBase::GetNodeVisibleCrc(unsigned int crc) const {
    int nodeNo = GetNodeNoByCrc(crc, 0);
    if (nodeNo >= 0) {
        return mNodeVisible[nodeNo];
    }
    return 1;
}

void ModelBase::SetMaterialVisible(const char* name, int visible) {
    SetMaterialVisibleCrc(crc32(name), visible);
}

void ModelBase::SetMaterialVisibleCrc(unsigned int crc, int visible) {
    int materialNo = GetMaterialNoByCrc(crc);
    if (materialNo >= 0) {
        mMaterialVisible[materialNo] = visible != 0;
    }
}

int ModelBase::IsMaterialVisible(unsigned int crc) const {
    int materialNo = GetMaterialNoByCrc(crc);
    if (materialNo >= 0) {
        return mMaterialVisible[materialNo];
    }
    return 0;
}

void ModelBase::SetMaterialVisibleAll(int visible) {
    for (unsigned int i = 0; i < mMaterialSet.mMaterials.size(); i++) {
        mMaterialVisible[i] = visible != 0;
    }
}

void ModelBase::SetNodeVariation(const char* name, const Vector3& translation, const Vector3& rotation,
                                 const Vector3& scale, unsigned int flags) {
    AddNodeVariation(ModelNodeVariation(name, translation, rotation, scale, flags));
}

void ModelBase::AddNodeVariation(const ModelNodeVariation& variation) {
    for (unsigned int i = 0; i < mNodeVariations.size(); i++) {
        if (variation.mNameCrc == mNodeVariations[i].mNameCrc) {
            mNodeVariations[i] = variation;
            return;
        }
    }
    mNodeVariations.push_back(variation);
    for (int i = 0; i < GetNodeNum(); i++) {
        if (variation.mNameCrc == mLod[0].mChunk->mNodes[i]->mNameCrc) {
            mNodeVariationNo[i] = mNodeVariations.size() - 1;
            return;
        }
    }
}

void ModelBase::ClearNodeVariationAll() {
    mNodeVariations.clear();
    for (int i = 0; i < GetNodeNum(); i++) {
        mNodeVariationNo[i] = -1;
    }
}

void ModelBase::SetNodeVariations(const SimpleVector<ModelNodeVariation>& variations) {
    ClearNodeVariationAll();
    mNodeVariations = variations;
    for (unsigned int i = 0; i < mNodeVariations.size(); i++) {
        for (int j = 0; j < GetNodeNum(); j++) {
            if (mLod[0].mChunk->mNodes[j]->mNameCrc == mNodeVariations[i].mNameCrc) {
                mNodeVariationNo[j] = i;
                break;
            }
        }
    }
}

void ModelBase::ClearNodeVariation(const char* name) {
    unsigned int crc = crc32(name);
    int index = -1;
    for (unsigned int i = 0; i < mNodeVariations.size(); i++) {
        if (crc == mNodeVariations[i].mNameCrc) {
            index = i;
            break;
        }
    }
    if (index >= 0) {
        mNodeVariations.erase(mNodeVariations.GetData() + index);
        for (int i = 0; i < GetNodeNum(); i++) {
            if (index == mNodeVariationNo[i]) {
                mNodeVariationNo[i] = -1;
            } else if (mNodeVariationNo[i] > index) {
                mNodeVariationNo[i]--;
            }
        }
    }
}

const ModelNodeVariation* ModelBase::GetNodeVariation(const char* name) const {
    unsigned int crc = crc32(name);
    for (unsigned int i = 0; i < mNodeVariations.size(); i++) {
        if (crc == mNodeVariations[i].mNameCrc) {
            return &mNodeVariations[i];
        }
    }
    return 0;
}

void ModelBase::SetMaterialColor(const char* name, const Color& matColor, const Color& specColor,
                                 const Color& ambColor) {
    unsigned int crc = crc32(name);
    for (unsigned int i = 0; i < mMaterialSet.mMaterials.size(); i++) {
        Material* material = mMaterialSet.mMaterials[i];
        if (material->mNameCrc == crc) {
            material->SetMatColor(ToGXColor(matColor));
            material->SetSpecColor(ToGXColor(specColor));
            material->SetAmbColor(ToGXColor(ambColor));
        }
    }
}

Material* ModelBase::GetMaterialVariation(const char* name) const {
    unsigned int crc = crc32(name);
    for (unsigned int i = 0; i < mMaterialSet.mMaterials.size(); i++) {
        Material* material = mMaterialSet.mMaterials[i];
        if (material->mNameCrc == crc) {
            return material;
        }
    }
    return 0;
}

void ModelBase::SetPixelMode(int pixelMode) {
    if (pixelMode == Material::MODE_SEMI_Z_PRE_PASS) {
        unsigned int count = mMaterialSet.mMaterials.size();
        for (unsigned int i = 0; i < count; i++) {
            Material* material = mMaterialSet.mMaterials[i];
            if (material->IsAlphaTest() == 1) {
                material->SetPixelMode(Material::MODE_SEMI_PICK_OUT_Z_PRE_PASS);
                material->SetFlags(Material::FLAG_Z_PRE_PASS);
            } else if (material->IsBlend() == 1) {
                material->mSortPriority = -1;
            } else {
                material->SetPixelMode(pixelMode);
                material->SetFlags(Material::FLAG_Z_PRE_PASS);
            }
        }
    } else if (pixelMode == Material::MODE_SEMI) {
        unsigned int count = mMaterialSet.mMaterials.size();
        for (unsigned int i = 0; i < count; i++) {
            Material* material = mMaterialSet.mMaterials[i];
            if (material->IsAlphaTest() == 1) {
                material->SetPixelMode(Material::MODE_PICK_OUT);
                material->ClearFlags(Material::FLAG_Z_PRE_PASS);
            }
        }
    } else if (pixelMode == Material::MODE_OPACITY) {
        unsigned int count = mMaterialSet.mMaterials.size();
        for (unsigned int i = 0; i < count; i++) {
            Material* material = mMaterialSet.mMaterials[i];
            if (material->IsAlphaTest() == 1) {
                material->SetPixelMode(Material::MODE_PICK_OUT);
                material->ClearFlags(Material::FLAG_Z_PRE_PASS);
            } else if (!material->TestFlags(~2)) {
                material->mSortPriority = -1;
            } else {
                material->SetPixelMode(Material::MODE_OPACITY);
                material->ClearFlags(Material::FLAG_Z_PRE_PASS);
            }
        }
    }
    SetMaterialAttributes(&mMaterialSet);
}

void ModelBase::SetMaterialState(int mode, int noLight, int noFog, int noDepthTest, int noDepthWrite) {
    unsigned int count = mMaterialSet.mMaterials.size();
    for (unsigned int i = 0; i < count; i++) {
        Material* material = mMaterialSet.mMaterials[i];
        material->SetPixelMode(mode);
        unsigned char value = Material::LIGHTING_ON;
        if (noLight) {
            value = Material::LIGHTING_OFF;
        }
        material->mLighting = value;
        material->mState.mFog = noFog == 0;
        material->mState.mDepthTest = noDepthTest == 0;
        material->mState.mDepthWrite = noDepthWrite == 0;
    }
    SetMaterialAttributes(&mMaterialSet);
}

void ModelBase::SetBrightness(int brightness) {
    unsigned int count = mMaterialSet.mMaterials.size();
    for (unsigned int i = 0; i < count; i++) {
        mMaterialSet.mMaterials[i]->mBrightness = brightness;
    }
}

void ModelBase::SetTextureTrans(float u, float v) {
    for (unsigned int i = 0; i < mMaterialSet.mMaterials.size(); i++) {
        mMaterialSet.mMaterials[i]->SetTextureTrans(u, v);
    }
}

// Removed by the linker. Reconstructed from the texts "color" and "outline_LS" at 0x80732529, the names of two shaders,
// and from mOutlineColorMaterialSet, mOutlineMaterialSet and ATTRIBUTE_OUTLINE, which DrawRegister and 0x8008E818 use
// for LAYER_OUTLINE_COLOR and LAYER_3D_OUTLINE and which nothing else sets; the names and bodies are not proven.
// LAYER_3D_OUTLINE changes the color of the first material only, so the set has one material for the whole model.
ModelMaterialSet* ModelBase::CreateOutlineMaterialSet(const char* shaderName) const {
    ModelMaterialSet* set = new (MEMORY_TAG_6, "", "", 0) ModelMaterialSet;
    ShaderLod* shader = ShaderManager::instance_->FindShaderLod(shaderName);
    shader->mRefCount++;
    set->mMaterials.Create(1, MEMORY_TAG_6);
    shader->CreateMaterial(&set->mMaterials[0]);
    for (int i = 0; i < mLodNum; i++) {
        set->mLodMaterialNo[i].Create(mMaterialSet.mLodMaterialNo[i].size(), MEMORY_TAG_6);
        for (unsigned int j = 0; j < set->mLodMaterialNo[i].size(); j++) {
            set->mLodMaterialNo[i][j] = 0;
        }
    }
    return set;
}

void ModelBase::SetOutline(const Color& color) {
    mOutlineColor = color;
    if (mOutlineColorMaterialSet == 0) {
        mOutlineColorMaterialSet = CreateOutlineMaterialSet("color");
    }
    if (mOutlineMaterialSet == 0) {
        mOutlineMaterialSet = CreateOutlineMaterialSet("outline_LS");
    }
    SetAttribute(ATTRIBUTE_OUTLINE);
}

Sphere ModelBase::GetBoundSphere() const {
    Matrix3x4 matrix = GetBoundMatrix();
    float scale = mScale * mBoundScale;
    Sphere sphere;
    sphere.mCenter = matrix * mBoundCenter;
    sphere.mRadius = mBoundRadius * scale;
    return sphere;
}

Matrix3x4 ModelBase::CalcBoundMatrix() const {
    Matrix3x4 matrix = GetPose().mMtx;
    if (mBoundNodeNo >= 0) {
        if (mBoundNodeNo2 >= 0) {
            matrix = (mPose.mNodeMtx[mBoundNodeNo] + mPose.mNodeMtx[mBoundNodeNo2]) * 0.5f;
        } else {
            matrix = mPose.mNodeMtx[mBoundNodeNo];
        }
    }
    return matrix;
}

Matrix3x4 ModelBase::GetBoundMatrix() const {
    return CalcBoundMatrix();
}

AABB ModelBase::GetBoundBox() const {
    AABB box;
    box.mMin = GetChunk()->GetMin();
    box.mMax = GetChunk()->GetMax();
    const Pose& pose = GetPose();
    Matrix3x4 matrix(pose.mMtx);
    if (mBoundNodeNo >= 0) {
        const Matrix3x4* inverseBind = mLod[0].mHandle.GetInverseBind();
        if (mBoundNodeNo2 >= 0) {
            int nodeNo = mBoundNodeNo;
            Matrix3x4 matrix0 = inverseBind[nodeNo].GetPreMultiplied(pose.mNodeMtx[nodeNo]);
            AABB box0 = box.GetScaled(mBoundScale);
            box0 = box0.GetTransformed(matrix0);
            nodeNo = mBoundNodeNo2;
            Matrix3x4 matrix1 = inverseBind[nodeNo].GetPreMultiplied(pose.mNodeMtx[nodeNo]);
            AABB box1 = box.GetScaled(mBoundScale);
            box1 = box1.GetTransformed(matrix1);
            box = box0.GetUnion(box1);
            return box;
        }
        int nodeNo = mBoundNodeNo;
        matrix = inverseBind[nodeNo].GetPreMultiplied(pose.mNodeMtx[nodeNo]);
    }
    box = box.GetScaled(mBoundScale);
    box = box.GetTransformed(matrix);
    return box;
}

void ModelBase::SetProjectedTexture(Texture* texture, Vector2 position, float scale) {
    if (texture == 0) {
        return;
    }
    unsigned int count = mMaterialSet.mMaterials.size();
    for (unsigned int i = 0; i < count; i++) {
        Material* material = mMaterialSet.mMaterials[i];
        int textureNo = mMaterialSet.mProjectedTextureNos[i];
        if (textureNo > -1) {
            MaterialTexture* slot = material->GetTexture(textureNo);
            slot->SetScaleX(scale);
            slot->SetScaleY(scale);
            slot->SetTransX(position.x);
            slot->SetTransY(position.y);
            slot->SetTexture(texture);
        }
    }
}

void ModelBase::AddTextureOverride(const char* name, ITextureCompositor* compositor) {
    TextureOverride* textureOverride = new (MEMORY_TAG_6, "", "", 0) TextureOverride;
    textureOverride->mName = name;
    textureOverride->mNameCrc = crc32(name);
    textureOverride->mCompositor = compositor;
    textureOverride->mHandle = compositor->mResult;
    mTextureOverrides.push_back(textureOverride);
}

Texture* ModelBase::FindTextureOverride(const std::string& name) {
    if (mTextureOverrides.size() != 0) {
        unsigned int crc = crc32(name.c_str());
        for (unsigned int i = 0; i < mTextureOverrides.size(); i++) {
            if (crc == mTextureOverrides[i]->mNameCrc && name == mTextureOverrides[i]->mName) {
                return mTextureOverrides[i]->mHandle.GetResult();
            }
        }
    }
    return 0;
}

void ModelBase::UpdateMaterialAnimations() {
    for (unsigned int i = 0; i < mMaterialSet.mMaterials.size(); i++) {
        if (mMaterialSet.mMaterials[i]->mAnimationNum != 0) {
            mMaterialSet.mMaterials[i]->UpdateAnimations(1.0f / 30.0f);
        }
    }
}

void ModelBase::SetBoundNodes(int nodeNo0, int nodeNo1) {
    mBoundNodeNo = nodeNo0;
    mBoundNodeNo2 = nodeNo1;
    if (nodeNo0 >= 0) {
        if (nodeNo1 >= 0) {
            mBoundCenter -= (GetTranslation(*GetNodeMatrix(nodeNo0)) + GetTranslation(*GetNodeMatrix(nodeNo1))) * 0.5f -
                            GetTranslation(mPose.mMtx);
        } else {
            mBoundCenter -= GetTranslation(*GetNodeMatrix(nodeNo0)) - GetTranslation(mPose.mMtx);
        }
    }
}

void ModelBase::SetTextureProjectEffect(TextureProjectEffect& data) {
    if (mProjectEffect) {
        *mProjectEffect = data;
        SetAttribute(ATTRIBUTE_TEXTURE_PROJECT);
    }
}

void ModelBase::GetFileCrcs(SimpleVector<unsigned int>& models, SimpleVector<CompositedTexture*>& textures) const {
    for (int i = 0; i < mLodNum; i++) {
        models.push_back(mLod[i].mHandle.GetFileNameCrc());
    }
    models.push_back(mMaterialHandle.GetFileNameCrc());
    for (unsigned int i = 0; i < mMaterialSet.mMaterials.size(); i++) {
        for (int j = 0; j < mMaterialSet.mMaterials[i]->GetNumTextures(); j++) {
            Texture* texture = mMaterialSet.mMaterials[i]->GetTexture(j)->GetTexture();
            if (texture != 0) {
                models.push_back(texture->mHandle.GetFileNameCrc());
            }
        }
    }
    for (unsigned int i = 0; i < mTextureOverrides.size(); i++) {
        textures.push_back(mTextureOverrides[i]->mHandle.GetTexture());
    }
}

// Removed by the linker. Reconstructed from the texts "Flags" to "Shadow Proj" at 0x8073253A; the name and the
// parameter are in LastWorld_tools.rso, the body is not proven.
// The masks are the attributes that the drawing tests for these meanings:
// ATTRIBUTE_INVERTED asks for the other culling in the layer of the occluders (0x8008E818).
void ModelBase::AddAttributesToMindows(MindowsFolder* parent) {
    MindowsFolder* folder = parent->AddFolder("Flags");
    folder->AddFlag("Shadow Caster", &mAttributes, ATTRIBUTE_SHADOW_CASTER, 0, 0);
    folder->AddFlag("Shadow Receiver", &mAttributes, ATTRIBUTE_SHADOW_RECEIVER, 0, 0);
    folder->AddFlag("Coverage Receiver", &mAttributes, ATTRIBUTE_COVERAGE_RECEIVER, 0, 0);
    folder->AddFlag("Reflect", &mAttributes, ATTRIBUTE_REFLECT, 0, 0);
    folder->AddFlag("Refract", &mAttributes, ATTRIBUTE_REFRACT, 0, 0);
    folder->AddFlag("Force Reflect/Refract", &mAttributes, ATTRIBUTE_FORCE_REFLECT, 0, 0);
    folder->AddFlag("Occluder", &mAttributes, ATTRIBUTE_OCCLUDER, 0, 0);
    folder->AddFlag("Inverted", &mAttributes, ATTRIBUTE_INVERTED, 0, 0);
    folder->AddFlag("Shadow Proj", &mAttributes, ATTRIBUTE_SHADOW_PROJ, 0, 0);
}

// Removed by the linker. Reconstructed from the texts "vector length error" at 0x807325B4 and "tree::insert length
// error" at 0x807325DA and from the text of the allocator of std::string at 0x80778910: a function here filled a vector
// of strings and a map. The map from textures to bool is in LastWorld_tools.rso, the model is 0x80096218, which
// collects the numbers of the names; the name and body are not proven.
void ModelBase::GetTextureNames(std::vector<std::string>& names) const {
    std::map<Texture*, bool> found;
    for (unsigned int i = 0; i < mMaterialSet.mMaterials.size(); i++) {
        for (int j = 0; j < mMaterialSet.mMaterials[i]->GetNumTextures(); j++) {
            Texture* texture = mMaterialSet.mMaterials[i]->GetTexture(j)->GetTexture();
            if (texture != 0 && !found[texture]) {
                found[texture] = true;
                names.push_back(texture->mHandle.GetName());
            }
        }
    }
}

Model::Model(unsigned int attributes, unsigned int motionNum)
    : ModelBase(attributes), mActiveSetNum(1), mMotionSpeed(1.0f), mPBoneForceDir(0.0f, 0.0f, 0.0f),
      mPBoneForceMax(0.0f), mPBoneForceMin(0.0f), mPBoneForceTime(0), mHipsNodeNo(-1), mHipsScale(0.0f) {
    CreateSharedBuffers();
    for (int i = 0; i < 6; i++) {
        mMotionSets[i].mMotionNo = -1;
        mMotionSets[i].mFrame = 0.0f;
        mMotionSets[i].mSpeed = 1.0f;
        mMotionSets[i].mLoop = true;
        mMotionSets[i].mBlend = 0.0f;
        mMotionSets[i].mBlendSpeed = 0.1f;
        mMotionSets[i].mBlendMax = 1.0f;
        mMotionSets[i].mWeight = 1.0f;
        mMotionSets[i].mMotion = 0;
        mMotionSets[i].mPrevMotion = 0;
        mMotionSets[i].mPrevFrame = 0.0f;
        mMotionSets[i].mPrevBlend = 0.0f;
    }
    if (HasMotions()) {
        mMotions.Create(motionNum, MEMORY_TAG_11);
    }
}

Model::~Model() {
    for (unsigned int i = 0; i < mPBones.size(); i++) {
        delete mPBones[i];
    }
}

void Model::AddPBone(CsvTab& csv) {
    if (mPBones.size() < 8) {
        int type = atoi(csv.GetNextCell());
        if (type == 0) {
            PBoneInterface* bone = new (MEMORY_TAG_6, "", "", 0) PBoneBasic;
            bone->Load(this, csv);
            mPBones.push_back(bone);
        } else if (type == 1) {
            PBoneInterface* bone = new (MEMORY_TAG_6, "", "", 0) PBoneOutForce;
            bone->Load(this, csv);
            mPBones.push_back(bone);
        }
    }
}

void Model::ResetPBones() {
    for (unsigned int i = 0; i < mPBones.size(); i++) {
        mPBones[i]->ResetLength();
    }
}

void Model::UpdatePBones() {
    for (unsigned int i = 0; i < mPBones.size(); i++) {
        if (mPBoneForceTime > 0) {
            Vector3 force = mPBoneForceDir;
            force *= GetRandomFloat(mPBoneForceMin, mPBoneForceMax);
            Matrix3x4 matrix = RotMatrixY(0.08726646f * RANDOM_RATE());
            force.Transform(matrix);
            mPBones[i]->SetForce(force);
        }
        mPBones[i]->Update();
    }
    mPBoneForceTime--;
}

void Model::SetPBoneForce(Vector3& direction, float max, float min, int time) {
    mPBoneForceDir = direction.GetNormalize();
    mPBoneForceMax = max;
    mPBoneForceMin = min;
    mPBoneForceTime = time;
}

void Model::CreateMotionBuffers() {
    if (mLod[0].mChunk != 0) {
        if (HasMotions()) {
            mNodeLastFrames.Create(mLod[0].mChunk->mNodeCount, MEMORY_TAG_11);
            mMotionBuffers.Create(mLod[0].mChunk->mNodeCount, MEMORY_TAG_11);
        }
        CreateMotionBufferMaps();
    }
}

void Model::ReleaseMotion(int motionNo) {
    mMotions[motionNo].Release();
    mMotionDBHandles[motionNo].Release();
}

void Model::LoadMotion(int motionNo, const char* name) {
    mMotions[motionNo].LoadRequest(name);
}

void Model::CopyMotion(int motionNo, Motion& motion) {
    if (GetMotionMax() <= motionNo || motionNo < 0) {
        return;
    }
    mMotions[motionNo].Copy(motion);
    mMotionDBHandles[motionNo].Load(this, motion);
}

int Model::GetMotionNum() const {
    int num = 0;
    for (int i = 0; i < GetMotionMax(); i++) {
        if (mMotions[i].IsLoaded()) {
            num++;
        }
    }
    return num;
}

int Model::IsLoadingMotion() {
    int loading = 0;
    for (int i = 0; i < GetMotionMax(); i++) {
        if (mMotions[i].IsLoading()) {
            loading = 1;
        }
    }
    return loading;
}

void Model::CreateMotionBufferMaps() {
    if (HasMotions()) {
        mMotionDBHandles.Create(mMotions.size(), MEMORY_TAG_6);
        for (unsigned int i = 0; i < mMotions.size(); i++) {
            mMotionDBHandles[i].Load(this, mMotions[i]);
        }
    }
}

void Model::SetMotion(int set, int motionNo, float blend, int loop, int force, float blendSpeed, int movesEyes) {
    if (force || motionNo != mMotionSets[set].mMotionNo) {
        mMotionSets[set].mPrevMotion = mMotionSets[set].mMotion;
        mMotionSets[set].mPrevFrame = mMotionSets[set].mFrame;
        mMotionSets[set].mPrevBlend = mMotionSets[set].mBlend;
        mMotionSets[set].mMotionNo = motionNo;
        if (motionNo >= 0 && motionNo < GetMotionMax() && mMotions[motionNo].IsLoaded()) {
            mMotionSets[set].mMotion = &mMotions[motionNo];
            mMotionSets[set].mFrame = 0.0f;
            mMotionSets[set].mBlend = blend;
            mMotionSets[set].mLoop = loop != 0;
            mMotionSets[set].mBlendSpeed = blendSpeed;
            mMotionSets[set].mMovesEyes = movesEyes != 0;
        } else {
            mMotionSets[set].mMotion = 0;
        }
    } else {
        mMotionSets[set].mLoop = loop != 0;
    }
}

void Model::ClearMotion(int set, float blend) {
    mMotionSets[set].mPrevMotion = mMotionSets[set].mMotion;
    mMotionSets[set].mPrevFrame = mMotionSets[set].mFrame;
    mMotionSets[set].mPrevBlend = mMotionSets[set].mBlend;
    if (set == 3) {
        mMotionSets[set].mMotion = 0;
        mMotionSets[set].mBlend = MIN(blend, mMotionSets[set].mPrevBlend);
    } else {
        mMotionSets[set].mMotionNo = -1;
        mMotionSets[set].mMotion = 0;
        if (set >= 3) {
            mMotionSets[set].mFrame = 0.0f;
            mMotionSets[set].mBlend = blend;
            mMotionSets[set].mLoop = false;
        }
    }
}

const Motion* Model::GetMotion(int motionNo) const {
    if (motionNo < 0 || motionNo >= GetMotionMax()) {
        return 0;
    }
    if (!mMotions[motionNo].IsLoaded()) {
        return 0;
    }
    return &mMotions[motionNo];
}

float Model::GetMotionEndFrame(int set) const {
    if (mMotionSets[set].mMotion != 0) {
        return mMotionSets[set].mMotion->GetLastFrame();
    }
    return 0.0f;
}

void Model::CopyMotionBuffers(const Model* model) {
    for (int i = 0; i < GetNodeNum(); i++) {
        int nodeNo = model->GetNodeNoByCrc(mLod[0].mChunk->mNodes[i]->mNameCrc, 0);
        if (nodeNo >= 0) {
            mMotionBuffers[i] = model->mMotionBuffers[nodeNo];
        }
    }
}

int Model::UpdateMotion(int step) {
    if (mLod[0].mChunk == 0) {
        return 0;
    }
    if (TestAttribute(ATTRIBUTE_SKIP_HIDDEN_MOTION) && !mIsVisible) {
        AdvanceMotion();
        return 0;
    }
    unsigned int leftEye = crc32("eye_L");
    unsigned int rightEye = crc32("eye_R");
    if (mMotionSets[0].mMotion != 0) {
        const Motion* motion;
        MotionSet* sets = mMotionSets;
        MotionBuffer* result = GetSharedBuffer(3);
        float frameStep = RenderConfig::Order()->GetFrameStep() * mMotionSpeed;
        int lodNo = mPose.mLodNo;
        const ModelChunk* chunk = mLod[lodNo].mChunk;
        const int* remap = mLod[lodNo].mNodeRemap.GetData();
        for (int i = 0; i < mActiveSetNum; i++) {
            MotionSet* set = &sets[i];
            motion = set->mMotion;
            if (motion != 0) {
                if (step) {
                    set->mBlend += set->mBlendSpeed * frameStep;
                }
                if (set->mBlend > set->mBlendMax) {
                    set->mBlend = set->mBlendMax;
                }
                if (mActiveSetNum == 1) {
                    if (fabsf(set->mBlend - 1.0f) < FLT_EPSILON) {
                        result = mMotionBuffers.GetData();
                    }
                    memset(result, 0, mMotionBuffers.size() * sizeof(MotionBuffer));
                    for (int j = 0; j < chunk->mNodeCount; j++) {
                        const NodeChunk* node = chunk->mNodes[j];
                        if (set->mMovesEyes || (node->mNameCrc != leftEye && node->mNameCrc != rightEye)) {
                            int nodeNo = remap != 0 ? remap[node->mNodeNo] : node->mNodeNo.get();
                            int curveNo = mMotionDBHandles[set->mMotionNo].mCurveNos[nodeNo];
                            if (curveNo >= 0) {
                                motion->CalcNode(&result[nodeNo], curveNo, mNodeLastFrames[nodeNo].mLastFrames,
                                                 set->mFrame);
                            }
                        }
                    }
                    if (mHipsNodeNo >= 0) {
                        if (strncmp(FileGetLeaf(motion->mHandle.GetName()).c_str(), mHipsMotionName.c_str(),
                                    mHipsMotionName.length())) {
                            result[mHipsNodeNo].mTranslation.y *= mHipsScale;
                        }
                    }
                } else {
                    MotionBuffer* buffer = GetSharedBuffer(i);
                    if (set->mWeight > 0.0f) {
                        memset(buffer, 0, mMotionBuffers.size() * sizeof(MotionBuffer));
                        for (int j = 0; j < chunk->mNodeCount; j++) {
                            const NodeChunk* node = chunk->mNodes[j];
                            int nodeNo = remap != 0 ? remap[node->mNodeNo] : node->mNodeNo.get();
                            int curveNo = mMotionDBHandles[set->mMotionNo].mCurveNos[nodeNo];
                            if (curveNo >= 0) {
                                motion->CalcNode(&buffer[nodeNo], curveNo, mNodeLastFrames[nodeNo].mLastFrames,
                                                 set->mFrame);
                            }
                        }
                    }
                    if (mHipsNodeNo >= 0) {
                        if (strncmp(FileGetLeaf(motion->mHandle.GetName()).c_str(), mHipsMotionName.c_str(),
                                    mHipsMotionName.length())) {
                            buffer[mHipsNodeNo].mTranslation.y *= mHipsScale;
                        }
                    }
                }
                if (step) {
                    set->mFrame += set->mSpeed * frameStep;
                }
                while (set->mLoop && set->mFrame >= motion->GetLastFrame() && set->mSpeed > 0.0f) {
                    set->mFrame -= motion->GetLastFrame();
                }
                while (set->mLoop && set->mFrame < 0.0f && set->mSpeed < 0.0f) {
                    set->mFrame += motion->GetLastFrame();
                }
            }
        }
        if (mActiveSetNum != 1) {
            int first = 1;
            for (int i = 0; i < mActiveSetNum; i++) {
                MotionSet* set = &sets[i];
                if (set->mMotion != 0 && !(set->mWeight <= 0.0f)) {
                    const MotionBuffer* buffer = GetSharedBuffer(i);
                    if (first) {
                        memcpy(result, buffer, mMotionBuffers.size() * sizeof(MotionBuffer));
                        first = 0;
                    } else {
                        float rate = set->mWeight / (set->mWeight + GetMotionWeight(i - 1));
                        if (i == 1) {
                            BlendMotionBuffer(result, mMotionBuffers.size(), GetSharedBuffer(0), buffer, rate);
                        } else {
                            BlendMotionBuffer(result, mMotionBuffers.size(), result, buffer, rate);
                        }
                    }
                }
            }
        }
        if (fabsf(mMotionSets[0].mBlend - 1.0f) < FLT_EPSILON) {
            if (mActiveSetNum != 1) {
                memcpy(mMotionBuffers.GetData(), result, mMotionBuffers.size() * sizeof(MotionBuffer));
            }
        } else {
            BlendMotionBuffer(mMotionBuffers.GetData(), mMotionBuffers.size(), mMotionBuffers.GetData(), result,
                              mMotionSets[0].mBlend);
        }
    }
    UpdateUpperBodyMotion(step);
    UpdateNodeMotions(step);
    if (mMotionCallback) {
        mMotionCallback(mMotionBuffers.GetData(), GetNodeNum());
    }
    return 1;
}

void Model::AdvanceMotion() {
    const Motion* motion;
    float frameStep = RenderConfig::Order()->GetFrameStep() * mMotionSpeed;
    for (int i = 0; i < mActiveSetNum; i++) {
        MotionSet* set = &mMotionSets[i];
        motion = set->mMotion;
        if (motion != 0) {
            set->mBlend += set->mBlendSpeed * frameStep;
            if (set->mBlend > set->mBlendMax) {
                set->mBlend = set->mBlendMax;
            }
            set->mFrame += set->mSpeed * frameStep;
            if (set->mLoop && set->mFrame >= motion->GetLastFrame() && set->mSpeed > 0.0f) {
                set->mFrame -= motion->GetLastFrame();
            }
            if (set->mLoop && set->mFrame < 0.0f && set->mSpeed < 0.0f) {
                set->mFrame += motion->GetLastFrame();
            }
        }
    }
    MotionSet* upper = &mMotionSets[3];
    if (upper->mMotion != 0 || upper->mPrevMotion != 0) {
        motion = upper->mMotion != 0 ? upper->mMotion : upper->mPrevMotion;
        if (upper->mMotion == 0) {
            upper->mBlend -= upper->mBlendSpeed * frameStep;
            if (upper->mBlend <= 0.0f) {
                upper->mBlend = 0.0f;
                upper->mPrevMotion = 0;
                upper->mMotionNo = -1;
            }
        } else {
            upper->mBlend += upper->mBlendSpeed * frameStep;
        }
        if (upper->mBlend > upper->mBlendMax) {
            upper->mBlend = upper->mBlendMax;
        }
        upper->mFrame += upper->mSpeed * frameStep;
        if (upper->mLoop && upper->mFrame >= motion->GetLastFrame()) {
            upper->mFrame -= motion->GetLastFrame();
        }
    }
    for (int i = 4; i <= 5; i++) {
        MotionSet* set = &mMotionSets[i];
        motion = set->mMotion;
        if (motion != 0) {
            set->mBlend += set->mBlendSpeed * frameStep;
            if (set->mBlend > set->mBlendMax) {
                set->mBlend = set->mBlendMax;
            }
            set->mFrame += set->mSpeed * frameStep;
            if (set->mLoop && set->mFrame >= motion->GetLastFrame()) {
                set->mFrame -= motion->GetLastFrame();
            }
        }
    }
}

void BlendMotionBuffer(MotionBuffer* out, unsigned int count, const MotionBuffer* a, const MotionBuffer* b,
                       float rate) {
    float rest = 1.0f - rate;
    for (unsigned int i = 0; i < count; i++) {
        if (a->mFlags & MotionBuffer::FLAG_TRANSLATION) {
            if (b->mFlags & MotionBuffer::FLAG_TRANSLATION) {
                if (fabsf(rate) < FLT_EPSILON) {
                    out->mTranslation = a->mTranslation;
                } else if (rate == 1.0f) {
                    out->mTranslation = b->mTranslation;
                } else {
                    out->mTranslation.x = a->mTranslation.x * rest + b->mTranslation.x * rate;
                    out->mTranslation.y = a->mTranslation.y * rest + b->mTranslation.y * rate;
                    out->mTranslation.z = a->mTranslation.z * rest + b->mTranslation.z * rate;
                }
            } else {
                out->mTranslation = a->mTranslation;
            }
        } else if (b->mFlags & MotionBuffer::FLAG_TRANSLATION) {
            out->mTranslation = b->mTranslation;
        } else {
            out->mTranslation.Set(0.0f, 0.0f, 0.0f);
        }
        if (a->mFlags & MotionBuffer::FLAG_ROTATION) {
            if (b->mFlags & MotionBuffer::FLAG_ROTATION) {
                if (fabsf(rate) < FLT_EPSILON) {
                    out->mRotation = a->mRotation;
                } else if (rate == 1.0f) {
                    out->mRotation = b->mRotation;
                } else {
                    out->mRotation = SlerpQuaternion(a->mRotation, b->mRotation, rate);
                }
            } else {
                out->mRotation = a->mRotation;
            }
        } else if (b->mFlags & MotionBuffer::FLAG_ROTATION) {
            out->mRotation = b->mRotation;
        } else {
            out->mRotation.x = 0.0f;
            out->mRotation.y = 0.0f;
            out->mRotation.z = 0.0f;
            out->mRotation.w = 1.0f;
        }
        if (a->mFlags & MotionBuffer::FLAG_SCALE) {
            if (b->mFlags & MotionBuffer::FLAG_SCALE) {
                if (fabsf(rate) < FLT_EPSILON) {
                    out->mScale = a->mScale;
                } else if (rate == 1.0f) {
                    out->mScale = b->mScale;
                } else {
                    out->mScale.x = a->mScale.x * rest + b->mScale.x * rate;
                    out->mScale.y = a->mScale.y * rest + b->mScale.y * rate;
                    out->mScale.z = a->mScale.z * rest + b->mScale.z * rate;
                }
            } else {
                out->mScale = a->mScale;
            }
        } else if (b->mFlags & MotionBuffer::FLAG_SCALE) {
            out->mScale = b->mScale;
        } else {
            out->mScale.Set(1.0f, 1.0f, 1.0f);
        }
        out->mFlags = a->mFlags | b->mFlags;
        out++;
        a++;
        b++;
    }
}

void Model::UpdateMotionNode(int nodeNo, int siblings, int overwrite, const ModelChunk* chunk, MotionSet* set,
                             const int* remap) {
    MotionBuffer buffer;
    while (nodeNo >= 0) {
        const NodeChunk* node = chunk->mNodes[nodeNo];
        int bufferNo = remap != 0 ? remap[node->mNodeNo] : node->mNodeNo.get();
        int curveNo = mMotionDBHandles[set->mMotionNo].mCurveNos[bufferNo];
        if (curveNo >= 0) {
            if (overwrite) {
                set->mMotion->CalcNode(&mMotionBuffers[bufferNo], curveNo, mNodeLastFrames[bufferNo].mLastFrames,
                                       set->mFrame);
            } else {
                // BUG: the flags in buffer are never cleared, a node also gets the values of the nodes before it.
                set->mMotion->CalcNode(&buffer, curveNo, mNodeLastFrames[bufferNo].mLastFrames, set->mFrame);
                BlendMotionBuffer(&mMotionBuffers[bufferNo], 1, &mMotionBuffers[bufferNo], &buffer, set->mBlend);
            }
        }
        if (node->mChildNo >= 0) {
            UpdateMotionNode(node->mChildNo, 1, overwrite, chunk, set, remap);
        }
        if (!siblings) {
            break;
        }
        nodeNo = node->mNextNo;
    }
}

void Model::UpdateUpperBodyMotion(int step) {
    MotionSet* set = &mMotionSets[3];
    if (set->mMotion == 0 && set->mPrevMotion == 0) {
        return;
    }
    const ModelChunk* chunk = mLod[mPose.mLodNo].mChunk;
    const int* remap = mLod[mPose.mLodNo].mNodeRemap.GetData();
    const Motion* motion = set->mMotion != 0 ? set->mMotion : set->mPrevMotion;
    float frameStep = RenderConfig::Order()->GetFrameStep() * mMotionSpeed;
    int ending = 0;
    if (set->mMotion == 0) {
        if (step) {
            set->mBlend -= set->mBlendSpeed;
        }
        if (set->mBlend <= 0.0f) {
            set->mBlend = 0.0f;
            set->mPrevMotion = 0;
            set->mMotionNo = -1;
            return;
        }
        ending = 1;
    } else if (step) {
        set->mBlend += set->mBlendSpeed;
    }
    if (set->mBlend > set->mBlendMax) {
        set->mBlend = set->mBlendMax;
    }
    if (ending) {
        set->mMotion = set->mPrevMotion;
    }
    UpdateMotionNode(GetNodeNoByName("spine", mPose.mLodNo), 0, fabsf(set->mBlend - 1.0f) < FLT_EPSILON, chunk, set,
                     remap);
    if (ending) {
        set->mMotion = 0;
    }
    if (step) {
        set->mFrame += set->mSpeed * frameStep;
    }
    if (set->mLoop && set->mFrame >= motion->GetLastFrame()) {
        set->mFrame -= motion->GetLastFrame();
    }
}

void CompleteMotionBuffer(MotionBuffer* buffer, const NodeChunk* node) {
    if ((buffer->mFlags & MotionBuffer::FLAG_TRANSLATION) != MotionBuffer::FLAG_TRANSLATION) {
        buffer->mTranslation = node->GetTranslation();
        buffer->mFlags |= MotionBuffer::FLAG_TRANSLATION;
    }
    if ((buffer->mFlags & MotionBuffer::FLAG_ROTATION) != MotionBuffer::FLAG_ROTATION) {
        buffer->mRotation = RotQuaternion(node->GetRotation());
        buffer->mFlags |= MotionBuffer::FLAG_ROTATION;
    }
    if ((buffer->mFlags & MotionBuffer::FLAG_SCALE) != MotionBuffer::FLAG_SCALE) {
        buffer->mScale = node->GetScale();
        buffer->mFlags |= MotionBuffer::FLAG_SCALE;
    }
}

void Model::UpdateNodeMotions(int step) {
    int lodNo = mPose.mLodNo;
    const ModelChunk* chunk = mLod[lodNo].mChunk;
    const int* remap = mLod[lodNo].mNodeRemap.GetData();
    MotionBuffer buffer;
    MotionBuffer prevBuffer;
    float frameStep = RenderConfig::Order()->GetFrameStep() * mMotionSpeed;
    for (int i = 4; i <= 5; i++) {
        MotionSet* set = &mMotionSets[i];
        const Motion* motion = set->mMotion;
        if (motion != 0) {
            if (step) {
                set->mBlend += set->mBlendSpeed;
            }
            if (set->mBlend > set->mBlendMax) {
                set->mBlend = set->mBlendMax;
            }
            if (step) {
                set->mPrevBlend -= set->mBlendSpeed;
            }
            if (set->mPrevBlend < 0.0f) {
                set->mPrevBlend = 0.0f;
                set->mPrevMotion = 0;
            }
            bool overwrite = fabsf(set->mBlend - 1.0f) < FLT_EPSILON;
            for (int j = 0; j < chunk->mNodeCount; j++) {
                const NodeChunk* node = chunk->mNodes[j];
                int nodeNo = remap != 0 ? remap[node->mNodeNo] : node->mNodeNo.get();
                if (overwrite) {
                    motion->CalcNodeByCrc(&mMotionBuffers[nodeNo], node->mNameCrc, mNodeLastFrames[nodeNo].mLastFrames,
                                          set->mFrame);
                } else {
                    buffer.mFlags = 0;
                    if (motion->CalcNodeByCrc(&buffer, node->mNameCrc, mNodeLastFrames[nodeNo].mLastFrames,
                                              set->mFrame)) {
                        CompleteMotionBuffer(&mMotionBuffers[nodeNo], node);
                        CompleteMotionBuffer(&buffer, node);
                        if (set->mPrevMotion != 0 && set->mPrevBlend > 0.0f) {
                            prevBuffer.mFlags = 0;
                            if (set->mPrevMotion->CalcNodeByCrc(&prevBuffer, node->mNameCrc,
                                                                mNodeLastFrames[nodeNo].mLastFrames, set->mPrevFrame)) {
                                CompleteMotionBuffer(&prevBuffer, node);
                                BlendMotionBuffer(&mMotionBuffers[nodeNo], 1, &mMotionBuffers[nodeNo], &prevBuffer,
                                                  set->mPrevBlend);
                            }
                        }
                        BlendMotionBuffer(&mMotionBuffers[nodeNo], 1, &mMotionBuffers[nodeNo], &buffer, set->mBlend);
                    }
                }
            }
            if (step) {
                set->mFrame += set->mSpeed * frameStep;
            }
            if (set->mLoop && set->mFrame >= motion->GetLastFrame()) {
                set->mFrame -= motion->GetLastFrame();
            }
        } else if (set->mPrevMotion != 0) {
            if (step) {
                set->mPrevBlend -= set->mBlendSpeed;
            }
            if (set->mPrevBlend < 0.0f) {
                set->mPrevBlend = 0.0f;
                set->mPrevMotion = 0;
                continue;
            }
            for (int j = 0; j < chunk->mNodeCount; j++) {
                const NodeChunk* node = chunk->mNodes[j];
                int nodeNo = remap != 0 ? remap[node->mNodeNo] : node->mNodeNo.get();
                buffer.mFlags = 0;
                if (set->mPrevMotion->CalcNodeByCrc(&buffer, node->mNameCrc, mNodeLastFrames[nodeNo].mLastFrames,
                                                    set->mPrevFrame)) {
                    CompleteMotionBuffer(&mMotionBuffers[nodeNo], node);
                    CompleteMotionBuffer(&buffer, node);
                    BlendMotionBuffer(&mMotionBuffers[nodeNo], 1, &mMotionBuffers[nodeNo], &buffer, set->mPrevBlend);
                }
            }
        }
        if (i == 4 && mMotionBufferCallback) {
            mMotionBufferCallback(mMotionBuffers.GetData(), GetNodeNum());
        }
    }
}

void Model::SetHipsScale(const char* nodeName, float scale, const char* motionName) {
    mHipsNodeNo = GetNodeNoByName(nodeName, 0);
    mHipsScale = scale;
    mHipsMotionName = motionName;
}

}  // namespace atn
