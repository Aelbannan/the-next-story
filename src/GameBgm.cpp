#include "GameBgm.h"

#include "Config.h"
#include "EnvSeManager.h"
#include "GameSoundControl.h"
#include "GameTask.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "SoundStreamLimit.h"
#include "MP/Manager2.h"
#include "atn/AudioDevice.h"
#include "atn/MemoryManager.h"
#include "atn/SoundCore.h"
#include "atn/SoundManager.h"
#include "atn/StringUtil.h"
#include "db/BgmIdTable.h"

// Numbers of the music for the numbers 1 to 6 of ChangeBgm (0x8074DFD0). The name is descriptive.
static const int sBgmNumbers[7] = {0, 101, 201, 3, 4, 301, 6};

// 0x8037C71C, name descriptive: name of the music.
// Some numbers are replaced while Config::mIsChristmas is set and in the later chapters.
static const char* GetMusicName(int number) {
    const char* name = GetBgmName(number);
    if (Config::instance_->mIsChristmas) {
        switch (number) {
        case 101:
        case 102:
        case 105:
        case 108:
        case 109:
        case 401:
            name = GetBgmName(9991);
            break;
        case 104:
        case 106:
        case 107:
        case 201:
            name = GetBgmName(9994);
            break;
        }
    }
    if (GameTask::instance_) {
        int chapterNo = GameTask::instance_->GetChapterNo();
        if (0 <= chapterNo && chapterNo < 400000) {
            if (number == 401) {
                name = GetBgmName(402);
            }
        }
        if (400000 <= chapterNo && chapterNo < 600000) {
            if (number == 401) {
                name = GetBgmName(403);
            }
        }
        if (chapterNo >= 600000) {
            if (GameTask::instance_->GetCurrentMap() &&
                GameTask::instance_->GetCurrentMap()->GetMapType() == MapTask::MAP_TYPE_TOWN) {
                if (number == 401 || number == 501) {
                    name = GetBgmName(404);
                }
            } else if (number == 401 || number == 501) {
                name = GetBgmName(1262);
            }
        }
    }
    return name;
}

GameBgm* GameBgm::instance_;

GameBgm* GameBgm::SetTask(atn::Task* parent) {
    if (parent != 0 && instance_ == 0) {
        instance_ = new (MEMORY_TAG_10, "", "", 0) GameBgm(parent);
    }
    return instance_;
}

GameBgm::GameBgm(atn::Task* parent)
    : atn::Task(parent), mState(0), mPlayerIndex(1), mIsRequested(0), mHasNext(0), mSwapPlayers(0),
      mPreviousVolume(0.0f) {
    for (unsigned int i = 0; i < 2; i++) {
        mActivePlayers[(i + 1) % 2] = &mPlayers[i];
    }
}

GameBgm::~GameBgm() {
    for (int i = 0; i < 2; i++) {
        mPlayers[i].Stop(0);
        mPlayers[i].mHandle.Release();
    }
    instance_ = 0;
}

bool GameBgm::Query() {
    if (IsChildTaskAllQueried()) {
        mState = STATE_SILENT;
        return true;
    }
    return false;
}

inline void GameBgm::StopPlayer(atn::Bgm* player, int frame) {
    if (player == 0) {
        return;
    }
    if (GameSoundControl::instance_ != 0 && player->mHandle.GetCore() != 0 && player->HasFlag(1)) {
        int position = player->mHandle.GetCore()->GetPlayBufferPositionMsec() + frame * 1000 / 30;
        if (position > player->mHandle.GetCore()->GetPlayBufferEndPositionMsec()) {
            position -= player->mHandle.GetCore()->GetPlayBufferEndPositionMsec();
        }
        GameSoundControl::GetInstance()->SaveBgmPosition(player->mHandle.GetSoundId(), position);
    }
    player->Stop(frame);
}

