#include "atn/Sound3dListener.h"
#include "atn/SoundCore.h"

#include "atn/AudioDevice.h"
#include "atn/ErrorMessage.h"
#include "atn/MatrixUtil.h"

#include <nw4r/snd/snd_StrmSoundHandle.h>
#include <nw4r/snd/snd_WaveSoundHandle.h>
#include <stdio.h>

namespace atn {

namespace {

// Names of nw4r::snd::SoundStartable::StartResult.
const char* const sResultNames[] = {
    "success",
    "low priority",
    "invalid label",
    "invalid id",
    "not loaded",
    "not enough heap",
    "cannot open file",
    "not available",
    "cannot allocate track",
    "not enough instance",
    "invalid parameter",
    "invalid seq start label",
};
const char* const sUnknownResult = "";

inline const char* GetResultName(int result) {
    if (nw4r::snd::SoundStartable::START_SUCCESS <= result &&
        result <= nw4r::snd::SoundStartable::START_ERR_INVALID_SEQ_START_LOCATION_LABEL) {
        return sResultNames[result];
    }
    return sUnknownResult;
}

inline void AddSoundError(int result, const char* name) {
    if (ErrorMessage::Order() != 0) {
        char text[0x100];
        // A second 0 ends the text (0x80734180), as in the "SoundError" texts of AudioDevice.
        sprintf(text, "SoundError: %s [%s]\0", GetResultName(result),
                name != 0 ? name : "(unknown)");
        ErrorMessage::Order()->AddError(text);
    }
}

}  // namespace

Sound3dListener::Sound3dListener() : mPosition(0.0f, 0.0f, 0.0f), mRotation(0.0f, 0.0f, 0.0f) {
    AudioDevice::Order()->m3dManager.AddListener(&mListener);
}

Sound3dListener::~Sound3dListener() {
    AudioDevice::Order()->m3dManager.RemoveListener(&mListener);
}

void Sound3dListener::Update(const Vector3& position, const Vector3& rotation) {
    mPosition = position;
    mRotation = rotation;
    Vector3 forward(0.0f, 0.0f, 1.0f);
    forward.Transform(RotMatrixY(mRotation.y));
    Matrix3x4 matrix;
    matrix.SetLookAt(mPosition, mPosition + forward, Vector3(0.0f, 1.0f, 0.0f));
    mListener.SetMatrix((const nw4r::math::MTX34&)matrix);
}

inline Sound3dActor::Sound3dActor() : mActor(AudioDevice::Order()->mPlayer, AudioDevice::Order()->m3dManager) {}

Sound3dActor::~Sound3dActor() {}

inline nw4r::snd::SoundStartable::StartResult Sound3dActor::StartSound(nw4r::snd::SoundHandle* handle,
                                                                       unsigned int sound) {
    AudioDevice::Order()->fn_80049E3C(sound);
    nw4r::snd::SoundStartable::StartInfo info;
    info.enableFlag = 0;
    info.seqSoundInfo.seqDataAddress = 0;
    info.seqSoundInfo.startLocationLabel = 0;
    info.startOffset = GetStartOffset();
    info.enableFlag |= nw4r::snd::SoundStartable::StartInfo::ENABLE_START_OFFSET;
    info.startOffsetType = nw4r::snd::SoundStartable::StartInfo::START_OFFSET_TYPE_MILLISEC;
    return mActor.detail_StartSound(handle, sound - 1, &info);
}

inline nw4r::snd::SoundStartable::StartResult Sound3dActor::PrepareSound(nw4r::snd::SoundHandle* handle,
                                                                         unsigned int sound) {
    AudioDevice::Order()->fn_80049E3C(sound);
    nw4r::snd::SoundStartable::StartInfo info;
    info.enableFlag = 0;
    info.seqSoundInfo.seqDataAddress = 0;
    info.seqSoundInfo.startLocationLabel = 0;
    info.startOffset = GetStartOffset();
    info.enableFlag |= nw4r::snd::SoundStartable::StartInfo::ENABLE_START_OFFSET;
    info.startOffsetType = nw4r::snd::SoundStartable::StartInfo::START_OFFSET_TYPE_MILLISEC;
    return mActor.detail_PrepareSound(handle, sound - 1, &info);
}

SoundCore::SoundCore()
    : mStartResult(-1), mSoundId(0), mFlags(0), mPaused(0), mRefCount(0), mPlayerParam(0), mCategoryParam(0),
      mScopeParam(0), mOwner(0), mVolume(1.0f), mPitch(1.0f), mLpf(0.0f), mFilterType(0), mFilterValue(0.0f),
      mAllowSilent(0), mPitchFader(1.0f), mLpfFader(0.0f), mFilterFader(0.0f) {}

SoundCore::~SoundCore() {
    Destroy(true);
}

bool SoundCore::IsFree() const {
    return mRefCount <= 0 && !mHandle.IsAttachedSound();
}

void SoundCore::Destroy(bool release) {
    if (release) {
        mHandle.Stop(0);
    }
    mHandle.DetachSound();
    mFlags = 0;
    mPaused = 0;
    mRefCount = 0;
}

void SoundCore::Update() {
    mPitchFader.Update();
    mLpfFader.Update();
    mFilterFader.Update();
    mHandle.SetPitch(mPitchFader.GetValue());
    mHandle.SetLpfFreq(mLpfFader.GetValue());
    mHandle.SetBiquadFilter(mFilterType, mFilterFader.GetValue());
    if (m3dParam.mRangeMode) {
        m3dParam.mPosition = mActor.GetPosition();
    }
}

void SoundCore::StartSound(const char* name) {
    unsigned int sound = AudioDevice::Order()->GetSoundId(name);
    if (sound != 0) {
        nw4r::snd::SoundStartable::StartInfo info;
        info.enableFlag = 0;
        info.seqSoundInfo.seqDataAddress = 0;
        info.seqSoundInfo.startLocationLabel = 0;
        info.startOffset = GetStartOffset();
        info.enableFlag |= nw4r::snd::SoundStartable::StartInfo::ENABLE_START_OFFSET;
        info.startOffsetType = nw4r::snd::SoundStartable::StartInfo::START_OFFSET_TYPE_MILLISEC;
        AudioDevice::Order()->fn_80049E3C(sound);
        mStartResult = AudioDevice::Order()->StartSound(&mHandle, sound, &info);
        if (mStartResult != nw4r::snd::SoundStartable::START_SUCCESS) {
            AddSoundError(mStartResult, AudioDevice::Order()->GetSoundName(sound));
        }
        mFlags = 0;
        SetFxSend(0.0f, 0.0f, 0.0f);
        SetPitch(1.0f, 0);
        SetLpf(0.0f, 0);
        SetBiquadFilter(0, 0.0f, 0);
        if (mHandle.IsAttachedSound()) {
            mHandle.detail_GetAttachedSound()->ResetOutputLine();
        }
        SetSoundRange(0.0f, 0);
        SetStartOffset(0);
        mSoundId = sound;
        if (AudioDevice::Order()->IsStreamSound(sound)) {
            mFlags |= FLAG_STREAM;
        }
    } else {
        AddSoundError(nw4r::snd::SoundStartable::START_ERR_INVALID_LABEL_STRING, name);
    }
}

void SoundCore::StartSound(const char* name, const Vector3& position) {
    unsigned int sound = AudioDevice::Order()->GetSoundId(name);
    if (sound != 0) {
        SetPosition(position);
        mActor.mStartOffset = mStartOffset;
        mStartResult = mActor.StartSound(&mHandle, sound);
        if (mStartResult != nw4r::snd::SoundStartable::START_SUCCESS) {
            AddSoundError(mStartResult, AudioDevice::Order()->GetSoundName(sound));
        }
        mFlags = 0;
        SetFxSend(0.0f, 0.0f, 0.0f);
        SetPitch(1.0f, 0);
        SetLpf(0.0f, 0);
        SetBiquadFilter(0, 0.0f, 0);
        if (mHandle.IsAttachedSound()) {
            mHandle.detail_GetAttachedSound()->ResetOutputLine();
        }
        SetSoundRange(0.0f, 0);
        SetStartOffset(0);
        mSoundId = sound;
        mFlags |= FLAG_3D;
        if (AudioDevice::Order()->IsStreamSound(sound)) {
            mFlags |= FLAG_STREAM;
        }
    } else {
        AddSoundError(nw4r::snd::SoundStartable::START_ERR_INVALID_LABEL_STRING, name);
    }
}

void SoundCore::StartSound(unsigned int sound) {
    nw4r::snd::SoundStartable::StartInfo info;
    info.enableFlag = 0;
    info.seqSoundInfo.seqDataAddress = 0;
    info.seqSoundInfo.startLocationLabel = 0;
    info.startOffset = GetStartOffset();
    info.enableFlag |= nw4r::snd::SoundStartable::StartInfo::ENABLE_START_OFFSET;
    info.startOffsetType = nw4r::snd::SoundStartable::StartInfo::START_OFFSET_TYPE_MILLISEC;
    AudioDevice::Order()->fn_80049E3C(sound);
    mStartResult = AudioDevice::Order()->StartSound(&mHandle, sound, &info);
    if (mStartResult != nw4r::snd::SoundStartable::START_SUCCESS) {
        AddSoundError(mStartResult, AudioDevice::Order()->GetSoundName(sound));
    }
    mFlags = 0;
    SetFxSend(0.0f, 0.0f, 0.0f);
    SetPitch(1.0f, 0);
    SetLpf(0.0f, 0);
    SetBiquadFilter(0, 0.0f, 0);
    if (mHandle.IsAttachedSound()) {
        mHandle.detail_GetAttachedSound()->ResetOutputLine();
    }
    SetSoundRange(0.0f, 0);
    SetStartOffset(0);
    mSoundId = sound;
    if (AudioDevice::Order()->IsStreamSound(sound)) {
        mFlags |= FLAG_STREAM;
    }
}

void SoundCore::PrepareSound(const char* name) {
    unsigned int sound = AudioDevice::Order()->GetSoundId(name);
    if (sound != 0) {
        nw4r::snd::SoundStartable::StartInfo info;
        info.enableFlag = 0;
        info.seqSoundInfo.seqDataAddress = 0;
        info.seqSoundInfo.startLocationLabel = 0;
        info.startOffset = GetStartOffset();
        info.enableFlag |= nw4r::snd::SoundStartable::StartInfo::ENABLE_START_OFFSET;
        info.startOffsetType = nw4r::snd::SoundStartable::StartInfo::START_OFFSET_TYPE_MILLISEC;
        AudioDevice::Order()->fn_80049E3C(sound);
        mStartResult = AudioDevice::Order()->PrepareSound(&mHandle, sound, &info);
        if (mStartResult != nw4r::snd::SoundStartable::START_SUCCESS) {
            AddSoundError(mStartResult, AudioDevice::Order()->GetSoundName(sound));
        }
        mFlags = 0;
        SetFxSend(0.0f, 0.0f, 0.0f);
        SetPitch(1.0f, 0);
        SetLpf(0.0f, 0);
        SetBiquadFilter(0, 0.0f, 0);
        if (mHandle.IsAttachedSound()) {
            mHandle.detail_GetAttachedSound()->ResetOutputLine();
        }
        SetSoundRange(0.0f, 0);
        SetStartOffset(0);
        mSoundId = sound;
        if (AudioDevice::Order()->IsStreamSound(sound)) {
            mFlags |= FLAG_STREAM;
        }
    } else {
        AddSoundError(nw4r::snd::SoundStartable::START_ERR_INVALID_LABEL_STRING, name);
    }
}

void SoundCore::PrepareSound(const char* name, const Vector3& position) {
    unsigned int sound = AudioDevice::Order()->GetSoundId(name);
    if (sound != 0) {
        SetPosition(position);
        mActor.mStartOffset = mStartOffset;
        mStartResult = mActor.PrepareSound(&mHandle, sound);
        if (mStartResult != nw4r::snd::SoundStartable::START_SUCCESS) {
            AddSoundError(mStartResult, AudioDevice::Order()->GetSoundName(sound));
        }
        mFlags = 0;
        SetFxSend(0.0f, 0.0f, 0.0f);
        SetPitch(1.0f, 0);
        SetLpf(0.0f, 0);
        SetBiquadFilter(0, 0.0f, 0);
        if (mHandle.IsAttachedSound()) {
            mHandle.detail_GetAttachedSound()->ResetOutputLine();
        }
        SetSoundRange(0.0f, 0);
        SetStartOffset(0);
        mSoundId = sound;
        mFlags |= FLAG_3D;
        if (AudioDevice::Order()->IsStreamSound(sound)) {
            mFlags |= FLAG_STREAM;
        }
    } else {
        AddSoundError(nw4r::snd::SoundStartable::START_ERR_INVALID_LABEL_STRING, name);
    }
}

void SoundCore::PrepareSound(unsigned int sound) {
    nw4r::snd::SoundStartable::StartInfo info;
    info.enableFlag = 0;
    info.seqSoundInfo.seqDataAddress = 0;
    info.seqSoundInfo.startLocationLabel = 0;
    info.startOffset = GetStartOffset();
    info.enableFlag |= nw4r::snd::SoundStartable::StartInfo::ENABLE_START_OFFSET;
    info.startOffsetType = nw4r::snd::SoundStartable::StartInfo::START_OFFSET_TYPE_MILLISEC;
    AudioDevice::Order()->fn_80049E3C(sound);
    mStartResult = AudioDevice::Order()->PrepareSound(&mHandle, sound, &info);
    if (mStartResult != nw4r::snd::SoundStartable::START_SUCCESS) {
        AddSoundError(mStartResult, AudioDevice::Order()->GetSoundName(sound));
    }
    mFlags = 0;
    SetFxSend(0.0f, 0.0f, 0.0f);
    SetPitch(1.0f, 0);
    SetLpf(0.0f, 0);
    SetBiquadFilter(0, 0.0f, 0);
    if (mHandle.IsAttachedSound()) {
        mHandle.detail_GetAttachedSound()->ResetOutputLine();
    }
    SetSoundRange(0.0f, 0);
    SetStartOffset(0);
    mSoundId = sound;
    if (AudioDevice::Order()->IsStreamSound(sound)) {
        mFlags |= FLAG_STREAM;
    }
}

int SoundCore::IsPreparing() {
    int result = 0;
    if (mHandle.IsAttachedSound() && !mHandle.IsPrepared()) {
        result = 1;
    }
    return result;
}

void SoundCore::StartPrepared() {
    mHandle.StartPrepared();
}

void SoundCore::SetVolume(float volume, int frame) {
    mVolume = volume;
    UpdateVolume(frame);
}

void SoundCore::UpdateVolume(int frame) {
    float volume = mVolume;
    if (mPlayerParam != 0) {
        volume *= mPlayerParam->GetVolume();
    }
    if (mCategoryParam != 0) {
        volume *= mCategoryParam->GetVolume();
    }
    if (mScopeParam != 0) {
        volume *= mScopeParam->GetVolume();
    }
    mHandle.SetVolume(volume, frame);
}

void SoundCore::SetPause(int pause, unsigned int flags, int fadeFrames) {
    if (pause) {
        mPaused |= flags;
    } else {
        mPaused &= ~flags;
    }
    if (pause && mPaused != 0 && !mHandle.IsPause()) {
        mHandle.Pause(pause, fadeFrames);
    } else if (!pause && mPaused == 0 && mHandle.IsPause()) {
        mHandle.Pause(pause, fadeFrames);
    }
}

void SoundCore::SetFxSend(float sendA, float sendB, float sendC) {
    mFxSend = sendA;
    UpdateFxSend();
    mHandle.SetFxSend(nw4r::snd::AUX_B, sendB);
    mHandle.SetFxSend(nw4r::snd::AUX_C, sendC);
}

void SoundCore::UpdateFxSend() {
    float send = mFxSend;
    if (mPlayerParam != 0) {
        send *= mPlayerParam->mFxSend;
    }
    if (mCategoryParam != 0) {
        send *= mCategoryParam->mFxSend;
    }
    if (mScopeParam != 0) {
        send *= mScopeParam->mFxSend;
    }
    mHandle.SetFxSend(nw4r::snd::AUX_A, send);
}

void SoundCore::SetPitch(float pitch, int frame) {
    if (pitch < 0.01f) {
        pitch = 0.01f;
    }
    mPitch = pitch;
    UpdatePitch(frame);
}

void SoundCore::UpdatePitch(int frame) {
    float pitch = mPitch;
    if (mPlayerParam != 0) {
        pitch *= mPlayerParam->mPitch;
    }
    if (mCategoryParam != 0) {
        pitch *= mCategoryParam->mPitch;
    }
    if (mScopeParam != 0) {
        pitch *= mScopeParam->mPitch;
    }
    mPitchFader.Start(pitch, frame);
}

void SoundCore::SetLpf(float value, int frame) {
    mLpf = -value;
    UpdateLpf(frame);
}

void SoundCore::UpdateLpf(int frame) {
    float lpf = mLpf;
    if (mPlayerParam != 0) {
        lpf -= mPlayerParam->mLpf;
    }
    if (mCategoryParam != 0) {
        lpf -= mCategoryParam->mLpf;
    }
    if (mScopeParam != 0) {
        lpf -= mScopeParam->mLpf;
    }
    mLpfFader.Start(lpf, frame);
}

void SoundCore::SetSoundRange(float distance, int rangeMode) {
    m3dParam.mRangeMode = rangeMode;
    m3dParam.mPosition = mActor.GetPosition();
    m3dParam.mDistance = distance;
    if (rangeMode) {
        mActor.mActor.SetUserParam((uintptr_t)&m3dParam);
    } else {
        mActor.mActor.SetUserParam(0);
    }
}

void SoundCore::SetStartOffset(int offset) {
    if (offset < 0) {
        offset = 0;
    }
    mStartOffset = offset;
}

void SoundCore::SetPosition(const Vector3& position) {
    mActor.mActor.SetPosition((const nw4r::math::VEC3&)position);
    if (m3dParam.mRangeMode) {
        m3dParam.mPosition = mActor.GetPosition();
    }
}

const char* SoundCore::GetName() const {
    return AudioDevice::Order()->GetSoundName(mSoundId);
}

float SoundCore::CalcVolume() const {
    float volume = mVolume;
    if (mPlayerParam != 0) {
        volume *= mPlayerParam->mVolume;
    }
    if (mCategoryParam != 0) {
        volume *= mCategoryParam->mVolume;
    }
    if (mScopeParam != 0) {
        volume *= mScopeParam->mVolume;
    }
    const nw4r::snd::SoundParam* param = GetAmbientParam();
    if (param != 0) {
        volume *= param->volume;
    }
    return volume;
}

float SoundCore::GetPan() const {
    const nw4r::snd::SoundParam* param = GetAmbientParam();
    return param != 0 ? param->pan : 0.0f;
}

float SoundCore::GetSurroundPan() const {
    const nw4r::snd::SoundParam* param = GetAmbientParam();
    return param != 0 ? param->surroundPan : 1.0f;
}

int SoundCore::GetPlayBufferEndPositionMsec() const {
    nw4r::snd::StrmSoundHandle strm(&mHandle);
    nw4r::snd::StrmDataInfo strmInfo;
    if (strm.ReadStrmDataInfo(&strmInfo)) {
        float sampleRate = strmInfo.sampleRate;
        return 1000.0f * ((float)strmInfo.loopEnd / sampleRate);
    }
    nw4r::snd::WaveSoundHandle wave(&mHandle);
    nw4r::snd::WaveDataInfo waveInfo;
    if (wave.ReadWaveDataInfo(&waveInfo)) {
        float sampleRate = waveInfo.sampleRate;
        return 1000.0f * ((float)waveInfo.loopEnd / sampleRate);
    }
    return -1;
}

int SoundCore::GetPlayBufferPositionMsec() const {
    nw4r::snd::StrmSoundHandle strm(&mHandle);
    nw4r::snd::StrmDataInfo strmInfo;
    if (strm.ReadStrmDataInfo(&strmInfo)) {
        float sampleRate = strmInfo.sampleRate;
        return 1000.0f * ((float)strm.GetPlaySamplePosition() / sampleRate);
    }
    nw4r::snd::WaveSoundHandle wave(&mHandle);
    nw4r::snd::WaveDataInfo waveInfo;
    if (wave.ReadWaveDataInfo(&waveInfo)) {
        float sampleRate = waveInfo.sampleRate;
        return 1000.0f * ((float)wave.GetPlaySamplePosition() / sampleRate);
    }
    return -1;
}

void SoundCore::SetStreamTrackVolume(int track, float volume, int frame) {
    nw4r::snd::StrmSoundHandle strm(&mHandle);
    nw4r::snd::StrmDataInfo info;
    if (strm.ReadStrmDataInfo(&info)) {
        u32 trackMask = 1 << track;
        strm.SetTrackVolume(trackMask, volume, frame);
    }
}

float SoundCore::GetPlayBufferRate() const {
    if (IsFree() || (mFlags & FLAG_STREAM) != FLAG_STREAM) {
        return 0.0f;
    }
    nw4r::snd::StrmSoundHandle strm(&mHandle);
    return strm.GetFilledBufferPercentage() / 100.0f;
}

}  // namespace atn
