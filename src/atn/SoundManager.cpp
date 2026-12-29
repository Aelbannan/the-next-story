#include "atn/SoundManager.h"

#include <stdio.h>

#include <boost/bind.hpp>

#include "atn/AudioDevice.h"
#include "atn/DrawHelper.h"
#include "atn/MemoryManager.h"
#include "atn/Mindows.h"
#include "atn/MindowsFolder.h"
#include "atn/RenderManager.h"

namespace atn {

SoundManager* SoundManager::instance_;

// Passed to boost::bind. The type information of the functors has the parameter types; the names are descriptive.
static void SetPauseSound(SoundCore& core, int pause, unsigned int flags, int fadeFrames) {
    core.SetPause(pause, flags, fadeFrames);
}

static void StopSound(SoundCore& core, int fadeFrames, int keep) {
    if (keep != 0 && core.mRefCount > 0) {
        return;
    }
    core.Stop(fadeFrames);
}

static void StopStreamSound(SoundCore& core, int fadeFrames) {
    if ((core.mFlags & SoundCore::FLAG_STREAM) == SoundCore::FLAG_STREAM) {
        core.Stop(fadeFrames);
    }
}

static void UpdateVolume(SoundCore& core, int fadeFrames) {
    core.UpdateVolume(fadeFrames);
}

static void UpdatePitch(SoundCore& core, int fadeFrames) {
    core.UpdatePitch(fadeFrames);
}

static void UpdateLpf(SoundCore& core, int fadeFrames) {
    core.UpdateLpf(fadeFrames);
}

static void UpdateFxSend(SoundCore& core) {
    core.UpdateFxSend();
}

inline void SoundManager::StopCore(const SoundCore* core) {
    for (int i = 0; i < SOUND_MAX; i++) {
        if (core == &mSounds[i]) {
            mSounds[i].mHandle.Stop(0);
            break;
        }
    }
}

void SoundManager::OnChangePlayerParam(void* listener, void* value) {
    const ParamBase* param = (const ParamBase*)listener;
    if (Order() != 0) {
        Order()->SetPlayerMute(param->mId, param->mMute);
        Order()->SetPlayerVolume(param->mId, param->mVolume, 0);
        Order()->SetPlayerPitch(param->mId, param->mPitch);
        Order()->SetPlayerLpf(param->mId, param->mLpf);
        Order()->SetPlayerFxSend(param->mId, param->mFxSend);
    }
}

void SoundManager::OnChangeCategoryParam(void* listener, void* value) {
    const ParamBase* param = (const ParamBase*)listener;
    if (Order() != 0) {
        Order()->SetCategoryMute(param->mId, param->mMute);
        Order()->SetCategoryVolume(param->mId, param->mVolume, 0);
        Order()->SetCategoryPitch(param->mId, param->mPitch);
        Order()->SetCategoryLpf(param->mId, param->mLpf);
        Order()->SetCategoryFxSend(param->mId, param->mFxSend);
    }
}

void SoundManager::OnChangeScopeParam(void* listener, void* value) {
    const ParamBase* param = (const ParamBase*)listener;
    if (Order() != 0) {
        Order()->SetScopeMute(param->mId, param->mMute);
        Order()->SetScopeVolume(param->mId, param->mVolume, 0);
        Order()->SetScopePitch(param->mId, param->mPitch);
        Order()->SetScopeLpf(param->mId, param->mLpf);
        Order()->SetScopeFxSend(param->mId, param->mFxSend);
    }
}

void SoundManager::Create() {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_10, "", "", 0) SoundManager();
    }
}

SoundManager::SoundManager()
    : mLastCoreNo(0),
      mOutputMode(nw4r::snd::OUTPUT_MODE_STEREO),
      mMasterVolume(1.0f),
      mEnabled(1),
      mStreamEnabled(1),
      m3DSoundEnabled(1),
      mMaxVolumeDistance(20.0f),
      mUnitDistance(80.0f),
      mInteriorSize(160.0f),
      mSoundFxEnabled(1),
      mSoundFx2DEnabled(0),
      mLoadBankEnabled(1),
      mCompressor(0),
      mDupLimitFrame(1),
      mMinimumVolume(0.05f),
      mRefuseSilent(1),
      mRandomPitch(0.4f),
      mNextCategory(CATEGORY_NORMAL),
      mNextOwner(0),
      mDebugLevel(0) {
    mOutputMode = AudioDevice::Order()->GetOutputMode();
    mMasterVolume = AudioDevice::Order()->GetMasterVolume();
    SetPlayerParam(PlayerParam(0));
    SetPlayerParam(PlayerParam(1));
    SetPlayerParam(PlayerParam(2));
    SetCategoryParam(CategoryParam(0));
    SetScopeParam(ScopeParam(0));
    AddMindows();
}

