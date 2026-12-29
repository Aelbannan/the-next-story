#include "atn/LH_Scene.h"

#include "atn/ChunkFile.h"
#include "atn/LoadScene.h"
#include "atn/Loader.h"
#include "atn/SceneChunk.h"

namespace atn {

LoadScene::~LoadScene() {}

void LoadScene::Setup() {
    if (mState == LoadHandle::STATE_READ) {
        SetState(LoadHandle::STATE_READY);
        ChunkFile file;
        file.Fix(mBuffer, mBufferSize, ChunkFile::Callback(), 0);
        ReadChunk(GetFirstChunk<SceneChunk>(mBuffer));
    }
}

void LoadScene::ReadChunk(const SceneChunk* chunk) {
    mCameras.Create(chunk->mCameraNum);
    for (int i = 0; i < chunk->mCameraNum; i++) {
        const CameraChunk* cameraChunk = chunk->mCameras[i];
        Camera& camera = mCameras[i];
        float x = GetCurveValue(cameraChunk->mCurves[0], 0.0f);
        float y = GetCurveValue(cameraChunk->mCurves[1], 0.0f);
        float z = GetCurveValue(cameraChunk->mCurves[2], 0.0f);
        camera.SetPosition(x, y, z);
        float aspect = GetCurveValue(cameraChunk->mCurves[10], 0.0f);
        camera.SetAspectRate(aspect);
        camera.SetNearClip(GetCurveValue(cameraChunk->mCurves[11], 0.0f));
        camera.SetFarClip(GetCurveValue(cameraChunk->mCurves[12], 0.0f));
        if (cameraChunk->mHasTarget == 1) {
            float targetX = GetCurveValue(cameraChunk->mCurves[3], 0.0f);
            float targetY = GetCurveValue(cameraChunk->mCurves[4], 0.0f);
            float targetZ = GetCurveValue(cameraChunk->mCurves[5], 0.0f);
            camera.SetTarget(targetX, targetY, targetZ);
            camera.mRoll = GetCurveValue(cameraChunk->mCurves[9], 0.0f);
            camera.mType = Camera::CAM_TYPE_ROLL;
        } else {
            float angleX = GetCurveValue(cameraChunk->mCurves[6], 0.0f);
            float angleY = GetCurveValue(cameraChunk->mCurves[7], 0.0f);
            float angleZ = GetCurveValue(cameraChunk->mCurves[8], 0.0f);
            camera.mRotation = Vector3(angleX, angleY, angleZ);
            camera.mType = Camera::CAM_TYPE_ROTATION;
        }
        if (cameraChunk->mIsPerspective == 1) {
            camera.SetAngleOfView(GetCurveValue(cameraChunk->mCurves[13], 0.0f));
            camera.SetProjection(Camera::CAM_PROJECTION_PERSPECTIVE);
        } else {
            float top = GetCurveValue(cameraChunk->mCurves[14], 0.0f);
            camera.SetTop(top);
            camera.SetBottom(-top);
            camera.SetLeft(-top * aspect);
            camera.SetRight(top * aspect);
            camera.SetProjection(Camera::CAM_PROJECTION_ORTHO);
        }
        camera.CalcMatrix();
    }
    mLights.Create(chunk->mLightNum);
    for (int i = 0; i < chunk->mLightNum; i++) {
        Light light(chunk->mLights[i]);
        mLights[i] = light;
    }
}

void LH_Scene::LoadRequest(const char* name) {
    Release();
    mCore = Loader::sInstance->Request<LoadScene>(name, 1);
}

Light* LH_Scene::GetLights() const {
    return mCore != 0 ? &((LoadScene*)mCore)->mLights[0] : 0;
}

Camera* LH_Scene::GetCameras() const {
    return mCore != 0 ? &((LoadScene*)mCore)->mCameras[0] : 0;
}

int LH_Scene::GetLightNum() const {
    return mCore != 0 ? ((LoadScene*)mCore)->mLights.size() : 0;
}

int LH_Scene::GetCameraNum() const {
    return mCore != 0 ? ((LoadScene*)mCore)->mCameras.size() : 0;
}

int LH_Scene::GetAmbientLightNum() const {
    return mCore != 0 ? GetFirstChunk<SceneChunk>(mCore->mBuffer)->mAmbientLightNum.get() : 0;
}

const tns::OffsetPtr<AmbientLightChunk>* LH_Scene::GetAmbientLights() const {
    return mCore != 0 ? GetFirstChunk<SceneChunk>(mCore->mBuffer)->mAmbientLights.get() : 0;
}

} // namespace atn