void GameBgm::Execute() {
    if (mHasNext != 0 && (mState == STATE_PLAYING || mState == STATE_SILENT)) {
        mHasNext = 0;
        mSwapPlayers = 1;
        mState = STATE_START;
    }
    if (mState == STATE_START) {
        if (mSwapPlayers != 0) {
            mSwapPlayers = 0;
            mActivePlayers[1] = &mPlayers[mPlayerIndex];
            mPlayerIndex = (mPlayerIndex + 1) % 2;
            mActivePlayers[0] = &mPlayers[mPlayerIndex];
            mPrevious = mCurrent;
            mCurrent = mNext;
        }
        if (mCurrent.mCrossFade != 0) {
            if (CanPlaySound(mCurrent.mName, atn::SoundManager::CATEGORY_BGM, 1) != 0) {
                mActivePlayers[0]->mFlags |= mCurrent.mKeepsPosition != 0;
                LoadBgm(mActivePlayers[0], mCurrent.mName);
                mState = STATE_LOADING;
            }
        } else {
            if (mCurrent.mNumber <= 0 && EnvSeManager::instance_ != 0 &&
                EnvSeManager::instance_->mStreamStopFlags != 0) {
                EnvSeManager::instance_->SetStreamStopFlags(1, 2, mCurrent.mFrame);
            }
            bool changing = false;
            if (EnvSeManager::instance_ != 0 && EnvSeManager::instance_->mAreaId > 0 &&
                EnvSeManager::instance_->IsMusicChanging()) {
                changing = true;
            }
            if (changing) {
                return;
            }
            StopPlayer(mActivePlayers[1], mCurrent.mFrame);
            if (mActivePlayers[1]->HasFlag(1)) {
                mActivePlayers[1]->ClearFlag(1);
            }
            mState = STATE_FADE_OUT;
            if (mCurrent.mNumber <= 0 && IsTownLikeMap(0, 0, 0) == 0 &&
                (IsEnvSeKeptMap(0, 0, 0) != 0 || mPrevious.mNumber == 103) && MP::Manager2::instance_ == 0 &&
                EnvSeManager::instance_ != 0 && EnvSeManager::instance_->mIsVolumeReduced != 0) {
                EnvSeManager::instance_->RestoreVolumeNow(mCurrent.mFrame);
            }
        }
    } else if (mState == STATE_LOADING) {
        if (mActivePlayers[0]->IsPreparing() == 0 && mIsRequested != 0) {
            mActivePlayers[0]->Start(mCurrent.mVolume, mCurrent.mFrame);
            if (mCurrent.mCrossFade != 0) {
                StopPlayer(mActivePlayers[1], mCurrent.mFrame > 15 ? mCurrent.mFrame : 15);
                if (mActivePlayers[1]->HasFlag(1)) {
                    mActivePlayers[1]->ClearFlag(1);
                }
                mState = STATE_CROSS_FADE;
            } else {
                mState = STATE_FADE_IN;
            }
            if (EnvSeManager::instance_ != 0 && mCurrent.mNumber > 0) {
                if (IsTownLikeMap(0, 0, 0) != 0 || (IsEnvSeKeptMap(0, 0, 0) == 0 && mCurrent.mNumber != 103) ||
                    MP::Manager2::instance_ != 0) {
                    EnvSeManager::instance_->SetStreamStopFlags(0, 2, mCurrent.mFrame);
                } else {
                    EnvSeManager::instance_->SetStreamStopFlags(1, 2, mCurrent.mFrame);
                    if (EnvSeManager::instance_->mIsVolumeReduced == 0) {
                        EnvSeManager::instance_->ReduceVolumeNow(mCurrent.mFrame);
                    }
                }
            }
        }
    } else if (mState == STATE_FADE_OUT) {
        if (mActivePlayers[1]->mHandle.IsFading() == 0) {
            mActivePlayers[1]->mHandle.Release();
            if (mCurrent.mNumber > 0) {
                const char* name = mCurrent.mName;
                if (CanPlaySound(name, atn::SoundManager::CATEGORY_BGM, 1) != 0) {
                    mActivePlayers[0]->mFlags |= mCurrent.mKeepsPosition != 0;
                    LoadBgm(mActivePlayers[0], name);
                    mState = STATE_LOADING;
                }
            } else {
                mState = STATE_SILENT;
            }
        }
    } else if (mState == STATE_FADE_IN) {
        if (mActivePlayers[0]->mHandle.IsFading() == 0) {
            mState = STATE_PLAYING;
        }
    } else if (mState == STATE_CROSS_FADE) {
        if (mActivePlayers[0]->mHandle.IsFading() == 0 && mActivePlayers[1]->mHandle.IsFading() == 0) {
            mActivePlayers[1]->mHandle.Release();
            mState = STATE_PLAYING;
        }
    } else if (mState == STATE_PLAYING) {
        if (mActivePlayers[0]->mHandle.IsAttachedSound() == 0) {
            ChangeBgm(0, 1.0f, 0, 0, 0);
            mIsRequested = 0;
        }
        if (EnvSeManager::instance_ != 0) {
            if (IsTownLikeMap(0, 0, 0) != 0 || (IsEnvSeKeptMap(0, 0, 0) == 0 && mCurrent.mNumber != 103) ||
                MP::Manager2::instance_ != 0) {
                if (EnvSeManager::instance_->mStreamStopFlags == 0) {
                    EnvSeManager::instance_->SetStreamStopFlags(0, 2, mCurrent.mFrame);
                }
            } else if (EnvSeManager::instance_->mStreamStopFlags != 0) {
                EnvSeManager::instance_->SetStreamStopFlags(1, 2, mCurrent.mFrame);
                if (EnvSeManager::instance_->mIsVolumeReduced == 0) {
                    EnvSeManager::instance_->ReduceVolumeNow(mCurrent.mFrame);
                }
            }
        }
    }
}