SoundManager::~SoundManager() {
    StopAll(0, 0);
}

void SoundManager::Start() {
    StopAll(0, 0);
    AudioDevice::Order()->mReverbEnabled = mSoundFxEnabled;
    AudioDevice::Order()->StartEffects();
    for (int i = 0; i < PLAYER_MAX; i++) {
        mPlayerParamSave[i] = mPlayerParam[i];
    }
    for (int i = 0; i < CATEGORY_MAX; i++) {
        mCategoryParamSave[i] = mCategoryParam[i];
    }
    for (int i = 0; i < SCOPE_MAX; i++) {
        mScopeParamSave[i] = mScopeParam[i];
    }
}

void SoundManager::End() {
    StopAll(0, 0);
    AudioDevice::Order()->StopEffects();
    for (int i = 0; i < PLAYER_MAX; i++) {
        mPlayerParam[i].mId = mPlayerParamSave[i].mId;
        mPlayerParam[i].mVolume = mPlayerParamSave[i].mVolume;
        mPlayerParam[i].mPitch = mPlayerParamSave[i].mPitch;
        mPlayerParam[i].mLpf = mPlayerParamSave[i].mLpf;
        mPlayerParam[i].mFxSend = mPlayerParamSave[i].mFxSend;
    }
    for (int i = 0; i < CATEGORY_MAX; i++) {
        mCategoryParam[i].mId = mCategoryParamSave[i].mId;
        mCategoryParam[i].mVolume = mCategoryParamSave[i].mVolume;
        mCategoryParam[i].mPitch = mCategoryParamSave[i].mPitch;
        mCategoryParam[i].mLpf = mCategoryParamSave[i].mLpf;
        mCategoryParam[i].mFxSend = mCategoryParamSave[i].mFxSend;
    }
    for (int i = 0; i < SCOPE_MAX; i++) {
        mScopeParam[i].mId = mScopeParamSave[i].mId;
        mScopeParam[i].mVolume = mScopeParamSave[i].mVolume;
        mScopeParam[i].mPitch = mScopeParamSave[i].mPitch;
        mScopeParam[i].mLpf = mScopeParamSave[i].mLpf;
        mScopeParam[i].mFxSend = mScopeParamSave[i].mFxSend;
    }
}

void SoundManager::Update() {
    AudioDevice::Order()->SetOutputMode((nw4r::snd::OutputMode)mOutputMode);
    AudioDevice::Order()->SetMasterVolume(mMasterVolume);
    AudioDevice::Order()->SetCompressor(mCompressor);
    mListener.mListener.SetMaxVolumeDistance(mMaxVolumeDistance);
    mListener.mListener.SetUnitDistance(mUnitDistance);
    mListener.mListener.SetInteriorSize(mInteriorSize);

    for (int i = 0; i < SOUND_MAX; i++) {
        SoundCore& core = mSounds[i];
        core.Update();
        if (!core.IsFree() && core.mRefCount <= 0 && core.mAllowSilent == 0 && core.CalcVolume() < mMinimumVolume) {
            core.mHandle.Stop(0);
        }
    }

    SoundLog* log = mSoundLogs.begin();
    while (log != mSoundLogs.end()) {
        log->mFrame++;
        // BUG: mCore is tested for 0 only below.
        log->mVolume = log->mCore->CalcVolume();
        if (log->mFrame >= 120) {
            mSoundLogs.erase(log);
        } else if (log->mCore != 0 && (log->mCore->IsFree() || log->mSoundId != log->mCore->mSoundId)) {
            mSoundLogs.erase(log);
        } else {
            ++log;
        }
    }

    if (mDebugLevel > 0 && mDebugLevel != 7) {
        AudioDevice::Order()->CreateDebugSoundNameTable();
    }
}

