#include "atn/SE.h"

#include "atn/AudioDevice.h"
#include "atn/SoundCore.h"
#include "atn/SoundManager.h"
#include "atn/StringUtil.h"

namespace atn {
namespace SE {

int LoadBank(const char* name) {
    if (AudioDevice::instance_->HasGroup(name) && SoundManager::instance_ != 0 &&
        SoundManager::instance_->mLoadBankEnabled != 0) {
        return AudioDevice::instance_->LoadBank(name);
    }
    return 0;
}

int IsLoadingBank(const char* name) {
    return AudioDevice::instance_->IsLoadingBank(name);
}

int IsLoadedBank(const char* name) {
    return AudioDevice::instance_->IsLoadedBank(name);
}

void ReleaseBank(const char* name) {
    if (AudioDevice::instance_->HasGroup(name)) {
        AudioDevice::instance_->ReleaseBank(name);
    }
}

void ReleaseBankAll() {
    AudioDevice::instance_->ReleaseBankAll();
}

int LoadExtraBank(const char* name) {
    if (AudioDevice::instance_->HasGroup(name)) {
        return AudioDevice::instance_->LoadOneFileSync(name);
    }
    return 0;
}

int IsLoadingExtraBank() {
    return AudioDevice::instance_->IsLoadingOneFile();
}

void ReleaseExtraBank() {
    AudioDevice::instance_->ReleaseOneFile();
}

SoundHandle Play(const char* name, float volume, int startOffset, int player) {
    SoundHandle handle;
    if (!AudioDevice::instance_->IsOpen() || SoundManager::instance_ == 0 || !IsNotEmpty(name)) {
        return handle;
    }
    // BUG: player is not used. The voices of GameVoice give 2 and get the parameters of the effects.
    return Play(AudioDevice::instance_->GetSoundId(name), volume, startOffset, -1);
}

SoundHandle Play(unsigned int sound, float volume, int startOffset, int player) {
    SoundHandle handle;
    if (AudioDevice::instance_->IsOpen() && SoundManager::instance_ != 0) {
        if (sound == 0) {
            return handle;
        }
        SoundCore* core = SoundManager::instance_->GetEmptySoundBuffer(sound);
        if (core == 0) {
            return handle;
        }
        core->mPlayerParam = SoundManager::instance_->GetPlayerParam(player >= 0 ? player : 1);
        core->SetStartOffset(startOffset);
        core->StartSound(sound);
        core->SetVolume(volume, 0);
        if (SoundManager::instance_->mSoundFx2DEnabled != 0) {
            core->SetFxSend(1.0f, 1.0f, 1.0f);
        } else {
            core->SetFxSend(0.0f, 0.0f, 0.0f);
        }
        float level = AudioDevice::instance_->CalcVolume(core);
        if (SoundManager::instance_->CanStart(core, level) == 0) {
            core->mHandle.Stop(0);
            return handle;
        }
        SoundManager::instance_->AddLog(core, level);
        handle.Set(core);
    }
    return handle;
}

SoundHandle Play(const char* name, const Vector3& position, float volume, int startOffset, int player) {
    SoundHandle handle;
    if (AudioDevice::instance_->IsOpen() && SoundManager::instance_ != 0) {
        if (!IsNotEmpty(name)) {
            return handle;
        }
        SoundCore* core = SoundManager::instance_->GetEmptySoundBuffer(AudioDevice::instance_->GetSoundId(name));
        if (core == 0) {
            return handle;
        }
        core->mPlayerParam = SoundManager::instance_->GetPlayerParam(player >= 0 ? player : 1);
        core->SetStartOffset(startOffset);
        if (SoundManager::instance_->m3DSoundEnabled != 0) {
            core->StartSound(name, position);
        } else {
            core->StartSound(name);
        }
        core->SetVolume(volume, 0);
        core->SetFxSend(1.0f, 1.0f, 1.0f);
        if (AudioDevice::instance_->IsFxSendOff(name) != 0) {
            core->SetFxSend(0.0f, 0.0f, 0.0f);
        }
        float level = AudioDevice::instance_->CalcVolume(core);
        if (SoundManager::instance_->CanStart(core, level) == 0) {
            core->mHandle.Stop(0);
            return handle;
        }
        SoundManager::instance_->AddLog(core, level);
        handle.Set(core);
    }
    return handle;
}

}  // namespace SE
}  // namespace atn
