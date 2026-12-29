// The name of the file is descriptive.
#include "Event/Manager.h"
#include "GameSoundControl.h"
#include "GameTask.h"
#include "GameVoice.h"
#include "SoundStreamLimit.h"
#include "atn/AudioDevice.h"
#include "atn/SoundManager.h"

int CanPlaySound(const char* name, int category, int active) {
    if (name == 0) {
        return 1;
    }
    if (atn::AudioDevice::instance_ == 0 || atn::SoundManager::instance_ == 0) {
        return 1;
    }
    if ((GameTask::instance_ == 0 || GameTask::instance_->GetCurrentMap() == 0) &&
        (Event::Manager::s_Instance == 0 || Event::Manager::s_Instance->GetCurrentSequence() == 0)) {
        return 1;
    }
    unsigned int sound = atn::AudioDevice::instance_->GetSoundId(name);
    if (sound == 0 || !atn::AudioDevice::instance_->IsStreamSound(sound)) {
        return 1;
    }

    int num[9];
    for (int i = 0; i < 9; i++) {
        if (i == atn::SoundManager::CATEGORY_BGM) {
            num[i] = atn::SoundManager::instance_->GetStreamSoundNum(i, 1);
        } else {
            num[i] = atn::SoundManager::instance_->GetStreamSoundNum(i, 0);
        }
    }

    if (IsTownLikeMap(0, 0, 0) == 0) {
        switch (category) {
            case atn::SoundManager::CATEGORY_BGM:
                if (num[atn::SoundManager::CATEGORY_BGM] > 1) {
                    return 0;
                }
                if (num[atn::SoundManager::CATEGORY_BGM] == 1) {
                    if (active != 1) {
                        return 0;
                    }
                    if (num[atn::SoundManager::CATEGORY_ENV] + num[atn::SoundManager::CATEGORY_GIMMICK] +
                        num[atn::SoundManager::CATEGORY_EVENT] > 1) {
                        return 0;
                    }
                }
                break;
            case atn::SoundManager::CATEGORY_ENV:
                if (num[atn::SoundManager::CATEGORY_ENV] > 1) {
                    return 0;
                }
                if (num[atn::SoundManager::CATEGORY_ENV] == 1) {
                    if (active != 1) {
                        return 0;
                    }
                    if (num[atn::SoundManager::CATEGORY_BGM] + num[atn::SoundManager::CATEGORY_GIMMICK] +
                        num[atn::SoundManager::CATEGORY_EVENT] > 1) {
                        return 0;
                    }
                }
                break;
            case atn::SoundManager::CATEGORY_EVENT:
                if (num[atn::SoundManager::CATEGORY_EVENT] + num[atn::SoundManager::CATEGORY_EVENT_MULTI] +
                    num[atn::SoundManager::CATEGORY_GIMMICK] > 1) {
                    return 0;
                }
                break;
            case atn::SoundManager::CATEGORY_EVENT_MULTI:
            case atn::SoundManager::CATEGORY_GIMMICK:
                if (num[atn::SoundManager::CATEGORY_EVENT] + num[atn::SoundManager::CATEGORY_EVENT_MULTI] +
                    num[atn::SoundManager::CATEGORY_GIMMICK] > 0) {
                    if (category == atn::SoundManager::CATEGORY_EVENT_MULTI) {
                        atn::SoundManager::instance_->StopSoundStream(atn::SoundManager::CATEGORY_EVENT, 0);
                        atn::SoundManager::instance_->StopSoundStream(atn::SoundManager::CATEGORY_EVENT_MULTI, 0);
                        atn::SoundManager::instance_->StopSoundStream(atn::SoundManager::CATEGORY_GIMMICK, 0);
                    } else {
                        return 0;
                    }
                }
                break;
            case atn::SoundManager::CATEGORY_VOICE:
                if (num[atn::SoundManager::CATEGORY_VOICE] >= GameVoice::GetMax()) {
                    return 0;
                }
                break;
        }
    } else {
        switch (category) {
            case atn::SoundManager::CATEGORY_BGM:
                if (num[atn::SoundManager::CATEGORY_BGM] > 0) {
                    return 0;
                }
                if (num[atn::SoundManager::CATEGORY_ENV] > 1) {
                    return 0;
                }
                break;
            case atn::SoundManager::CATEGORY_ENV:
                if (num[atn::SoundManager::CATEGORY_ENV] + num[atn::SoundManager::CATEGORY_BGM] > 1) {
                    return 0;
                }
                if (num[atn::SoundManager::CATEGORY_ENV] == 1 && active != 1) {
                    return 0;
                }
                break;
            case atn::SoundManager::CATEGORY_VOICE:
                if (num[atn::SoundManager::CATEGORY_VOICE] > GameVoice::GetMax()) {
                    return 0;
                }
                break;
        }
    }
    return 1;
}