// Bar with the fill level of the play buffer and the position in the sound. The name is descriptive.
static void DrawPlayBuffer(SoundCore* core, float x, float y, float z, float width, float height) {
    char text[256];
    if (core->IsFree() || !core->mHandle.IsAttachedSound()) {
        return;
    }
    unsigned int color = 0x66FF8800;
    if (core->mPlayerParam != 0) {
        switch (core->mPlayerParam->mId) {
        case 0:
            color = 0x66FF8800;
            break;
        case 1:
            color = 0x660088FF;
            break;
        case 2:
            color = 0x668800FF;
            break;
        default:
            color = 0x668800FF;
            break;
        }
    }
    DrawHelper::GetInstance()->DrawD2Rect(x, y, z, width, height, 0x66888888);
    DrawHelper::GetInstance()->DrawD2Rect(x, y, z, width * core->GetPlayBufferRate(), height, color);
    sprintf(text, "%.2f%%", 100.0f * core->GetPlayBufferRate());
    DrawHelper::GetInstance()->DrawFont(x + 2.0f + 1.0f, y + 1.0f, z, height, height, text, 0xCC000000, true, 0, 0.0f,
                                        false);
    DrawHelper::GetInstance()->DrawFont(x + 2.0f, y, z, height, height, text, 0xCCFFFFFF, true, 0, 0.0f, false);
    if (core->IsPreparing()) {
        DrawHelper::GetInstance()->DrawFont(x + width + 5.0f + 1.0f, y + 1.0f, z, height, height, "Loading...",
                                            0xCC000000, true, 0, 0.0f, false);
        DrawHelper::GetInstance()->DrawFont(x + width + 5.0f, y, z, height, height, "Loading...", 0xCCFFFFFF, true, 0,
                                            0.0f, false);
    } else {
        sprintf(text, "%6d / %6d\0", core->GetPlayBufferPositionMsec(), core->GetPlayBufferEndPositionMsec());
        DrawHelper::GetInstance()->DrawFont(x + width + 5.0f + 1.0f, y + 1.0f, z, height, height, text, 0xCC000000,
                                            true, 0, 0.0f, false);
        DrawHelper::GetInstance()->DrawFont(x + width + 5.0f, y, z, height, height, text, 0xCCFFFFFF, true, 0, 0.0f,
                                            false);
    }
}

