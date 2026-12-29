// Texture matrices. The name of the file is descriptive.
#include "atn/TextureMatrix.h"

#include "atn/Camera.h"
#include "atn/Light.h"
#include "atn/Material.h"
#include "atn/MatrixUtil.h"
#include "atn/RenderManager.h"
#include "atn/Scene.h"
#include "atn/Sphere.h"
#include "tns/widescreen.hpp"

#include <math.h>
#include <string.h>

namespace atn {

void CalcTextureMatrix(Matrix3x4& matrix, float scaleX, float scaleY, float sine, float cosine, float transX,
                       float transY) {
    matrix.m[0][0] = scaleX * cosine;
    matrix.m[0][1] = scaleX * sine;
    matrix.m[0][2] = 0.0f;
    matrix.m[0][3] = scaleX * (-0.5f * sine - 0.5f * cosine + 0.5f - transX);
    matrix.m[1][0] = -scaleY * sine;
    matrix.m[1][1] = scaleY * cosine;
    matrix.m[1][2] = 0.0f;
    matrix.m[1][3] = scaleY * (0.5f * sine - 0.5f * cosine - 0.5f + transY) + 1.0f;
    matrix.m[2][0] = 0.0f;
    matrix.m[2][1] = 0.0f;
    matrix.m[2][2] = 1.0f;
    matrix.m[2][3] = 0.0f;
}

void CalcLightPerspective(Matrix3x4& matrix, float angle, float aspect, float scaleS, float scaleT, float transS,
                          float transT) {
    angle = angle * 0.5f;
    angle = angle * ((float)M_PI / 180.0f);
    float cot = 1.0f / tanf(angle);
    memset(&matrix, 0, sizeof(matrix));
    matrix.m[0][0] = cot / aspect * scaleS;
    matrix.m[0][1] = 0.0f;
    matrix.m[0][2] = -transS;
    matrix.m[0][3] = 0.0f;
    matrix.m[1][0] = 0.0f;
    matrix.m[1][1] = cot * scaleT;
    matrix.m[1][2] = -transT;
    matrix.m[1][3] = 0.0f;
    matrix.m[2][0] = 0.0f;
    matrix.m[2][1] = 0.0f;
    matrix.m[2][2] = -1.0f;
    matrix.m[2][3] = 0.0f;
}

void CalcLightOrtho(Matrix3x4& matrix, float top, float bottom, float left, float right, float scaleS, float scaleT,
                    float transS, float transT) {
    memset(&matrix, 0, sizeof(matrix));
    float inverseSize;
    inverseSize = 1.0f / (right - left);
    matrix.m[0][0] = 2.0f * inverseSize * scaleS;
    matrix.m[0][1] = 0.0f;
    matrix.m[0][2] = 0.0f;
    matrix.m[0][3] = -(right + left) * inverseSize * scaleS + transS;
    matrix.m[1][0] = 0.0f;
    inverseSize = 1.0f / (top - bottom);
    matrix.m[1][1] = 2.0f * inverseSize * scaleT;
    matrix.m[1][2] = 0.0f;
    matrix.m[1][3] = -(top + bottom) * inverseSize * scaleT + transT;
    matrix.m[2][0] = 0.0f;
    matrix.m[2][1] = 0.0f;
    matrix.m[2][2] = 0.0f;
    matrix.m[2][3] = 1.0f;
}

Matrix3x4 CalcProjectionMatrix(int kind, int cameraNo, int lightNo, const Sphere* sphere) {
    const Camera& viewCamera = RenderManager::instance_->GetCamera();
    Matrix3x4 result;
    result.SetIdentity();
    switch (kind) {
    case TEX_MATRIX_MAPPING_ENVIRONMENT: {
        Matrix3x4 texture;
        texture.SetIdentity();
        texture.m[0][0] = 0.5f;
        texture.m[0][3] = 0.5f;
        texture.m[1][1] = -0.5f;
        texture.m[1][3] = 0.5f;
        texture.m[2][2] = 0.0f;
        texture.m[2][3] = 1.0f;
        result = texture;
        break;
    }
    case TEX_MATRIX_MAPPING_LIGHT: {
        Matrix3x4 texture;
        texture.SetIdentity();
        texture.m[0][0] = 0.5f;
        texture.m[0][3] = 0.5f;
        texture.m[1][1] = -0.5f;
        texture.m[1][3] = 0.5f;
        texture.m[2][2] = 0.0f;
        texture.m[2][3] = 1.0f;
        Matrix3x4 view = RenderManager::Order()->GetCamera().GetViewMtx();  // not used
        Matrix3x4 inverseView = RenderManager::Order()->GetCamera().GetInverseViewMtx();
        Vector3 direction = RenderManager::instance_->GetScene()->GetLight(0)->GetDirection();
        Vector3 up;
        if (fabsf(direction.x) < 0.000001f && fabsf(direction.z) < 0.000001f) {
            up.x = up.y = 0.0f;
            if (direction.y <= 0.0f) {
                up.z = -1.0f;
            } else {
                up.z = 1.0f;
            }
        } else {
            up.x = up.z = 0.0f;
            up.y = 1.0f;
        }
        Vector3 axisX;
        axisX = direction.Cross(up);
        axisX.Normalize();
        Vector3 axisY;
        axisY = axisX.Cross(direction);
        Matrix3x4 light;
        light.m[0][3] = light.m[1][3] = light.m[2][3] = 0.0f;
        SetRow(light, 0, axisX);
        SetRow(light, 1, axisY);
        SetRow(light, 2, -direction);
        inverseView.ClearTranslation();
        result = texture * (light * inverseView);
        break;
    }
    case TEX_MATRIX_MAPPING_HALF_VECTOR: {
        Matrix3x4 texture;
        memset(&texture, 0, sizeof(texture));
        texture.m[0][0] = 0.5f;
        texture.m[0][3] = 0.5f;
        texture.m[1][1] = -0.5f;
        texture.m[1][3] = 0.5f;
        texture.m[2][2] = 0.0f;
        texture.m[2][3] = 1.0f;
        Matrix3x4 view = RenderManager::Order()->GetCamera().GetViewMtx();  // not used
        Matrix3x4 inverseView = RenderManager::Order()->GetCamera().GetInverseViewMtx();
        Vector3 direction = RenderManager::instance_->GetScene()->GetLight(0)->GetDirection();
        if (direction.x == 0.0f && direction.y == 0.0f && direction.z == 0.0f) {
            direction.y = -1.0f;
        }
        Vector3 viewDirection = RenderManager::instance_->GetCamera().GetDirection();
        Vector3 half = direction + viewDirection;
        if (half.x == 0.0f && half.y == 0.0f && half.z == 0.0f) {
            half.z = -1.0f;
        }
        Vector3 axisZ = half.GetNormalize();
        Vector3 up(0.0f, 1.0f, 0.0f);
        if (fabsf(half.x) < 0.000001f && fabsf(half.z) < 0.000001f) {
            up.x = up.y = 0.0f;
            if (half.y <= 0.0f) {
                up.z = -1.0f;
            } else {
                up.z = 1.0f;
            }
        } else {
            up.x = up.z = 0.0f;
            up.y = 1.0f;
        }
        Vector3 axisX = axisZ.Cross(up);
        axisX.Normalize();
        Vector3 axisY = axisX.Cross(axisZ);
        axisY.Normalize();
        Matrix3x4 light;
        light.m[0][3] = light.m[1][3] = light.m[2][3] = 0.0f;
        SetRow(light, 0, axisX);
        SetRow(light, 1, axisY);
        SetRow(light, 2, axisZ);
        inverseView.ClearTranslation();
        result = texture * (light * inverseView);
        break;
    }
    case TEX_MATRIX_MAPPING_CAMERA: {
        const Camera* camera = &viewCamera;
        if (cameraNo > 0) {
            if (sphere != 0) {
                // Above the sphere, looking down on it.
                static Camera sCamera(Camera::CAM_TYPE_LOOK_AT, Camera::CAM_PROJECTION_ORTHO);
                sCamera.SetPosition(sphere->mCenter + Vector3(0.0f, 2.0f * sphere->mRadius, 0.0f));
                sCamera.SetTarget(sphere->mCenter);
                sCamera.SetUpVector(0.0f, 0.0f, 1.0f);
                // BUG: these four are measured from the camera, so the center of the sphere does not belong to them.
                sCamera.SetTop(sphere->mCenter.y + 2.0f * sphere->mRadius);
                sCamera.SetBottom(sphere->mCenter.y - 2.0f * sphere->mRadius);
                sCamera.SetRight(sphere->mCenter.x - 2.0f * sphere->mRadius);
                sCamera.SetLeft(sphere->mCenter.x + 2.0f * sphere->mRadius);
                sCamera.CalcMatrix();
                camera = &sCamera;
            } else {
                Scene* scene = RenderManager::Order()->GetScene();
                if (cameraNo < scene->GetCameraNum()) {
                    camera = scene->GetCamera(cameraNo);
                }
            }
        }
        Matrix3x4 inverseView = viewCamera.mInverseViewMtx;
        Matrix3x4 view = camera->mViewMtx;
        Matrix3x4 projection;
        if (camera->mProjection == Camera::CAM_PROJECTION_ORTHO) {
            CalcLightOrtho(projection, camera->GetTop(), camera->GetBottom(), camera->GetLeft(), camera->GetRight(),
                           0.5f, -0.5f, 0.5f, 0.5f);
        } else {
            CalcLightPerspective(projection, 180.0f * camera->GetAngleOfView() / (float)M_PI, camera->mAspectRate, 0.5f,
                                 -0.5f, 0.5f, 0.5f);
            if (camera == &viewCamera) {
                // The picture itself, which shows more with the setting aspect
                const tns::config::ViewExtent extent = tns::config::getViewExtent();
                projection.m[0][0] /= extent.x;
                projection.m[1][1] /= extent.y;
            }
        }
        result = projection * (view * inverseView);
        break;
    }
    }
    return result;
}

}  // namespace atn
