#include "atn/ModelInstance.h"

#include <float.h>
#include <math.h>
#include <revolution/MTX.h>

#include "atn/MatrixUtil.h"
#include "atn/PictureMotion.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/Scene.h"
#include "tns/draw_distance.hpp"

atn::Matrix3x4* gSavedNodeMtx;  // 0x8087EF40: 256 matrices, shared by all instances

namespace atn {

ModelInstance::ModelInstance(ModelInstanceEntry* entry)
    : mEntry(entry) {
    mMtx.SetIdentity();
    mLodNo = 0;
    mScene = 0;
    mAttributes = 0;
    mLightMapScale = 1.0f;
    mLightMapOffset.x = 0.0f;
    mLightMapOffset.y = 0.0f;
    mLightMap = 0;
    mNodeMtx = 0;
    if (gSavedNodeMtx == 0) {
        gSavedNodeMtx = new (MEMORY_TAG_6, "", "", 0) Matrix3x4[256];
    }
    mFlag.mAll = 0;
    mEntry->AddRef();
}

ModelInstance::~ModelInstance() {
    mEntry->Release();
}

void ModelInstance::AddRender(int drawFlag) {
    const Sphere& sphere = mSphere;
    PushScene(mEntry->mModel);
    mEntry->mModel.mAttributes &= (ModelBase::ATTRIBUTE_TRANSPARENT | ModelBase::ATTRIBUTE_OPAQUE |
                                   ModelBase::ATTRIBUTE_USE_FRAME_BUFFER | ModelBase::ATTRIBUTE_USE_REFLECTION);
    mEntry->mModel.SetAttribute(mAttributes);

    mFlag.mInView = 1;
    if (!RenderManager::instance_->GetDrawCamera().GetFrustum().IsInside(sphere) &&
        !RenderManager::instance_->IsInOtherView(sphere) && !PictureMotion::WasInView(sphere)) {
        mFlag.mInView = 0;
    }
    mFlag.mIsInAnyView = mFlag.mInView;

    mFlag.mReflectionInView = 0;
    Sphere reflected;
    {
        ModelInstanceEntry* entry = mEntry;
        if (entry->mModel.IsReflected() && entry->mModel.TestAttribute(ModelBase::ATTRIBUTE_REFLECT)) {
            reflected.mCenter = sphere.mCenter * entry->mModel.GetScene()->mReflectMatrix;
            reflected.mRadius = sphere.mRadius;
            if (RenderManager::instance_->GetDrawCamera().GetFrustum().IsInside(reflected) ||
                RenderManager::instance_->IsInOtherView(reflected)) {
                mFlag.mReflectionInView = 1;
            }
        }
    }

    mFlag.mIsOccluder = 0;
    if (mFlag.mInView == 0 && mFlag.mReflectionInView == 0) {
        return;
    }

    RenderManager::instance_->AddRender(this, RenderManager::LAYER_PRERENDER, 0.0f);
    if (mEntry->mModel.TestAttribute(ModelBase::ATTRIBUTE_SHADOW_CASTER) && mFlag.mInView != 0) {
        RenderManager::instance_->AddRender(this, RenderManager::LAYER_SHADOW, mEntry->mModel.mPriority);
    }

    {
        ModelBase& model = mEntry->mModel;
        if (model.IsReflected()) {
            if ((model.GetAttributes() & ModelBase::ATTRIBUTE_REFLECT) == ModelBase::ATTRIBUTE_REFLECT) {
                if (mFlag.mReflectionInView != 0) {
                    const Plane2& plane = model.GetScene()->mReflectPlane;
                    if (plane.mNormal.Dot(reflected.mCenter) + plane.mDistance < reflected.mRadius) {
                        RenderManager::instance_->AddRender(this, RenderManager::LAYER_REFLECT,
                                                            mEntry->mModel.mPriority);
                    }
                }
            } else if (mFlag.mInView != 0) {
                RenderManager::instance_->AddRender(this, RenderManager::LAYER_REFLECT, model.mPriority);
            }
        }
    }

    if (mFlag.mInView != 0) {
        if (mEntry->mModel.TestAttribute(ModelBase::ATTRIBUTE_TRANSPARENT)) {
            RenderManager::instance_->AddRender(this, RenderManager::LAYER_3D_ALPHA, mEntry->mModel.mPriority);
        }
        if (mEntry->mModel.TestAttribute(ModelBase::ATTRIBUTE_OPAQUE)) {
            RenderManager::instance_->AddRender(this, RenderManager::LAYER_3D_OBJECT, mEntry->mModel.mPriority);
        }
    }

    if (mEntry->mModel.TestAttribute(ModelBase::ATTRIBUTE_USE_FRAME_BUFFER)) {
        RenderManager::instance_->AddRender(this, RenderManager::LAYER_POST_3D, mEntry->mModel.mPriority);
    }

    if (mEntry->mModel.TestAttribute(ModelBase::ATTRIBUTE_USE_REFLECTION)) {
        RenderManager::instance_->mReflectionEnabled = 1;
    }

    if (mFlag.mIsOccluder != 0) {
        RenderManager::instance_->AddRender(this, RenderManager::LAYER_OCCLUSION_CPU, 0.0f);
    }
}

void ModelInstance::UpdateLod() {
    if (mEntry->mModel.mLodNum > 1) {
        float distance = sqrtf(RenderManager::instance_->GetViewSquareDistance(mSphere.mCenter)) - mSphere.mRadius;
        distance = MAX(0.0f, distance);
        for (mLodNo = mEntry->mModel.mLodNum - 1; mLodNo != 0; mLodNo--) {
            float lodDistance = mEntry->mModel.mLod[mLodNo].mDistance;
            if (fabsf(lodDistance) < FLT_EPSILON) {
                lodDistance = RenderConfig::instance_->mLodDistance[mLodNo - 1];
            }
            if (tns::draw_distance::scaleLodDistance(lodDistance) <= distance) {
                break;
            }
        }
    }
}

inline void ModelInstance::BeginRender(ModelBase* pModel) {
    if (pModel->mLoadStep == 8) {
        pModel->SetAttribute(mAttributes);
        pModel->GetPose().mMtx = mMtx;
        pModel->mSwapParamPack = ModelBase::SwapParamPack(&OnBeginSwap, &OnEndSwap, this, pModel);
        int lodNo = mLodNo;
        pModel->GetPose().mLodNo = lodNo;
        if (lodNo >= pModel->mLodNum) {
            pModel->GetPose().mLodNo = pModel->mLodNum - 1;
        }
        if (pModel == &mEntry->mModel) {
            PushScene(*pModel);
        }
    }
}

inline void ModelInstance::EndRender(ModelBase* pModel) {
    ModelBase::SwapParamPack empty;
    pModel->mSwapParamPack = empty;
    if (pModel == &mEntry->mModel) {
        pModel->mScene = mPrevScene;
    }
    pModel->ClearAttribute((ModelBase::ATTRIBUTE_FLAG)mAttributes);
}

inline void ModelInstance::RenderModel(ModelBase* pModel, RenderManager* render) {
    BeginRender(pModel);
    pModel->Render(render);
    EndRender(pModel);
}

void ModelInstance::Render(RenderManager* render) {
    ModelBase* pModel = &mEntry->mModel;
    switch (render->GetLayerNo()) {
    case RenderManager::LAYER_OCCLUSION_CPU:
        if (mFlag.mIsOccluder == 0) {
            return;
        }
        break;
    case RenderManager::LAYER_REFLECT:
        if (mFlag.mReflectionInView == 0) {
            return;
        }
        break;
    case RenderManager::LAYER_3D_OBJECT:
    case RenderManager::LAYER_3D_ALPHA:
        if (mFlag.mInView == 0) {
            return;
        }
        break;
    default:
        break;
    }

    RenderModel(pModel, render);
}

void ModelInstance::SetMatrix(const Matrix3x4& matrix) {
    Matrix3x4& mtx = mMtx;
    mtx = matrix;
    Vector3 scale = GetScale(mtx);
    float maxScale = MAX(scale.x, MAX(scale.y, scale.z));
    if (!mEntry->IsLoading()) {
        mSphere.mCenter = mEntry->mModel.mBoundCenter;
        mSphere.mRadius = mEntry->mModel.mBoundRadius;
        mSphere.mCenter.Transform(mtx);
        mSphere.mRadius *= maxScale * GetModel()->GetBoundScale();
        if (mEntry->mModel.GetChunk() != 0) {
            mAABB.mMin = mEntry->mModel.GetChunk()->GetMin();
            mAABB.mMax = mEntry->mModel.GetChunk()->GetMax();
            mAABB = mAABB.GetTransformed(mtx);
            mAABB = mAABB.GetScaled(GetModel()->GetBoundScale());
        }
    }
}

void ModelInstance::OnBeginSwap(ModelInstance* pInstance, ModelBase* pModel) {
    pInstance->SwapNodeMatrices(pModel);
}

// Inlined in ModelInstance::OnEndSwap (register use), like ModelInstance::OnBeginSwap calls
// ModelInstance::SwapNodeMatrices. The name is descriptive.
inline void ModelInstance::RestoreNodeMatrices(ModelBase* pModel) {
    Matrix3x4* nodeMtx = pModel->GetPose().mNodeMtx.GetData();
    for (int i = 0; i < pModel->GetPose().mNodeMtx.size(); i++) {
        nodeMtx[i] = gSavedNodeMtx[i];
    }
}

void ModelInstance::OnEndSwap(ModelInstance* pInstance, ModelBase* pModel) {
    pInstance->RestoreNodeMatrices(pModel);
}

void ModelInstance::SwapNodeMatrices(ModelBase* pModel) {
    Matrix3x4 mtx = mMtx;
    if ((mAttributes & ModelBase::ATTRIBUTE_REFLECT) == ModelBase::ATTRIBUTE_REFLECT &&
        RenderManager::instance_->GetLayerNo() == RenderManager::LAYER_REFLECT) {
        mtx = RenderManager::instance_->GetScene()->mReflectMatrix * mtx;
    }
    Matrix3x4* nodeMtx = &pModel->GetPose().mNodeMtx[0];
    for (int i = 0; i < pModel->GetPose().mNodeMtx.size(); i++) {
        gSavedNodeMtx[i] = nodeMtx[i];
        nodeMtx[i] = mNodeMtx != 0 ? mNodeMtx[i] : mtx * nodeMtx[i];
    }
    pModel->CalcDrawMatrices(RenderManager::instance_->GetCamera().mViewMtx,
                             pModel->mLod[pModel->GetPose().mLodNo].mNodeRemap.GetData());
    if (pModel == &mEntry->mModel && mLightMap != 0) {
        pModel->SetProjectedTexture(mLightMap, mLightMapOffset, mLightMapScale);
    }
}

int ModelInstance::IsShadowVisible(const Matrix3x4* matrix, const Vector3* position, const Frustum* frustum,
                                   AABB* box) {
    return 1;
}

void ModelInstance::VFunc05() {}

void ModelInstance::Prerender(RenderManager* render) {
    if (mEntry->mModel.mLoadStep == 8) {
        mFlag.mInView = mFlag.mIsInAnyView;
        if (mFlag.mInView != 0) {
            if (atn::RenderConfig::instance_->mOcclusionEnabled != 0) {
                mFlag.mInView = render->IsBoxVisible(mAABB) & 1;
            }
        }
    }
}

int ModelInstance::GetRenderType() {
    return 1;
}

}  // namespace atn