void SoundManager::DrawDebug() {
    if (DrawHelper::instance_ == 0) {
        return;
    }
    float x = 10.0f;
    float y = 20.0f;
    float z = -1000.0f;
    float size = 13.0f;
    char text[256];
    if (mDebugLevel == 1) {
        x = 10.0f;
        y = 20.0f;
        for (SoundLog* log = mSoundLogs.begin(); log != mSoundLogs.end(); ++log) {
            DrawHelper::GetInstance()->DrawFont(x, y, z, size, size, log->mText.c_str(), 0xFFFFFFFF, true, 1, 0.0f,
                                            false);
            y += size;
        }
    }
    if (mDebugLevel == 2 || mDebugLevel == 3) {
        x = 10.0f;
        y = 20.0f;
        for (int i = 0; i < SOUND_MAX; i++) {
            SoundCore& core = mSounds[i];
            if (core.IsFree()) {
                continue;
            }
            if ((core.mFlags & SoundCore::FLAG_3D) == SoundCore::FLAG_3D) {
                Vector3 position = core.mActor.GetPosition();
                sprintf(text, "[%s] Pos(%.2f, %.2f, %.2f) Vol:%.2f Pan:%.2f SPan:%.2f", core.GetName(), position.x,
                        position.y, position.z, core.CalcVolume(), core.GetPan(), core.GetSurroundPan());
            } else {
                sprintf(text, "[%s] Vol:%.2f", core.GetName(), core.CalcVolume());
            }
            DrawHelper::GetInstance()->DrawFont(x, y, z, size, size, text, 0xFFFFFFFF, true, 1, 0.0f, false);
            y += size;
        }
    }
    if (mDebugLevel == 3) {
        float fontSize = 12.0f;
        for (int i = 0; i < SOUND_MAX; i++) {
            SoundCore& core = mSounds[i];
            if (core.IsFree() || (core.mFlags & SoundCore::FLAG_3D) != SoundCore::FLAG_3D) {
                continue;
            }
            Vector3 screen = RenderManager::Order()->GetScreenPosition(core.mActor.GetPosition());
            if (screen.z < 0.0f || 1.0f < screen.z) {
                continue;
            }
            unsigned int color = 0xFF00FFFF;
            if (core.mHandle.GetRemainingFadeFrames() > 0) {
                color = 0xFFFFFF00;
            }
            if (!core.mHandle.IsAttachedSound() && core.mRefCount > 0) {
                color = 0xFFFF0000;
            }
            DrawHelper::GetInstance()->DrawLineSphere(core.mActor.GetPosition(), 2.0f, 0.0f, color);
            DrawHelper::GetInstance()->DrawFont(screen.x, screen.y, 0.0f, fontSize, fontSize, core.GetName(),
                                                0xFFFFFFFF, true, 1, 0.0f, false);
        }
    }
    if (mDebugLevel == 4 || mDebugLevel == 8) {
        x = 10.0f;
        y = 20.0f;
        float offset = 330.0f;
        float width = 60.0f;
        for (int i = 0; i < SOUND_MAX; i++) {
            SoundCore& core = mSounds[i];
            unsigned int color;
            if (core.IsFree()) {
                sprintf(text, "%02d: None\0", i);
                color = 0xCC7F7F7F;
            } else {
                int scope = core.mScopeParam != 0 ? core.mScopeParam->mId : -1;
                int category = core.mCategoryParam != 0 ? core.mCategoryParam->mId : -1;
                int player = core.mPlayerParam != 0 ? core.mPlayerParam->mId : -1;
                sprintf(text, "%02d: [%s] Vol:%.2f, Ply:%d, Ctg:%d Scp:%d\0", i, core.GetName(), core.CalcVolume(),
                        player, category, scope);
                color = 0xCCFFFFFF;
            }
            DrawHelper::GetInstance()->DrawFont(x + 1.0f, y + 1.0f, z, size, size, text, 0xCC000000, true, 1, 0.0f,
                                            false);
            DrawHelper::GetInstance()->DrawFont(x, y, z, size, size, text, color, true, 1, 0.0f, false);
            if (mDebugLevel == 8) {
                DrawPlayBuffer(&core, x + offset, y, z, width, size);
            }
            y += size;
        }
    }
    if (mDebugLevel == 5) {
        x = 10.0f;
        y = 20.0f;
        char text[256];
        unsigned int color = 0xFFFFFFFF;
        const AudioDevice* device = AudioDevice::Order();
        for (unsigned int i = 0; i < device->mGroups.size(); i++) {
            sprintf(text, "%02d: %s\0", i, device->mGroups[i].mName);
            color = 0xFFFFFFFF;
            DrawHelper::GetInstance()->DrawFont(x, y, z, size, size, text, color, true, 1, 0.0f, false);
            y += size;
        }
        sprintf(text, "Reverb:%d <- %d\0", AudioDevice::Order()->mReverbId, AudioDevice::Order()->mLastReverbId);
        DrawHelper::GetInstance()->DrawFont(x, y, z, size, size, text, color, true, 1, 0.0f, false);
    }
    if (mDebugLevel == 6 || mDebugLevel == 7) {
        x = 10.0f;
        y = 20.0f;
        float offset = 180.0f;
        float width = 60.0f;
        for (int i = 0; i < SOUND_MAX; i++) {
            SoundCore& core = mSounds[i];
            if (core.IsFree() || !core.mHandle.IsAttachedSound() ||
                (core.mFlags & SoundCore::FLAG_STREAM) != SoundCore::FLAG_STREAM) {
                continue;
            }
            if (mDebugLevel == 6) {
                sprintf(text, "[%s] Vol:%.2f", core.GetName(), core.CalcVolume());
            } else {
                sprintf(text, "[%d] Vol:%.2f", core.GetSoundId(), core.CalcVolume());
            }
            DrawHelper::GetInstance()->DrawFont(x + 1.0f, y + 1.0f, z, size, size, text, 0xCC000000, true, 1, 0.0f,
                                            false);
            DrawHelper::GetInstance()->DrawFont(x, y, z, size, size, text, 0xCCFFFFFF, true, 1, 0.0f, false);
            DrawPlayBuffer(&core, x + offset, y, z, width, size);
            y += size;
        }
    }
}

void SoundManager::StopAll(int fadeFrames, int keep) {
    ForEachSound(boost::bind(StopSound, _1, fadeFrames, keep), -1, -1, -1);
}

void SoundManager::StopCategory(int category, int fadeFrames, int keep) {
    ForEachCategorySound(boost::bind(StopSound, _1, fadeFrames, keep), category);
}

