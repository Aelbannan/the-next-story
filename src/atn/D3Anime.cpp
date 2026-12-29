#include "atn/D3Anime.h"

#include "MemoryTag.h"
#include "atn/DrawHelper.h"
#include "atn/GraphicsDevice.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"
#include "atn/Sphere.h"

#include <math.h>
#include <string.h>

namespace atn {

D3Anime* D3Anime::SetTask(Task* parent, const char* name, int start) {
    if (parent != 0) {
        return new (MEMORY_TAG_8, "", "", 0) D3Anime(parent, name, start);
    }
    return 0;
}

D3Anime::D3Anime(Task* parent, const char* name, int start)
    : Task(parent), mModel(0), mTrans(0.0f, -10000.0f, 0.0f), mScale(1.0f, 1.0f, 1.0f) {
    mAnimeFlags.bits.mState = D3AnimeFlags::STATE_NONE;
    mAnimeFlags.bits.mVisible = 1;
    mAnimeFlags.bits.mIsCentered = 0;
    mAnimeFlags.bits.mFlag10 = 1;
    mAnimeFlags.bits.mDrawEnabled = 1;
    memset(mName, 0, sizeof(mName));
    mRotMtx.SetIdentity();
    mMtx.SetIdentity();
    strcpy(mName, name);
    if (start != 0) {
        Start(0);
    }
}

D3Anime::~D3Anime() {
}

int D3Anime::CheckState() {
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

int D3Anime::Start(int noWait) {
    mAnimeFlags.bits.mState = D3AnimeFlags::STATE_LOADING;
    mModel = D2A_Task::SetTask(this, mName, noWait);
    mModel->mVisible = 0;
    mModel->SetTaskPause(1);
    return 1;
}

D2A_Task* D3Anime::GetModel() {
    if (mAnimeFlags.bits.mState == D3AnimeFlags::STATE_LOADING) {
        return 0;
    }
    return mModel;
}

bool D3Anime::Query() {
    return !CheckState();
}

void D3Anime::Execute() {
    if (CheckState()) {
        return;
    }
}

// Is the picture outside the view of the camera. The name is descriptive; the locals of the test stand one inline
// level deep in the game.
static inline bool IsOutside(const Frustum& frustum, const Vector3& position) {
    Vector3 offset(300.0f, 300.0f, 0.0f);
    Vector3 center = position + offset;
    Sphere sphere;
    sphere.mCenter = center;
    sphere.mRadius = sqrt(300.0f * 300.0f + 300.0f * 300.0f);
    return !frustum.IsInside(sphere);
}

void D3Anime::Draw() {
    if (mAnimeFlags.bits.mDrawEnabled == 0) {
        return;
    }
    if (CheckState()) {
        return;
    }

    Matrix3x4& matrix = mMtx;
    matrix = mRotMtx;
    matrix.SetTranslation(mTrans);
    matrix = matrix * ScaleMatrix(mScale);

    if (mModel != 0) {
        mModel->AdvanceTimer();
    }

    if (mAnimeFlags.bits.mVisible == 0) {
        return;
    }

    if (!IsOutside(RenderManager::instance_->GetCamera().GetFrustum(), mTrans)) {
        DrawLayout();
    }
}

void D3Anime::DrawLayout() {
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
        mModel->DrawLayout(1);
    }

    DrawHelper::GetInstance()->mLayer = savedLayer;
    DrawHelper::GetInstance()->mMatrix = savedMatrix;
    DrawHelper::GetInstance()->mViewMtx = savedView;
}

} // namespace atn
