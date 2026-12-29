#include "atn/Bgm.h"

#include "atn/AudioDevice.h"
#include "atn/SoundCore.h"
#include "atn/SoundManager.h"
#include "atn/StringUtil.h"

namespace atn {

Bgm::Bgm() : mPrepareState(PREPARE_NONE), mPlayer(0), mFlags(0) {}

Bgm::~Bgm() {
    Stop(0);
    mHandle.Release();
}

bool Bgm::Load(const char* name, int startTime) {
    mHandle.Release();
    if (!AudioDevice::Order()->IsOpen() || SoundManager::instance_ == 0 || !IsNotEmpty(name)) {
        return false;
    }
    SoundCore* core = SoundManager::instance_->GetEmptySoundBuffer(AudioDevice::Order()->GetSoundId(name));
    if (core == 0) {
        return false;
    }
    core->mPlayerParam = SoundManager::instance_->GetPlayerParam(mPlayer);
    core->SetStartOffset(startTime);
    core->PrepareSound(name);
    mPrepareState = PREPARE_NONE;
    if (core->mStartResult == 0) {
        mPrepareState = PREPARE_PREPARING;
    }
    mHandle.Set(core);
    return mPrepareState == PREPARE_PREPARING;
}

bool Bgm::Prepare(const char* name, const Vector3& position, int startTime) {
    mHandle.Release();
    if (!AudioDevice::Order()->IsOpen() || SoundManager::instance_ == 0 || !IsNotEmpty(name)) {
        return false;
    }
    SoundCore* core = SoundManager::instance_->GetEmptySoundBuffer(AudioDevice::Order()->GetSoundId(name));
    if (core == 0) {
        return false;
    }
    core->mPlayerParam = SoundManager::instance_->GetPlayerParam(mPlayer);
    core->SetStartOffset(startTime);
    if (SoundManager::instance_->m3DSoundEnabled != 0) {
        core->PrepareSound(name, position);
    } else {
        core->PrepareSound(name);
    }
    mPrepareState = PREPARE_NONE;
    if (core->mStartResult == 0) {
        mPrepareState = PREPARE_PREPARING;
    }
    mHandle.Set(core);
    return mPrepareState == PREPARE_PREPARING;
}

bool Bgm::IsPreparing() {
    if (mHandle.GetCore() == 0) {
        return false;
    }
    if (mPrepareState == PREPARE_PREPARING) {
        if (mHandle.IsLoading() != 0) {
            return true;
        }
        mPrepareState = PREPARE_READY;
        return false;
    }
    return false;
}

bool Bgm::Start(float volume, int frame) {
    mHandle.StartPrepared();
    mHandle.SetVolume(volume, 0);
    mHandle.SetFxSend(0.0f, 0.0f, 0.0f);
    mHandle.FadeIn(frame);
    SoundManager::instance_->AddLog(mHandle.GetCore(), 1.0f);
    return true;
}

void Bgm::Stop(int frame) {
    if (mHandle.GetCore() != 0) {
        mHandle.GetCore()->mHandle.Stop(frame);
    }
}

}  // namespace atn