void SoundManager::SetPauseAll(int pause, unsigned int flags, int fadeFrames) {
    ForEachSound(boost::bind(SetPauseSound, _1, pause, flags, fadeFrames), -1, -1, -1);
}

void SoundManager::SetPausePlayer(int player, int pause, unsigned int flags, int fadeFrames) {
    ForEachPlayerSound(boost::bind(SetPauseSound, _1, pause, flags, fadeFrames), player);
}

void SoundManager::SetPauseCategory(int category, int pause, unsigned int flags, int fadeFrames) {
    ForEachCategorySound(boost::bind(SetPauseSound, _1, pause, flags, fadeFrames), category);
}

void SoundManager::StopOwner(const void* owner, int fadeFrames) {
    for (int i = 0; i < SOUND_MAX; i++) {
        SoundCore& core = mSounds[i];
        if (core.mHandle.IsAttachedSound() && (owner == 0 || core.mOwner == owner)) {
            core.Stop(fadeFrames);
        }
    }
}

const PlayerParam* SoundManager::GetPlayerParam(int player) const {
    return FindPlayerParam(player);
}

const CategoryParam* SoundManager::GetCategoryParam(int category) const {
    return FindCategoryParam(category);
}

inline void SoundManager::SetPlayerParam(const PlayerParam& param) {
    PlayerParam* player = FindPlayerParam(param.mId);
    if (player != 0) {
        *player = param;
        SetPlayerVolume(param.mId, param.mVolume, 0);
    }
}

void SoundManager::SetCategoryParam(const CategoryParam& param) {
    CategoryParam* category = FindCategoryParam(param.mId);
    if (category != 0) {
        *category = param;
        SetCategoryVolume(param.mId, param.mVolume, 0);
    }
}

void SoundManager::SetScopeParam(const ScopeParam& param) {
    ScopeParam* scope = GetScopeParam(param.mId);
    if (scope != 0) {
        *scope = param;
        SetScopeVolume(param.mId, param.mVolume, 0);
    }
}

inline void SoundManager::SetPlayerMute(int player, int mute) {
    PlayerParam* param = FindPlayerParam(player);
    if (param != 0) {
        param->mMute = mute;
        ForEachPlayerSound(boost::bind(UpdateVolume, _1, 0), player);
    }
}

inline void SoundManager::SetCategoryMute(int category, int mute) {
    CategoryParam* param = FindCategoryParam(category);
    if (param != 0) {
        param->mMute = mute;
        ForEachCategorySound(boost::bind(UpdateVolume, _1, 0), category);
    }
}

inline void SoundManager::SetScopeMute(int scope, int mute) {
    ScopeParam* param = GetScopeParam(scope);
    if (param != 0) {
        param->mMute = mute;
        ForEachScopeSound(boost::bind(UpdateVolume, _1, 0), scope);
    }
}

void SoundManager::SetPlayerVolume(int player, float volume, int fadeFrames) {
    PlayerParam* param = FindPlayerParam(player);
    if (param != 0) {
        param->mVolume = volume;
        ForEachPlayerSound(boost::bind(UpdateVolume, _1, fadeFrames), player);
    }
}

void SoundManager::SetCategoryVolume(int category, float volume, int fadeFrames) {
    CategoryParam* param = FindCategoryParam(category);
    if (param != 0) {
        param->mVolume = volume;
        ForEachCategorySound(boost::bind(UpdateVolume, _1, fadeFrames), category);
    }
}

void SoundManager::SetScopeVolume(int scope, float volume, int fadeFrames) {
    ScopeParam* param = GetScopeParam(scope);
    if (param != 0) {
        param->mVolume = volume;
        ForEachScopeSound(boost::bind(UpdateVolume, _1, fadeFrames), scope);
    }
}

inline void SoundManager::SetPlayerPitch(int player, float pitch) {
    PlayerParam* param = FindPlayerParam(player);
    if (param != 0) {
        param->mPitch = pitch;
        ForEachPlayerSound(boost::bind(UpdatePitch, _1, 0), player);
    }
}

inline void SoundManager::SetCategoryPitch(int category, float pitch) {
    CategoryParam* param = FindCategoryParam(category);
    if (param != 0) {
        param->mPitch = pitch;
        ForEachCategorySound(boost::bind(UpdatePitch, _1, 0), category);
    }
}

