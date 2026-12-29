#include "atn/Scene.h"

#include "atn/Camera.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/SceneChunk.h"

atn::CoverageMap::CoverageMap()
    : mBlendMode(BLEND_MUL2), mCenter(0.0f, 0.0f), mSize(0.0f, 0.0f), mSpeed(0.0f, 0.0f), mAngle(0.0f),
      mAngleSpeed(0.0f),
      mDirection(0.0f, 0.0f, 0.0f), mOffset(0.0f, 0.0f, 0.0f), mTextureNo(0), mFrameRate(0), mTimer(0) {}

atn::CoverageMap::CoverageMap(const char* texture)
    : mBlendMode(BLEND_MUL2), mCenter(0.0f, 0.0f), mSize(0.0f, 0.0f), mSpeed(0.0f, 0.0f), mAngle(0.0f),
      mAngleSpeed(0.0f),
      mDirection(0.0f, 0.0f, 0.0f), mOffset(0.0f, 0.0f, 0.0f), mTextureNo(0), mFrameRate(0), mTimer(0) {
    LoadTexture(texture);
}

void atn::CoverageMap::LoadTexture(const char* texture) {
    mTextures.Create(1, MEMORY_TAG_0);
    mTextures[0].LoadRequest(texture);
}

void atn::CoverageMap::Update() {
    mCenter += mSpeed;
    mAngle = atn::NormalizeDegree(mAngle + mAngleSpeed);
    mTimer++;
    if (mFrameRate != 0 && mTimer > mFrameRate) {
        mTimer = 0;
        mTextureNo = (mTextureNo + 1) % (int)mTextures.size();
    }
}

bool atn::CoverageMap::IsLoading() {
    bool isLoading = false;
    for (unsigned int i = 0; i < mTextures.size(); i++) {
        isLoading = isLoading || mTextures[i].IsLoading();
    }
    return isLoading;
}