void GameBgm::LoadBgm(atn::Bgm* player, const char* name) {
    if (player != 0) {
        int previous;
        int startTime = 0;
        if (mCurrent.mStartTime > 0) {
            startTime = mCurrent.mStartTime;
        }
        unsigned int sound = atn::AudioDevice::Order()->GetSoundId(name);
        if (GameSoundControl::instance_ != 0 && player->HasFlag(1)) {
            startTime = GameSoundControl::instance_->GetBgmPosition(sound);
            if (startTime < 0) {
                startTime = 0;
            }
        }
        previous = atn::SoundManager::instance_->mNextScope;
        atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_BGM;
        atn::SoundManager::instance_->mNextScope = atn::SoundManager::SCOPE_GAME;
        atn::SoundManager::instance_->mRefuseSilent = 0;
        player->Load(name, startTime);
        atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_NORMAL;
        atn::SoundManager::instance_->mNextScope = previous;
        atn::SoundManager::instance_->mRefuseSilent = 1;
    }
}

bool GameBgm::IsPaused() const {
    if (mActivePlayers[0] != 0 && mActivePlayers[0]->mHandle.IsAttachedSound() != 0 &&
        mActivePlayers[0]->mHandle.IsPaused() != 0) {
        return true;
    }
    if (mActivePlayers[1] != 0 && mActivePlayers[1]->mHandle.IsAttachedSound() != 0 &&
        mActivePlayers[1]->mHandle.IsPaused() != 0) {
        return true;
    }
    return false;
}

void GameBgm::SetPause(int pause, unsigned int flags, int fadeFrames) {
    if (mActivePlayers[0] != 0 && mActivePlayers[0]->mHandle.IsAttachedSound() != 0) {
        mActivePlayers[0]->mHandle.SetPause(pause, flags, fadeFrames);
    }
    if (mActivePlayers[1] != 0 && mActivePlayers[1]->mHandle.IsAttachedSound() != 0) {
        mActivePlayers[1]->mHandle.SetPause(pause, flags, fadeFrames);
    }
}

void GameBgm::SetVolume(float volume, int frame) {
    mPreviousVolume = mCurrent.mVolume;
    mCurrent.mVolume = volume;
    if (mActivePlayers[0] != 0) {
        mActivePlayers[0]->mHandle.SetVolume(volume, frame);
    }
}

int GameBgm::ChangeBgm(int number, float volume, int frame, int crossFade, int startTime) {
    if (0 < number && number <= 6) {
        number = sBgmNumbers[number];
    }
    unsigned int current = 0;
    unsigned int next = 0;
    if (atn::AudioDevice::Order() != 0 && atn::SoundManager::instance_ != 0) {
        if (atn::IsNotEmpty(mCurrent.mName)) {
            current = atn::AudioDevice::Order()->GetSoundId(mCurrent.mName);
        }
        if (atn::IsNotEmpty(GetMusicName(number))) {
            next = atn::AudioDevice::Order()->GetSoundId(GetMusicName(number));
        }
    }
    if (current != next) {
        mNext.mNumber = number;
        mNext.mName = GetMusicName(number);
        mNext.mVolume = volume;
        mNext.mFrame = frame;
        mNext.mStartTime = startTime;
        mNext.mCrossFade = crossFade;
        if (number <= 0 || IsTownLikeMap(0, 0, 0) != 0) {
            mNext.mCrossFade = 0;
        }
        mNext.mKeepsPosition = KeepsBgmPosition(number);
        mIsRequested = 1;
        mHasNext = 1;
        return 1;
    }
    mCurrent.mNumber = number;
    mCurrent.mVolume = volume;
    mCurrent.mFrame = frame;
    SetVolume(volume, frame);
    mHasNext = 0;
    return 0;
}

void GameBgm::StopTownBgm(int mapType, int mapId, int mapSubId) {
    if (GameTask::instance_ == 0 || GameTask::instance_->GetCurrentMap() == 0) {
        return;
    }
    if (mHasNext == 0 && mCurrent.mNumber > 0) {
        MapTask* map = GameTask::instance_->GetCurrentMap();
        if (mapType == map->GetMapType() && mapId == map->GetMapId()) {
            return;
        }
        if (mHasNext == 0 && (mCurrent.mNumber == 401 || mCurrent.mNumber == 501)) {
            ChangeBgm(0, 1.0f, 45, 1, 0);
        }
    }
}

void GameBgm::LoadFromFlags() {
    if (GameTask::instance_ == 0 || GameTask::instance_->GetCurrentScene() == 0) {
        return;
    }
    int number = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SAVED_BGM_NO);
    float volume = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SAVED_BGM_VOLUME) / 100.0f;
    if (number > 0) {
        ChangeBgm(number, volume, 60, 1, 0);
    }
}

void GameBgm::SaveToFlags() {
    if (GameTask::instance_ == 0 || GameTask::instance_->GetCurrentScene() == 0) {
        return;
    }
    int number = 0;
    float volume = 1.0f;
    if (GameTask::instance_->GetCurrentScene()->mBgmBox == 0) {
        if (mHasNext != 0) {
            number = mNext.mNumber;
            volume = mNext.mVolume;
        } else {
            number = mCurrent.mNumber;
            volume = mCurrent.mVolume;
        }
    }
    GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_SAVED_BGM_NO, number, 0);
    GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_SAVED_BGM_VOLUME, 100.0f * volume, 0);
}