inline void SoundManager::SetScopePitch(int scope, float pitch) {
    ScopeParam* param = GetScopeParam(scope);
    if (param != 0) {
        param->mPitch = pitch;
        ForEachScopeSound(boost::bind(UpdatePitch, _1, 0), scope);
    }
}

inline void SoundManager::SetPlayerLpf(int player, float lpf) {
    PlayerParam* param = FindPlayerParam(player);
    if (param != 0) {
        param->mLpf = lpf;
        ForEachPlayerSound(boost::bind(UpdateLpf, _1, 0), player);
    }
}

inline void SoundManager::SetCategoryLpf(int category, float lpf) {
    CategoryParam* param = FindCategoryParam(category);
    if (param != 0) {
        param->mLpf = lpf;
        ForEachCategorySound(boost::bind(UpdateLpf, _1, 0), category);
    }
}

inline void SoundManager::SetScopeLpf(int scope, float lpf) {
    ScopeParam* param = GetScopeParam(scope);
    if (param != 0) {
        param->mLpf = lpf;
        ForEachScopeSound(boost::bind(UpdateLpf, _1, 0), scope);
    }
}

void SoundManager::SetPlayerFxSend(int player, float fxSend) {
    PlayerParam* param = FindPlayerParam(player);
    if (param != 0) {
        param->mFxSend = fxSend;
        ForEachPlayerSound(boost::bind(UpdateFxSend, _1), player);
    }
}

inline void SoundManager::SetCategoryFxSend(int category, float fxSend) {
    CategoryParam* param = FindCategoryParam(category);
    if (param != 0) {
        param->mFxSend = fxSend;
        ForEachCategorySound(boost::bind(UpdateFxSend, _1), category);
    }
}

inline void SoundManager::SetScopeFxSend(int scope, float fxSend) {
    ScopeParam* param = GetScopeParam(scope);
    if (param != 0) {
        param->mFxSend = fxSend;
        ForEachScopeSound(boost::bind(UpdateFxSend, _1), scope);
    }
}

int SoundManager::GetStreamSoundNum(int category, int active) const {
    const CategoryParam* param = FindCategoryParam(category);
    int count = 0;
    for (int i = 0; i < SOUND_MAX; i++) {
        const SoundCore& core = mSounds[i];
        if (core.mHandle.IsAttachedSound() && (core.mFlags & SoundCore::FLAG_STREAM) == SoundCore::FLAG_STREAM &&
            (param == 0 || core.mCategoryParam == param) &&
            (active == 0 || core.mPaused == 0)) {
            count++;
        }
    }
    return count;
}

void SoundManager::StopSoundStream(int category, int fadeFrames) {
    ForEachCategorySound(boost::bind(StopStreamSound, _1, fadeFrames), category);
}

SoundCore* SoundManager::GetEmptySoundBuffer(unsigned int sound) {
    if (!AudioDevice::Order()->IsOpen() || mEnabled == 0) {
        return 0;
    }
    if (mStreamEnabled == 0 && AudioDevice::Order()->IsStreamSound(sound)) {
        return 0;
    }
    SoundCore* core = 0;
    int index = mLastCoreNo;
    do {
        index = (index + 1) % SOUND_MAX;
        if (mSounds[index].IsFree()) {
            mLastCoreNo = index;
            core = &mSounds[index];
            break;
        }
    } while (index != mLastCoreNo);
    if (core != 0) {
        core->SetPause(0, 0xFFFFFFFF, 0);
        core->mCategoryParam = FindCategoryParam(mNextCategory);
        core->mScopeParam = GetScopeParam(mNextScope);
        core->mOwner = mNextOwner;
        core->mAllowSilent = mRefuseSilent == 0;
    }
    return core;
}

int SoundManager::CanStart(SoundCore* core, float volume) {
    if (core == 0 || !AudioDevice::Order()->IsOpen()) {
        return 0;
    }
    if (mRefuseSilent != 0) {
        if (volume < mMinimumVolume) {
            return 0;
        }
        unsigned int sound = core->mSoundId;
        if (sound != 0) {
            for (SoundLog* log = mSoundLogs.begin(); log != mSoundLogs.end(); ++log) {
                if (log->mSoundId == sound && log->mFrame <= mDupLimitFrame) {
                    if (log->mCore->mRefCount <= 0 && log->mVolume < volume) {
                        StopCore(log->mCore);
                        log->mCore = core;
                        log->mSoundId = core->mSoundId;
                        log->mFrame = 0;
                        log->mVolume = volume;
                        return 1;
                    }
                    if (log->mCore != 0 && !log->mCore->IsFree() && sound == log->mCore->mSoundId) {
                        return 0;
                    }
                }
            }
        }
    }
    return 1;
}

