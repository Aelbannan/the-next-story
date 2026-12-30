#include "atn/LayerShadow.h"

#include "atn/Color.h"
#include "atn/DrawHelper.h"
#include "atn/GraphicsDevice.h"
#include "atn/IRender.h"
#include "atn/MatrixUtil.h"
#include "atn/PostFxManager.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/Scene.h"
#include "tns/frame_rate.hpp"
#include "atn/TextureMatrix.h"

#include <math.h>
#include <revolution/GX.h>
#include <revolution/MTX.h>
#include <string.h>
#include <types.h>

namespace atn {

LayerShadow::LayerShadow() : Layer3D("Shadow", -1, -1, 1) {}

// The names of these four are descriptive.
static inline int GetRest(int value, float grid) {
    return value % (int)grid;
}

// Distance to the next multiple of the grid.
static inline int GetPadding(int value, float grid) {
    return value % (int)grid != 0 ? (int)grid - value % (int)grid : 0;
}

static inline int RoundDown(int value, float grid) {
    if (value < 0) {
        return value - GetPadding(-value, grid);
    }
    return value - GetRest(value, grid);
}

static inline int RoundUp(int value, float grid) {
    if (value < 0) {
        return value + GetRest(-value, grid);
    }
    return value + GetPadding(value, grid);
}

AABB LayerShadow::AlignToGrid(const AABB& box, float grid) const {
    // BUG: rounded up, so the lower corner can move inwards.
    int minX = ceilf(box.mMin.x);
    int minY = ceilf(box.mMin.y);
    int minZ = ceilf(box.mMin.z);
    int maxX = ceilf(box.mMax.x);
    int maxY = ceilf(box.mMax.y);
    int maxZ = ceilf(box.mMax.z);
    minX = RoundDown(minX, grid);
    minY = RoundDown(minY, grid);
    minZ = RoundDown(minZ, grid);
    maxX = RoundUp(maxX, grid);
    maxY = RoundUp(maxY, grid);
    maxZ = RoundUp(maxZ, grid);
    AABB result;
    result.mMin.Set(minX, minY, minZ);
    result.mMax.Set(maxX, maxY, maxZ);
    return result;
}

Camera LayerShadow::CalcShadowCamera(const AABB& box, const Vector3& direction) const {
    Vector3 center = (box.mMax + box.mMin) / 2.0f;
    float distance = 0.0f;
    box.HitRay(&distance, center, direction);

    Camera camera(RenderManager::Order()->GetCamera());
    camera.SetProjection(Camera::CAM_PROJECTION_ORTHO);
    Vector3 position = center + (2.0f * distance) * direction;
    Vector3 target = center;
    Vector3 up(0.0f, 1.0f, 0.0f);
    if (fabsf(direction.Dot(Vector3(0.0f, 1.0f, 0.0f))) > 0.99f) {
        up = Vector3(0.0f, 0.0f, 1.0f);
        if (fabsf(direction.Dot(Vector3(0.0f, 0.0f, 1.0f))) > 0.99f) {
            up = Vector3(1.0f, 0.0f, 0.0f);
        }
    }
    camera.SetUpVector(up);
    camera.SetPosition(position);
    camera.SetTarget(target);

    Matrix3x4 view;
    C_MTXLookAt(view.m, (const Vec*)&position, (const Vec*)&up, (const Vec*)&target);
    AABB viewBox = box.GetTransformed(view);
    camera.SetTop(viewBox.mMax.y);
    camera.SetBottom(viewBox.mMin.y);
    camera.SetLeft(viewBox.mMin.x);
    camera.SetRight(viewBox.mMax.x);
    float move = -viewBox.mMax.z;
    Vector3 movedPosition = position + camera.GetDirection() * move;
    camera.SetPosition(movedPosition);
    float nearClip = 0.0f;
    camera.SetNearClip(nearClip);
    camera.SetFarClip(nearClip + (viewBox.mMax.z - viewBox.mMin.z));
    camera.CalcMatrix();
    return camera;
}

void LayerShadow::Prepare(RenderCommand* list) {
    if (list == 0) {
        RenderManager::Order()->AddRender(0, RenderManager::LAYER_SHADOW, 0.0f);
    }
    mCamera = RenderManager::Order()->GetCamera();

    Vector3 direction = -RenderConfig::instance_->GetShadowParams().mDirection;
    Scene* scene = RenderManager::Order()->FindCameraScene();
    if (scene->mHasShadow != 0) {
        direction = -scene->GetShadow().mDirection;
    }
    if (direction.IsZero()) {
        // BUG: without the minus sign of the other two, the light comes from below.
        direction = Vector3(1.0f, -1.0f, 1.0f).GetNormalize();
    }
    direction.Normalize();

    AABB bounds;
    bounds.mMin = Vector3(1e16f, 1e16f, 1e16f);
    bounds.mMax = Vector3(-1e16f, -1e16f, -1e16f);
    Frustum frustum = mCamera.GetFrustum();
    Matrix3x4 view = mCamera.mViewMtx;
    Vector3 position = mCamera.GetPosition();
    for (RenderCommand* command = list; command != 0; command = command->mNext) {
        AABB box;
        box.mMin = Vector3(1e16f, 1e16f, 1e16f);
        box.mMax = Vector3(-1e16f, -1e16f, -1e16f);
        if (command->mRender != 0 && command->mRender->IsShadowVisible(&view, &position, &frustum, &box) != 0) {
            if (RenderConfig::instance_->mShadowDebug != 0) {
                box.DrawEdges(0xFF0000FF);
            }
            bounds = bounds.GetUnion(box);
        } else {
            command->mRender = 0;
        }
    }

    const AABB lastBounds = mBounds;
    AABB frustumBounds = frustum.mBounds;
    if (RenderConfig::instance_->mGenerateFrustum != 0) {
        if (RenderConfig::instance_->mCasterAabb != 0) {
            if (bounds.GetVolume() > 1.0f) {
                mBounds = bounds;
            } else {
                mBounds = frustumBounds;
            }
        } else {
            mBounds.mMin = Vector3(RenderConfig::Order()->GetMinX(), RenderConfig::Order()->GetMinY(),
                                   RenderConfig::Order()->GetMinZ());
            mBounds.mMax = Vector3(RenderConfig::Order()->GetMaxX(), RenderConfig::Order()->GetMaxY(),
                                   RenderConfig::Order()->GetMaxZ());
        }
    }
    if (RenderConfig::instance_->mShadowClamp != 0) {
        mBounds = AlignToGrid(mBounds, (int)RenderConfig::instance_->mClamp);
    }
    float margin = RenderConfig::instance_->mAabbBias;
    Vector3 margins(margin, margin, margin);
    mBounds.mMin -= margins;
    mBounds.mMax += margins;
    mShadowCamera = CalcShadowCamera(mBounds, direction);
    RenderManager::Order()->SetShadowCamera(mShadowCamera);
    if (tns::frame_rate::isBetween()) {
        mBounds = lastBounds;  // without mGenerateFrustum they grow each time
    }

    if (RenderConfig::instance_->mShadowDebug != 0) {
        mBounds.DrawEdges(0xFFFFFF00);
        DrawHelper::instance_->DrawLine(mShadowCamera.GetPosition(), mShadowCamera.GetTarget(), 0.0f, 0xFFFF0000);
        DrawHelper::instance_->DrawArrow(
            mShadowCamera.GetPosition(),
            mShadowCamera.GetPosition() + (mShadowCamera.GetTarget() - mShadowCamera.GetPosition()) * 0.25f, 0.0f, 2.0f,
            0xFFFF0000);

        // The edges of the volume that the camera sees. farScale is the size of the far plane in relation to the near
        // one, like in Frustum::Set.
        float top = mShadowCamera.mTop;
        float bottom = mShadowCamera.mBottom;
        float left = mShadowCamera.mLeft;
        float right = mShadowCamera.mRight;
        float farClip = mShadowCamera.GetFarClip();
        float nearClip = mShadowCamera.GetNearClip();
        float farScale = 1.0f;
        Vector3 corners[8];
        corners[0].x = left;
        corners[0].y = top;
        corners[0].z = -nearClip;
        corners[1].x = right;
        corners[1].y = top;
        corners[1].z = -nearClip;
        corners[2].x = right;
        corners[2].y = bottom;
        corners[2].z = -nearClip;
        corners[3].x = left;
        corners[3].y = bottom;
        corners[3].z = -nearClip;
        corners[4].x = farScale * left;
        corners[4].y = farScale * top;
        corners[4].z = -farClip;
        corners[5].x = farScale * right;
        corners[5].y = farScale * top;
        corners[5].z = -farClip;
        corners[6].x = farScale * right;
        corners[6].y = farScale * bottom;
        corners[6].z = -farClip;
        corners[7].x = farScale * left;
        corners[7].y = farScale * bottom;
        corners[7].z = -farClip;
        for (int i = 0; i < 8; i++) {
            corners[i].Transform(mShadowCamera.GetInverseViewMtx());
        }
        DrawHelper::instance_->DrawLine(corners[0], corners[1], 0.0f, 0xFF00FF00);
        DrawHelper::instance_->DrawLine(corners[1], corners[2], 0.0f, 0xFF00FF00);
        DrawHelper::instance_->DrawLine(corners[2], corners[3], 0.0f, 0xFF00FF00);
        DrawHelper::instance_->DrawLine(corners[3], corners[0], 0.0f, 0xFF00FF00);
        DrawHelper::instance_->DrawLine(corners[4], corners[5], 0.0f, 0xFF00FF00);
        DrawHelper::instance_->DrawLine(corners[5], corners[6], 0.0f, 0xFF00FF00);
        DrawHelper::instance_->DrawLine(corners[6], corners[7], 0.0f, 0xFF00FF00);
        DrawHelper::instance_->DrawLine(corners[7], corners[4], 0.0f, 0xFF00FF00);
        DrawHelper::instance_->DrawLine(corners[0], corners[4], 0.0f, 0xFF00FF00);
        DrawHelper::instance_->DrawLine(corners[1], corners[5], 0.0f, 0xFF00FF00);
        DrawHelper::instance_->DrawLine(corners[2], corners[6], 0.0f, 0xFF00FF00);
        DrawHelper::instance_->DrawLine(corners[3], corners[7], 0.0f, 0xFF00FF00);
    }
}

void LayerShadow::Begin() {
    int width = RenderConfig::Order()->GetMapWidth();
    int height = RenderConfig::Order()->GetMapHeight();
    gIsDepthOnly = 1;
    mShadowBuffer = PostFxManager::GetInstance()->AllocTextureBuffer(width, height, GX_TF_RGB565);
    GXInitTexObj(&mShadowTexObj, mShadowBuffer, width, height, GX_TF_RGB565, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXInitTexObjLOD(&mShadowTexObj, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    GXInitTexObj(&mDepthTexObj, RenderManager::Order()->mDepthBuffer, width, height, GX_TF_IA8, GX_CLAMP, GX_CLAMP,
                 GX_FALSE);
    GXInitTexObjLOD(&mDepthTexObj, GX_NEAR, GX_NEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    RenderManager::Order()->SetCamera(mShadowCamera);

    GraphicsDevice* device = GraphicsDevice::instance_;
    device->SetDefaultState();
    device->SetRenderState(STATE_TYPE_CULL_BACK, 2);
    device->SetProjectionMatrixOrtho(mShadowCamera.GetProjectionMtx());
    device->SetZMode(1, 2, 1);
    GXSetViewport(0.0f, 0.0f, RenderConfig::Order()->GetMapWidth(), RenderConfig::Order()->GetMapHeight(), 0.0f, 1.0f);

    GXColor clearColor = Color(GraphicsDevice::instance_->mClearColor);
    GXSetCopyClear(Color(0.0f, 0.0f, 0.0f, 1.0f), 0xFFFFFF);
    GXSetTexCopySrc(0, 0, width, height);
    GXSetTexCopyDst((u16)width / 2, (u16)height / 2, GX_TF_RGB565, GX_TRUE);
    GXCopyTex(mShadowBuffer, GX_TRUE);
    GXSetCopyClear(clearColor, 0xFFFFFF);
}


// From view space to the depth, 0 to 1 in s and 0 to 256 in t. The name is descriptive.
static inline Matrix3x4 MakeDepthMatrix(float nearClip, float farClip) {
    float scale = 256.0f;
    float range = farClip - nearClip;
    Matrix3x4 matrix;
    memset(&matrix, 0, sizeof(matrix));
    matrix.m[0][2] = -1.0f / range;
    matrix.m[0][3] = -nearClip / range;
    matrix.m[1][2] = matrix.m[0][2] * scale;
    matrix.m[1][3] = matrix.m[0][3] * scale;
    matrix.m[2][3] = 1.0f;
    return matrix;
}

void LayerShadow::End() {
    int noDepth = RenderConfig::instance_->mNoDepth;
    int width = RenderConfig::Order()->GetMapWidth();
    int height = RenderConfig::Order()->GetMapHeight();
    if (noDepth == 0) {
        unsigned char* buffer = RenderManager::Order()->mDepthBuffer;
        GXSetTexCopySrc(0, 0, width, height);
        GXSetTexCopyDst(width, height, GX_TF_Z16, GX_FALSE);
        GXCopyTex(buffer, GX_FALSE);
        GXInitTexObj(&mDepthTexObj, buffer, width, height, GX_TF_IA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    }
    GXSetTexCopySrc(0, 0, width, height);
    GXSetTexCopyDst((u16)width / 2, (u16)height / 2, GX_TF_RGB565, GX_TRUE);
    GXCopyTex(mShadowBuffer, GX_TRUE);
    GXInitTexObj(&mShadowTexObj, mShadowBuffer, width / 2, height / 2, GX_TF_RGB565, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXPixModeSync();
    gIsDepthOnly = 0;
    GraphicsDevice::instance_->ResetViewport();
    GXSetColorUpdate(GX_TRUE);
    RenderManager::Order()->SetCamera(mCamera);

    if (RenderConfig::instance_->mShadowDebug != 0) {
        int screenWidth = GraphicsDevice::Order()->GetWidth();
        int screenHeight = GraphicsDevice::Order()->GetHeight();
        DrawHelper::instance_->DrawD2((float)(screenWidth - screenWidth / 4) - 16.0f,
                                      (float)(screenHeight - screenHeight / 4) - 32.0f, 0.0f, screenWidth / 4.0f,
                                      screenHeight / 4.0f, 0xFFFFFFFF, &mDepthTexObj, false);
        DrawHelper::instance_->DrawD2(16.0f, (float)(screenHeight - screenHeight / 4) - 32.0f, 0.0f,
                                      screenWidth / 4.0f, screenHeight / 4.0f, 0xFFFFFFFF, &mShadowTexObj, false);
    }

    Matrix3x4 light;
    light.SetIdentity();
    CalcLightOrtho(light, mShadowCamera.GetTop(), mShadowCamera.GetBottom(), mShadowCamera.GetLeft(),
                   mShadowCamera.GetRight(), 0.5f, -0.5f, 0.5f, 0.5f);
    Matrix3x4 depth = MakeDepthMatrix(mShadowCamera.mNearClip, mShadowCamera.GetFarClip());
    mRampMatrix = depth * (mShadowCamera.mViewMtx * mCamera.mInverseViewMtx);
    mDepthMatrix = light * (mShadowCamera.mViewMtx * mCamera.mInverseViewMtx);
}

LayerShadow::~LayerShadow() {}

}  // namespace atn
