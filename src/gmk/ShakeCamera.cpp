#include "gmk/ShakeCamera.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "math.h"
#include "Random.h"
#include "atn/SE.h"
#include "atn/SoundManager.h"


namespace gmk {

ShakeCamera* ShakeCamera::SetTask(atn::Task* parent, const gs::GimmickPoint* point) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) ShakeCamera(parent, point);
    }
    return 0;
}

ShakeCamera::~ShakeCamera() {
}

bool ShakeCamera::Query() {
    return !CheckCommonState();
}

void ShakeCamera::Start() {
    mPosition = mPoint->mPosition;
    mRotation.y = mPoint->mRotationY;
    mShakeX = mPoint->mFloatParams[0];
    mShakeY = mPoint->mFloatParams[1];
    mShakeFrame = mPoint->mIntParams[0];
    mWaitFrame = mPoint->mIntParams[1];
    mWaitFrameMin = mPoint->mIntParams[2];
    mRateMax = 1.0f;
    mRateMin = 0.0f;

    ScriptParam param(STATE_OFF);
    ScriptTrigger(&param);
}

void ShakeCamera::Execute() {
    if (mState == STATE_OFF) {
        return;
    }
    if (mState == STATE_ON) {
        if (--mTimer < 0) {
            mTimer = mWaitFrameMin + rand() % mWaitFrame;
            float rate = GetRandom(mRateMax, mRateMin);  // the limits are swapped, the range is the same
            float x = mShakeX * rate;
            float y = mShakeY * rate;
            GameTask::instance_->GetCamera().SetShake(mShakeFrame, x, y);
            if (GameTask::instance_->GetState() == GameTask::STATE_PLAY) {
                atn::SoundHandle sound =
                    atn::SE::Play("SE_DGCOM_008", MIN(sqrtf(rate) * sqrtf(x * x + y * y), 1.5f), 0, -1);
                sound.SetPitch(atn::SoundManager::instance_->GetRandomPitch(), 0);
            }
        }
    }
}

void ShakeCamera::Draw() {
}

int ShakeCamera::ScriptTrigger(ScriptParam* param) {
    int state;

    if (param == 0) {
        return 0;
    }
    state = param->mState;
    if (state == 1 || state == 2) {
        mState = state;
        mTimer = mWaitFrameMin + rand() % mWaitFrame;
    }
    return mState;
}

bool ShakeCamera::IsActive() {
    bool result = false;
    if (mState >= STATE_ON && mPoint->mEnable != 0) {
        result = true;
    }
    return result;
}

void ShakeCamera::SetMindows(atn::MindowsFolder* folder) {
    char name[0x28];

    MakeNameKey(name);
    folder = mFolder.CreateFolder(folder, name);

    folder->AddInt("state", &mState, 0, 99, 1, 0, 0);
    folder->AddFloat("shake_x", &mShakeX, 0.0f, 1000.0f, 0.1f, 0, 0);
    folder->AddFloat("shake_y", &mShakeY, 0.0f, 1000.0f, 0.1f, 0, 0);
    folder->AddInt("shake_frame", &mShakeFrame, 0, 100000, 1, 0, 0);
    folder->AddInt("wait_frame", &mWaitFrame, 0, 100000, 1, 0, 0);
    folder->AddInt("wait_frame_min", &mWaitFrameMin, 0, 100000, 1, 0, 0);
    folder->AddFloat("rate_max", &mRateMax, 0.0f, 1000.0f, 0.01f, 0, 0);
    folder->AddFloat("rate_min", &mRateMin, 0.0f, 1000.0f, 0.01f, 0, 0);
}

} // namespace gmk