void SoundManager::ForEachPlayerSound(Function function, int player) {
    if (!function) {
        return;
    }
    const PlayerParam* param = FindPlayerParam(player);
    for (int i = 0; i < SOUND_MAX; i++) {
        SoundCore& core = mSounds[i];
        if (core.mHandle.IsAttachedSound() && (param == 0 || core.mPlayerParam == param)) {
            function(core);
        }
    }
}

void SoundManager::ForEachCategorySound(Function function, int category) {
    if (!function) {
        return;
    }
    const CategoryParam* param = FindCategoryParam(category);
    for (int i = 0; i < SOUND_MAX; i++) {
        SoundCore& core = mSounds[i];
        if (core.mHandle.IsAttachedSound() && (param == 0 || core.mCategoryParam == param)) {
            function(core);
        }
    }
}

void SoundManager::ForEachScopeSound(Function function, int scope) {
    if (!function) {
        return;
    }
    const ScopeParam* param = GetScopeParam(scope);
    for (int i = 0; i < SOUND_MAX; i++) {
        SoundCore& core = mSounds[i];
        if (core.mHandle.IsAttachedSound() && (param == 0 || core.mScopeParam == param)) {
            function(core);
        }
    }
}

void SoundManager::ForEachSound(Function function, int player, int category, int scope) {
    if (!function) {
        return;
    }
    const PlayerParam* playerParam = FindPlayerParam(player);
    const CategoryParam* categoryParam = FindCategoryParam(category);
    const ScopeParam* scopeParam = GetScopeParam(scope);
    for (int i = 0; i < SOUND_MAX; i++) {
        SoundCore& core = mSounds[i];
        if (core.mHandle.IsAttachedSound() && (playerParam == 0 || core.mPlayerParam == playerParam) &&
            (categoryParam == 0 || core.mCategoryParam == categoryParam) &&
            (scopeParam == 0 || core.mScopeParam == scopeParam)) {
            function(core);
        }
    }
}