namespace atn {

Scene::Scene()
    : mAmbientLoaded(0), mCloudsEnabled(0), mCloudMapOverride(0), mCloudTargets(-1), mHasCoverageMap(0), mReflect(0),
      mHasGodRay(0), mHasRain(0), mHasHaze(0), mHasShadow(0), mHasColorMatrix(0) {
    mAmbient = Color(0.0f, 0.0f, 0.0f, 1.0f);
    mEffectColor = Color(1.0f, 1.0f, 1.0f, 1.0f);
    mLightSurround = Color(0.3f, 0.3f, 0.3f, 1.0f);
    Plane2 plane(Vector3(0.0f, 1.0f, 0.0f), 0.0f);
    SetReflectPlane(plane);
}

Scene::~Scene() {}

int Scene::IsLoading() {
    if (mHandle.IsLoading()) {
        return 1;
    }
    if (mAmbientLoaded == 0) {
        InitFromFile();
    }
    if (!mWhiteTexture.IsValid()) {
        mWhiteTexture.LoadRequest("common/sys_white.texture");
    }
    int isLoading = mWhiteTexture.IsLoading();
    if (mHasCoverageMap != 0 && mCoverageMap.IsLoading()) {
        isLoading = 1;
    }
    if (mCloudsEnabled != 0 && mCloudMap.IsLoading()) {
        isLoading = 1;
    }
    return isLoading;
}

void Scene::InitFromFile() {
    mAmbientLoaded = 1;
    if (mHandle.GetState() == LoadHandle::STATE_READY) {
        mAmbient = Color(0.0f, 0.0f, 0.0f, 1.0f);
        for (int i = 0; i < mHandle.GetAmbientLightNum(); i++) {
            const AmbientLightChunk* chunk = mHandle.GetAmbientLights()[i];
            float r = GetCurveValue(chunk->mCurves[0], 0.0f) / 255.0f;
            float g = GetCurveValue(chunk->mCurves[1], 0.0f) / 255.0f;
            float b = GetCurveValue(chunk->mCurves[2], 0.0f) / 255.0f;
            float a = GetCurveValue(chunk->mCurves[3], 0.0f) / 255.0f;
            mAmbient.r += r;
            mAmbient.g += g;
            mAmbient.b += b;
            mAmbient.a += a;
        }
    }
}

int Scene::GetLightNum() const {
    return mHandle.GetLightNum() + mLights.size();
}

int Scene::GetCameraNum() const {
    return mHandle.GetCameraNum() + mCameras.size();
}

Light* Scene::GetLight(int index) {
    if (index < mHandle.GetLightNum()) {
        return &mHandle.GetLights()[index];
    }
    return &mLights[index - mHandle.GetLightNum()];
}

const Light* Scene::GetLight(int index) const {
    if (index < mHandle.GetLightNum()) {
        return &mHandle.GetLights()[index];
    }
    return &mLights[index - mHandle.GetLightNum()];
}

Camera* Scene::GetCamera(int index) {
    if (index < mHandle.GetCameraNum()) {
        return &mHandle.GetCameras()[index];
    }
    return &mCameras[index - mHandle.GetCameraNum()];
}

CoverageMap* Scene::GetCoverageMap(const Sphere& sphere) {
    if (mHasCoverageMap != 0) {
        Vector2 point(sphere.mCenter.x, sphere.mCenter.z);
        Vector2 min = mCoverageMap.mCenter - mCoverageMap.mSize / 2.0f;
        if (point.x >= min.x && point.x <= min.x + mCoverageMap.mSize.x && point.y >= min.y &&
            point.y <= min.y + mCoverageMap.mSize.y) {
            return &mCoverageMap;
        }
    }
    return 0;
}

void Scene::CreateCloudTextures(int count) {
    if (mCloudsEnabled == 0) {
        mCloudsEnabled = 1;
        mCloudMap.mBlendMode = CoverageMap::BLEND_MUL2;
        mCloudMap.mSize = Vector2(1.0f, 1.0f);
        mCloudMap.mCenter = Vector2(0.0f, 0.0f);
        mCloudMap.mDirection = Vector3(0.0f, 0.0f, 0.0f);
        mCloudMap.mSpeed = Vector2(0.5f, 0.5f);
    }
    mCloudMap.mTextures.Create(count, MEMORY_TAG_6);
    for (int i = 0; i < count; i++) {
        mCloudMap.mTextures[i].SetWrap(1, 1);
    }
}

void Scene::SetCloudTexture(const char* texture) {
    if (texture == 0) {
        mCloudsEnabled = 0;
        return;
    }
    CreateCloudTextures(1);
    mCloudMap.mTextures[0].LoadRequest(texture);
}

void Scene::SetCoverageTexture(const Vector2& center, const Vector2& size, const char* texture) {
    mHasCoverageMap = 1;
    mCoverageMap.mDirection = Vector3(0.0f, 0.0f, 0.0f);
    mCoverageMap.mCenter = center;
    mCoverageMap.mSize = size;
    mCoverageMap.mBlendMode = CoverageMap::BLEND_MUL2;
    mCoverageMap.mTextures.Create(1, MEMORY_TAG_6);
    mCoverageMap.mTextures[0].LoadRequest(texture);
    mCoverageMap.mSpeed = Vector2(0.0f, 0.0f);
}

void Scene::SetReflectPlane(const Plane2& plane) {
    mReflectPlane = plane;
    Matrix3x4 matrix;
    matrix.SetIdentity();
    SetRow(matrix, 0, Vector3(-2.0f * plane.mNormal.x * plane.mNormal.x + matrix.m[0][0],
                              -2.0f * plane.mNormal.x * plane.mNormal.y,
                              -2.0f * plane.mNormal.x * plane.mNormal.z));
    SetRow(matrix, 1, Vector3(-2.0f * plane.mNormal.y * plane.mNormal.x,
                              -2.0f * plane.mNormal.y * plane.mNormal.y + matrix.m[1][1],
                              -2.0f * plane.mNormal.y * plane.mNormal.z));
    SetRow(matrix, 2, Vector3(-2.0f * plane.mNormal.z * plane.mNormal.x,
                              -2.0f * plane.mNormal.z * plane.mNormal.y,
                              -2.0f * plane.mNormal.z * plane.mNormal.z + matrix.m[2][2]));
    matrix.SetTranslation(Vector3(-2.0f * plane.mNormal.x * plane.mDistance,
                                  -2.0f * plane.mNormal.y * plane.mDistance,
                                  -2.0f * plane.mNormal.z * plane.mDistance));
    mReflectMatrix = matrix;
}

void Scene::DrawLights() {
    for (int i = 0; i < GetLightNum(); i++) {
        GetLight(i)->DrawDebug();
    }
}

void Scene::AddReflectMindows(MindowsFolder* folder) {
    folder->AddBool("Reflect Chara", &mReflect, 0, 0);
    folder->AddVector3("Reflect Plane", &mReflectPlane.mNormal, -1.0f, 1.0f, 0.1f, OnChangeReflectPlane, this);
    folder->AddFloat("Reflect Y", &mReflectPlane.mDistance, -10000.0f, 100000.0f, 0.01f, OnChangeReflectPlane,
                     this);
}

void Scene::OnChangeReflectPlane(void* listener, void* value) {
    Scene* scene = (Scene*)listener;
    scene->mReflectPlane.mNormal.Normalize();
    scene->SetReflectPlane(scene->mReflectPlane);
}

}  // namespace atn
