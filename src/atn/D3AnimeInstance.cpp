#include "atn/D3AnimeInstance.h"

#include "MemoryTag.h"
#include "atn/DrawHelper.h"
#include "atn/GraphicsDevice.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"
#include "atn/Sphere.h"

#include <float.h>
#include <math.h>
#include <string.h>

namespace atn {

D3AnimeInstance* D3AnimeInstance::SetTask(Task* parent, const char* name, int start) {
    if (parent != 0) {
        return new (MEMORY_TAG_8, "", "", 0) D3AnimeInstance(parent, name, start);
    }
    return 0;
}

D3AnimeInstance::D3AnimeInstance(Task* parent, const char* name, int start)
    : Task(parent), mModel(0), mTrans(0.0f, -10000.0f, 0.0f), mScale(1.0f, 1.0f, 1.0f) {
    mAnimeFlags.bits.mState = D3AnimeFlags::STATE_NONE;
    mAnimeFlags.bits.mVisible = 1;
    mAnimeFlags.bits.mIsCentered = 0;
    mAnimeFlags.bits.mFlag10 = 1;
    memset(mName, 0, sizeof(mName));
    mRotMtx.SetIdentity();
    mMtx.SetIdentity();
    strcpy(mName, name);
    if (start != 0) {
        Start(0);
    }
}

D3AnimeInstance::~D3AnimeInstance() {
}

int D3AnimeInstance::CheckState() {
    if (mAnimeFlags.bits.mState == D3AnimeFlags::STATE_LOADING && mModel != 0) {
        if (mModel->IsQueriedTask()) {
            mModel->SetTaskPause(0);
            mModel->FreezeTask();
            mAnimeFlags.bits.mState = D3AnimeFlags::STATE_READY;
            return 0;
        }
        return 1;
    }
    return 0;
}

int D3AnimeInstance::Start(int) {
    mAnimeFlags.bits.mState = D3AnimeFlags::STATE_LOADING;
    mModel = D2A_TaskInstanceBase<32, 8>::SetTask(this, mName);
    mModel->mVisible = 0;
    mModel->SetTaskPause(1);
    return 1;
}

D2A_TaskInstanceBase<32, 8>* D3AnimeInstance::GetModel() {
    if (mAnimeFlags.bits.mState == D3AnimeFlags::STATE_LOADING) {
        return 0;
    }
    return mModel;
}

bool D3AnimeInstance::Query() {
    return !CheckState();
}

void D3AnimeInstance::Execute() {
    if (CheckState()) {
        return;
    }
}

void D3AnimeInstance::Draw() {
    if (CheckState()) {
        return;
    }

    mMtx = mRotMtx;
    mMtx.SetTranslation(mTrans);
    mMtx.Scale(mScale);

    if (mModel != 0) {
        mModel->AdvanceTimer();
    }

    if (mAnimeFlags.bits.mVisible == 0) {
        return;
    }

    const Frustum& frustum = RenderManager::instance_->GetCamera().GetFrustum();
    Vector3 offset(300.0f, 300.0f, 0.0f);
    Vector3 center = mTrans + offset;
    Sphere sphere;
    sphere.mCenter = center;
    sphere.mRadius = (float)sqrt(180000.0);
    bool outside = frustum.IsInside(sphere) == 0;
    if (!outside) {
        DrawLayout();
    }
}

void D3AnimeInstance::SetMatrix(const Matrix3x4& matrix) {
    mScale = GetScale(matrix);
    mTrans = GetTranslation(matrix);
    mRotMtx = matrix;
    mRotMtx.ClearTranslation();

    Vector3 invScale;
    invScale.x = fabsf(mScale.x) < FLT_EPSILON ? 0.0f : 1.0f / mScale.x;
    invScale.y = fabsf(mScale.y) < FLT_EPSILON ? 0.0f : 1.0f / mScale.y;
    invScale.z = fabsf(mScale.z) < FLT_EPSILON ? 0.0f : 1.0f / mScale.z;
    mRotMtx.Scale(invScale);
}

void D3AnimeInstance::CalcMatrix() {
    mMtx = mRotMtx;
    mMtx.SetTranslation(mTrans);
    mMtx.Scale(mScale);
}

void D3AnimeInstance::DrawLayout() {
    float width = (float)GraphicsDevice::Order()->GetWidth();
    float height = (float)GraphicsDevice::Order()->GetHeight();

    Matrix3x4 savedView = DrawHelper::GetInstance()->mViewMtx;
    Matrix3x4 viewMtx = RenderManager::Order()->GetCamera().mViewMtx;
    DrawHelper::GetInstance()->mViewMtx = viewMtx;

    int savedLayer = DrawHelper::GetInstance()->mLayer;
    Matrix3x4 savedMatrix = DrawHelper::GetInstance()->mMatrix;

    Matrix3x4 mat;
    if (mAnimeFlags.bits.mIsCentered != 0) {
        mat = ScaleMatrix(1.0f, -1.0f, 1.0f);
        mat.Translate(0.5f * -width, 0.5f * -height, -0.001f);
    } else {
        mat = ScaleMatrix(1.0f, -1.0f, 1.0f);
    }
    mat.PreMultiply(mMtx);

    if (mAnimeFlags.bits.mIsCentered != 0) {
        mat = ScaleMatrix(1.0f, -1.0f, 1.0f);
        mat.Translate(0.5f * -width, 0.5f * -height, 0.0f);
    } else {
        mat = ScaleMatrix(1.0f, -1.0f, 1.0f);
    }
    mat.PreMultiply(mMtx);

    Vector3 verts[4];
    verts[0] = Vector3(0.0f, 0.0f, 0.0f) * mat;
    verts[1] = Vector3(1.0f, 0.0f, 0.0f) * mat;
    verts[2] = Vector3(0.0f, 1.0f, 0.0f) * mat;
    verts[3] = Vector3(1.0f, 1.0f, 0.0f) * mat;

    DrawHelper::GetInstance()->mLayer = RenderManager::LAYER_3D_DEBUG;
    DrawHelper::GetInstance()->mMatrix = mat;

    if (mModel != 0) {
        mModel->DrawTask();
    }

    DrawHelper::GetInstance()->mLayer = savedLayer;
    DrawHelper::GetInstance()->mMatrix = savedMatrix;
    DrawHelper::GetInstance()->mViewMtx = savedView;
}

} // namespace atn