void SoundManager::AddMindows() {
    MindowsFolder* sound = mMindows.CreateFolder("Sound");
    sound->AddBool("Enabled", &mEnabled, 0, 0);
    sound->AddBool("StreamEnabled", &mStreamEnabled, 0, 0);
    sound->AddInt("DebugLevel", &mDebugLevel, 0, 99, 1, 0, 0);
    sound->AddInt("OutputMode", &mOutputMode, 0, 3, 1, 0, 0);
    sound->AddFloat("MasterVolume", &mMasterVolume, 0.0f, 2.0f, 0.1f, 0, 0);

    MindowsFolder* players = sound->AddFolder("PlayerParam");
    for (int i = 0; i < PLAYER_MAX; i++) {
        char name[32];
        sprintf(name, "Player %d\0", i);
        MindowsFolder* folder = players->AddFolder(name);
        folder->AddBool("Mute", &mPlayerParam[i].mMute, OnChangePlayerParam, &mPlayerParam[i]);
        folder->AddFloat("Volume", &mPlayerParam[i].mVolume, 0.0f, 2.0f, 0.1f, OnChangePlayerParam, &mPlayerParam[i]);
        folder->AddFloat("Pitch", &mPlayerParam[i].mPitch, 0.1f, 10.0f, 0.1f, OnChangePlayerParam, &mPlayerParam[i]);
        folder->AddFloat("LPF", &mPlayerParam[i].mLpf, 0.0f, 1.0f, 0.1f, OnChangePlayerParam, &mPlayerParam[i]);
        folder->AddFloat("FxSendA", &mPlayerParam[i].mFxSend, 0.0f, 1.0f, 0.1f, OnChangePlayerParam, &mPlayerParam[i]);
    }

    MindowsFolder* categories = sound->AddFolder("CategoryParam");
    for (int i = 0; i < CATEGORY_MAX; i++) {
        char name[32];
        sprintf(name, "Category %d\0", i);
        MindowsFolder* folder = categories->AddFolder(name);
        folder->AddBool("Mute", &mCategoryParam[i].mMute, OnChangeCategoryParam, &mCategoryParam[i]);
        folder->AddFloat("Volume", &mCategoryParam[i].mVolume, 0.0f, 2.0f, 0.1f, OnChangeCategoryParam,
                         &mCategoryParam[i]);
        folder->AddFloat("Pitch", &mCategoryParam[i].mPitch, 0.1f, 10.0f, 0.1f, OnChangeCategoryParam,
                         &mCategoryParam[i]);
        folder->AddFloat("LPF", &mCategoryParam[i].mLpf, 0.0f, 1.0f, 0.1f, OnChangeCategoryParam, &mCategoryParam[i]);
        folder->AddFloat("FxSendA", &mCategoryParam[i].mFxSend, 0.0f, 1.0f, 0.1f, OnChangeCategoryParam,
                         &mCategoryParam[i]);
    }

    MindowsFolder* scopes = sound->AddFolder("ScopeParam");
    for (int i = 0; i < SCOPE_MAX; i++) {
        char name[32];
        sprintf(name, "Scope %d\0", i);
        MindowsFolder* folder = scopes->AddFolder(name);
        folder->AddBool("Mute", &mScopeParam[i].mMute, OnChangeScopeParam, &mScopeParam[i]);
        folder->AddFloat("Volume", &mScopeParam[i].mVolume, 0.0f, 2.0f, 0.1f, OnChangeScopeParam, &mScopeParam[i]);
        folder->AddFloat("Pitch", &mScopeParam[i].mPitch, 0.1f, 10.0f, 0.1f, OnChangeScopeParam, &mScopeParam[i]);
        folder->AddFloat("LPF", &mScopeParam[i].mLpf, 0.0f, 1.0f, 0.1f, OnChangeScopeParam, &mScopeParam[i]);
        folder->AddFloat("FxSendA", &mScopeParam[i].mFxSend, 0.0f, 1.0f, 0.1f, OnChangeScopeParam, &mScopeParam[i]);
    }

    MindowsFolder* sound3d = sound->AddFolder("3DSound");
    sound3d->AddBool("Enabled", &m3DSoundEnabled, 0, 0);
    sound3d->AddFloat("MaxVolumeDistance", &mMaxVolumeDistance, 0.0f, 9999.0f, 1.0f, 0, 0);
    sound3d->AddFloat("UnitDistance", &mUnitDistance, 0.0f, 9999.0f, 1.0f, 0, 0);
    sound3d->AddFloat("InteriorSize", &mInteriorSize, 0.0f, 9999.0f, 1.0f, 0, 0);

    MindowsFolder* soundFx = sound->AddFolder("SoundFx");
    soundFx->AddBool("Enabled", &mSoundFxEnabled, 0, 0);
    soundFx->AddBool("2D Enabled", &mSoundFx2DEnabled, 0, 0);

    sound->AddBool("Compressor", &mCompressor, 0, 0);
    sound->AddInt("DupLimitFrame", &mDupLimitFrame, -1, 30, 1, 0, 0);
    sound->AddFloat("MinimumVolume", &mMinimumVolume, 0.0f, 2.0f, 0.05f, 0, 0);
    sound->AddFloat("RandomPitch", &mRandomPitch, 0.0f, 2.0f, 0.1f, 0, 0);
}

void SoundManager::AddLog(SoundCore* core, float volume) {
    if (mSoundLogs.full() || core == 0) {
        return;
    }
    char text[256];
    if (mDebugLevel > 0) {
        if ((core->mFlags & SoundCore::FLAG_3D) == SoundCore::FLAG_3D) {
            Vector3 position = core->mActor.GetPosition();
            sprintf(text, "[%s] Pos(%.2f, %.2f, %.2f) Vol:%.2f Pan:%.2f SPan:%.2f", core->GetName(), position.x,
                    position.y, position.z, volume, core->GetPan(), core->GetSurroundPan());
        } else {
            sprintf(text, "[%s]\0", core->GetName());
        }
    } else {
        text[0] = '\0';
    }
    for (SoundLog* log = mSoundLogs.begin(); log != mSoundLogs.end(); ++log) {
        if (log->mSoundId == core->mSoundId) {
            log->mText = text;
            log->mFrame = 0;
            log->mVolume = volume;
            return;
        }
    }
    SoundLog log;
    log.mText = text;
    log.mSoundId = core->mSoundId;
    log.mFrame = 0;
    log.mVolume = volume;
    log.mCore = core;
    mSoundLogs.push_back(log);
}

}  // namespace atn
