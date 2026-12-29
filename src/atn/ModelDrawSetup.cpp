// The rest of the class ModelDraw. It is a file of its own: its constants begin at 0x80880C70, 8-byte aligned behind
// four bytes of padding, and 15.0f there follows no constant of ModelDraw.cpp. The name of the file is descriptive.
#include "atn/ModelDraw.h"

#include "atn/LightList.h"
#include "atn/MatrixUtil.h"
#include "atn/ModelChunk.h"
#include "atn/ModelMaterialSet.h"
#include "atn/NodeChunk.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/Scene.h"

namespace atn {

ModelDraw::ModelDraw(const LH_Model* model, const Matrix3x4* matrix, const Matrix3x4* drawMtx, const Matrix3x4* nodeMtx,
                     const Color* color, const ModelMaterialSet* materialSet, const SimpleArray<int>* materialNo,
                     Sphere sphere, const int* remap, unsigned int attributes, Scene* scene,
                     const TextureProjectEffect* projection, ModelBase::SwapParamPack swapParamPack)
    : mMode(-1), mAttributes(attributes), mModel(model), mMtx(matrix), mDrawMtx(drawMtx), mNodeMtx(nodeMtx),
      mColor(color), mMaterialSet(materialSet), mMaterialNo(materialNo), mUnk28(0), mSphere(sphere), mRemap(remap),
      mNodeVisible(0), mOnlyOpNodes(0), mMaterialVisible(0), mMeshNodes(0), mMeshNodeNum(0), mIsShadowLod(0),
      mLightCoverage(0), mScene(scene), mSwapParamPack(swapParamPack), mProjection(projection) {
    mChunk = mModel->GetChunk();
    Vector3 scale = GetScale(*mMtx);
    mMaxScale = MAX(scale.x, MAX(scale.y, scale.z));
    if (mSphere.mRadius < 15.0f || TestAttribute(ModelBase::ATTRIBUTE_SHADOW_CASTER)) {
        mUnk28 = 1;
    }
    mLights = LightList::instance_->FindNearLights(mSphere.mCenter, mSphere.mRadius, mScene);
}

void ModelDraw::DrawNodes(const NodeChunk* node) {
    int hasShadow = 1;
    if ((TestAttribute(ModelBase::ATTRIBUTE_SHADOW_RECEIVER) && RenderConfig::instance_->GetShadowParams().mEnabled) ||
        RenderConfig::instance_->mSelfShadow) {
        // Outside of the frustum of the shadow.
        if (RenderConfig::instance_->mCullShadowShaders &&
            !RenderManager::instance_->mShadowCamera.GetFrustum().IsInside(mSphere)) {
            hasShadow = 0;
        }
    }
    for (int i = 0; i < mMeshNodeNum; i++) {
        const NodeChunk* child = mChunk->mNodes[mMeshNodes[i]];
        int nodeNo = mRemap != 0 ? mRemap[child->mNodeNo] : child->mNodeNo.get();
        if (!mNodeVisible[nodeNo]) {
            continue;
        }
        if (mOnlyOpNodes && !(child->mName[0] == 'o' && child->mName[1] == 'p' && child->mName[2] == '_')) {
            continue;
        }
        for (int j = 0; j < child->mMeshNum; j++) {
            DrawMesh(child, &child->mDisplayLists[j], hasShadow);
        }
    }
}

}  // namespace atn
