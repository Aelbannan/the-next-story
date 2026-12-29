#include "atn/SoundHandle.h"

#include "atn/SoundCore.h"
#include "atn/MathConstant.h"

namespace atn {

SoundHandle::SoundHandle() : mCore(0) {}

SoundHandle::SoundHandle(const SoundHandle& other) : mCore(0) {
    *this = other;
}

SoundHandle::~SoundHandle() {
    Release();
}

void SoundHandle::Set(SoundCore* core) {
    Release();
    mCore = core;
    if (mCore != 0) {
        mCore->mRefCount++;
    }
}

void SoundHandle::Copy(SoundHandle& other) {
    Release();
    mCore = other.mCore;
    if (mCore != 0) {
        mCore->mRefCount++;
    }
}

void SoundHandle::Release() {
    if (mCore != 0) {
        mCore->mRefCount--;
        mCore = 0;
    }
}

int SoundHandle::IsStreamSound() const {
    return mCore != 0 ? (mCore->mFlags & SoundCore::FLAG_STREAM) != 0 : 0;
}

bool SoundHandle::IsPaused() const {
    return mCore != 0 ? mCore->mPaused != 0 : false;
}

int SoundHandle::IsLoading() {
    return mCore != 0 ? mCore->IsPreparing() : 0;
}

void SoundHandle::StartPrepared() {
    if (mCore != 0) {
        mCore->StartPrepared();
    }
}

void SoundHandle::FadeIn(int frame) {
    if (mCore != 0) {
        mCore->mHandle.FadeIn(frame);
    }
}

bool SoundHandle::IsFading() const {
    return mCore != 0 ? mCore->mHandle.GetRemainingFadeFrames() > 0 : false;
}

bool SoundHandle::IsAttachedSound() const {
    return mCore != 0 ? mCore->mHandle.IsAttachedSound() : false;
}

void SoundHandle::SetVolume(float volume, int frame) {
    if (mCore != 0) {
        mCore->SetVolume(volume, frame);
    }
}

void SoundHandle::Stop(int fadeFrames, int keep) {
    if (mCore != 0) {
        mCore->mHandle.Stop(fadeFrames);
    }
    if (keep == 0) {
        Release();
    }
}

void SoundHandle::SetPause(int pause, unsigned int flags, int fadeFrames) {
    if (mCore != 0) {
        mCore->SetPause(pause, flags, fadeFrames);
    }
}

void SoundHandle::SetFxSend(float sendA, float sendB, float sendC) {
    if (mCore != 0) {
        mCore->SetFxSend(sendA, sendB, sendC);
    }
}

void SoundHandle::SetOutputLine(int line) {
    if (mCore != 0) {
        mCore->mHandle.SetOutputLine(line);
    }
}

void SoundHandle::SetPitch(float pitch, int frame) {
    if (mCore != 0) {
        mCore->SetPitch(pitch, frame);
    }
}

void SoundHandle::SetLpf(float value, int frame) {
    if (mCore != 0) {
        mCore->SetLpf(value, frame);
    }
}

void SoundHandle::SetSoundRange(float distance, int rangeMode) {
    if (mCore != 0) {
        mCore->SetSoundRange(distance, rangeMode);
    }
}

const Vector3& SoundHandle::GetPosition() const {
    return mCore != 0 ? mCore->mActor.GetPosition() : constant::VEC3_ZERO;
}

void SoundHandle::SetPosition(const Vector3& position) {
    if (mCore != 0) {
        mCore->SetPosition(position);
    }
}

unsigned int SoundHandle::GetSoundId() const {
    return mCore != 0 ? mCore->mSoundId : 0;
}

}  // namespace atn
