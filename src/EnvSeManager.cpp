#include "EnvSeManager.h"

#include "Config.h"
#include "EnvSeBase.h"
#include "EnvSeBox.h"
#include "EnvSeGlobal.h"
#include "EnvSeLine.h"
#include "EnvSePoint.h"
#include "EnvSeSphere.h"
#include "GameTask.h"
#include "GameVoice.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "atn/MathConstant.h"
#include "SoundStreamLimit.h"
#include "atn/AudioDevice.h"
#include "atn/ColliUtil.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/SoundManager.h"
#include "atn/Sphere.h"
#include "db/MapEnvSe.h"

#include <stdio.h>
#include <stdlib.h>

EnvSeManager* EnvSeManager::instance_;

EnvSeManager* EnvSeManager::SetTask(atn::Task* parent) {
    if (parent != 0 && instance_ == 0) {
        instance_ = new (MEMORY_TAG_12, "", "", 0) EnvSeManager(parent);
    }
    return instance_;
}

EnvSeManager::EnvSeManager(atn::Task* parent)
    : atn::Task(parent),
      mState(STATE_NONE),
      mAreaState(0),
      mPrevAreaState(0),
      mMusicWaitFrame(0),
      mSoundStopFlags(0),
      mMusicStopFlags(0),
      mStreamStopFlags(0),
      mAreaId(0),
      mPreviousAreaId(0),
      mCurrentPlayer(0),
      mNextPlayer(0),
      mNextPlayerIndex(0),
      mMusicState(MUSIC_NONE),
      mVolume(1.0f),
      mNormalVolume(1.0f),
      mIsVolumeReduced(0),
      mReduceVolume(0.35f),
      mIsLoadingSoundStarted(0),
      mIsLoadingSoundStopping(0),
      mLoadingEnvSe(0),
      mDebugLevel(0),
      mFolder(0) {
    mFolder = mMindows.CreateFolder("EnvSE");
    if (mFolder != 0) {
        mFolder->AddInt("DebugLevel", &mDebugLevel, 0, 99, 1, 0, 0);
        mFolder->AddFloat("ReduceVolume", &mReduceVolume, 0.0f, 2.0f, 0.1f, 0, 0);
    }
    for (unsigned int i = 0; i < 2; i++) {
        mPlayers[i].mPlayer = 1;
    }
    SwapPlayers();
}

EnvSeManager::~EnvSeManager() {
    for (unsigned int i = 0; i < mSounds.size(); i++) {
        mSounds[i].mSound.Stop(0, 0);
    }
    for (unsigned int i = 0; i < 2; i++) {
        mPlayers[i].Stop(0);
    }
    mSounds.Destroy();
    mAreas.Destroy();
    instance_ = 0;
}

bool EnvSeManager::Query() {
    int ready = IsChildTaskAllQueried();
    return ready != 0;
}

void EnvSeManager::Execute() {
    if (mIsLoadingSoundStopping != 0 && !mLoadingSound.IsAttachedSound()) {
        mLoadingSound.Release();
        atn::SE::ReleaseExtraBank();
        mIsLoadingSoundStopping = 0;
    }
    UpdateArea();
    UpdateBgm();
}

void EnvSeManager::Draw() {
    if (mDebugLevel > 0) {
        for (unsigned int i = 0; i < mAreas.size(); i++) {
            EnvSeArea& area = mAreas[i];
            int current = mAreaId == area.mId;
            atn::DrawHelper::instance_->DrawBox(atn::constant::VEC3_ZERO, area.mBox.mHalfSize, 0.0f,
                                                current ? 0xFFFF80FF : 0xFF7F407F, &area.mBox.mMatrix);
            atn::Vector3 screen =
                atn::RenderManager::instance_->GetScreenPosition(area.mBox.mMatrix.GetTranslation());
            if (0.0f < screen.z && screen.z < 1.0f) {
                char text[0x100];
                sprintf(text, "Area[%d] %s\0", area.mId, area.mParam.mName);
                atn::DrawHelper::instance_->DrawFont(screen.x, screen.y, 0.0f, 12.0f, 12.0f, text,
                                                     current ? 0xFFFFFFFF : 0xFF7F7F7F, true, 1, 0.0f, false);
            }
        }
    }
}

bool EnvSeManager::IsLoading() {
    if (mState == STATE_LOADING_FILE) {
        if (mFile.IsLoading()) {
            return true;
        }
        ReadEnvSeFile();
        mFile.Release();
        mState = STATE_LOADING_TASKS;
        return true;
    }
    if (mState == STATE_LOADING_TASKS) {
        if (!IsChildTaskAllQueried()) {
            return true;
        }
        mState = STATE_READY;
        return false;
    }
    return false;
}

void EnvSeManager::Start() {
    if (mMusicWaitFrame <= 0) {
        mState = STATE_RUNNING;
        for (unsigned int i = 0; i < mSounds.size(); i++) {
            if (mSounds[i].mTask != 0) {
                mSounds[i].mTask->SetTaskPause(0);
            }
        }
        mAreaState = 1;
    }
}

void EnvSeManager::FadeOutAll() {
    mState = STATE_FADED_OUT;
    for (unsigned int i = 0; i < mSounds.size(); i++) {
        Stop(i, 60);
    }
    mAreaState = 0;
    SetAreaId(-1);
    if (Config::instance_->mKeepEnvMusic == 0) {
        mCurrentPlayer->Stop(60);
        mCurrentPlayer->mHandle.Release();
        int reverbParamId = mCurrent.mReverbParamId;
        mCurrent = EnvSeCommand();
        mCurrent.mReverbParamId = reverbParamId;
    }
    if (mMusicState == MUSIC_REQUESTED || mMusicState == MUSIC_LOADING) {
        if (mNextPlayer != 0) {
            mNextPlayer->Stop(0);
            mNextPlayer->mHandle.Release();
        }
        mMusicState = MUSIC_NONE;
    }
}

void EnvSeManager::UpdateArea() {
    if (mMusicWaitFrame > 0) {
        mMusicWaitFrame--;
        Start();
    }
    if (mAreaState == 1 && (IsMusicIdle() || mMusicState == MUSIC_LOADING) && mMusicStopFlags == 0) {
        EnvSeArea* nearest = 0;
        float nearestSquareDistance = 1.0e16f;
        for (unsigned int i = 0; i < mAreas.size(); i++) {
            EnvSeArea& area = mAreas[i];
            if (area.mParam.mCondition.mIsUsed != 0 && GameTask::instance_ != 0) {
                int value;
                if (area.mParam.mCondition.mIsGlobal == 1) {
                    value = GameTask::instance_->GetGlobalFlag(area.mParam.mCondition.mIndex);
                } else {
                    value = GameTask::instance_->GetLocalFlag(area.mParam.mCondition.mIndex);
                }
                if (value == area.mParam.mCondition.mValue) {
                    area.mActive = 1;
                } else {
                    area.mActive = 0;
                }
            } else {
                area.mActive = 1;
            }
            if (area.mActive != 0 && atn::SoundManager::instance_ != 0) {
                atn::Vector3 position = atn::SoundManager::instance_->mListener.mPosition;
                atn::Vector3 offset = position - area.mBox.mMatrix.GetTranslation();
                float squareDistance = offset.GetSquareLength();
                if (nearestSquareDistance > squareDistance) {
                    atn::Sphere sphere(position, 2.5f);
                    if (atn::IsOverlap(sphere, area.mBox)) {
                        nearestSquareDistance = squareDistance;
                        nearest = &area;
                    }
                }
            }
        }
        if (nearest != 0) {
            if (mAreaId != nearest->mId ||
                (mCurrentPlayer->mHandle.GetCore() == 0 && mNextPlayer->mHandle.GetCore() == 0)) {
                SetMusic(nearest->mId, 60, 1);
            }
        } else if (mAreaId != 0) {
            SetMusic(0, 60, 1);
        }
    }
}

void EnvSeManager::UpdateBgm() {
    if (mMusicState == MUSIC_REQUESTED) {
        if (mCurrent.mSoundId != mNext.mSoundId) {
            if (mNext.mSoundId > 0 && mNext.mCrossFade != 0 && mMusicStopFlags == 0) {
                if (CanPlaySound(mNext.mName, atn::SoundManager::CATEGORY_ENV, 1) != 0) {
                    mMusicState = MUSIC_LOADING;
                    atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_ENV;
                    mNextPlayer->Load(mNext.mName, 0);
                    atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_NORMAL;
                }
            } else {
                mMusicState = MUSIC_FADE_OUT;
                mCurrentPlayer->Stop(mNext.mFrame);
            }
        } else {
            mMusicState = MUSIC_DONE;
            mCurrentPlayer->SetVolume(mNext.mVolume, mNext.mFrame);
            mCurrentPlayer->SetLpf(mNext.mLpf, mNext.mFrame);
            ChangeReverb(mNext.mReverbParamId, mNext.mReverbArg);
            mPrevious = mCurrent;
            mCurrent = mNext;
        }
    } else if (mMusicState == MUSIC_LOADING) {
        if (!mNextPlayer->IsPreparing()) {
            if (mNext.mCrossFade != 0) {
                mMusicState = MUSIC_CROSS_FADE;
                mCurrentPlayer->Stop(mNext.mFrame);
            } else {
                mMusicState = MUSIC_FADE_IN;
            }
            mNextPlayer->Start(mNext.mVolume, mNext.mFrame);
            mNextPlayer->SetLpf(mNext.mLpf, 0);
            ChangeReverb(mNext.mReverbParamId, mNext.mReverbArg);
            mPrevious = mCurrent;
            mCurrent = mNext;
            SwapPlayers();
        }
    } else if (mMusicState == MUSIC_FADE_OUT) {
        if (mCurrentPlayer->mHandle.GetCore() == 0 || !mCurrentPlayer->mHandle.IsFading()) {
            mCurrentPlayer->mHandle.Release();
            if (mNext.mSoundId > 0 && mMusicStopFlags == 0) {
                if (CanPlaySound(mNext.mName, atn::SoundManager::CATEGORY_ENV, 0) != 0) {
                    mMusicState = MUSIC_LOADING;
                    atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_ENV;
                    mNextPlayer->Load(mNext.mName, 0);
                    atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_NORMAL;
                }
            } else {
                mMusicState = MUSIC_DONE;
                ChangeReverb(mNext.mReverbParamId, mNext.mReverbArg);
                mPrevious = mCurrent;
                mCurrent = mNext;
                SwapPlayers();
            }
        }
    } else if (mMusicState == MUSIC_FADE_IN) {
        if (!mCurrentPlayer->mHandle.IsFading()) {
            mMusicState = MUSIC_DONE;
        }
    } else if (mMusicState == MUSIC_CROSS_FADE) {
        if (!mCurrentPlayer->mHandle.IsFading() && !mNextPlayer->mHandle.IsFading()) {
            mNextPlayer->mHandle.Release();
            mMusicState = MUSIC_DONE;
        }
    } else if (mMusicState == MUSIC_DONE) {
        mMusicState = MUSIC_NONE;
    }
}

inline void EnvSeManager::DeleteSounds() {
    for (unsigned int i = 0; i < mSounds.size(); i++) {
        EnvSeBase* task = mSounds[i].mTask;
        if (task != 0) {
            task->DeleteTask();
        }
    }
}

void EnvSeManager::LoadRequest(const char* name) {
    DeleteSounds();
    mState = STATE_LOADING_FILE;
    mFile.LoadRequest(name);
}

void EnvSeManager::ReadEnvSeFile() {
    atn::Csv csv(mFile.GetBuffer(), mFile.GetSize());
    int soundCount = 0;
    int areaCount = 0;
    do {
        std::string name(csv.GetNextCell());
        if (name == "begin") {
            name = csv.GetNextCell();
            if (name == "EnvSePoint") {
                soundCount += atoi(csv.GetNextCell());
            } else if (name == "EnvSeLine") {
                soundCount += atoi(csv.GetNextCell());
            } else if (name == "EnvSeSphere") {
                soundCount += atoi(csv.GetNextCell());
            } else if (name == "EnvSeBox") {
                soundCount += atoi(csv.GetNextCell());
            } else if (name == "EnvSeGlobal") {
                soundCount += atoi(csv.GetNextCell());
            } else if (name == "EnvSeArea") {
                areaCount += atoi(csv.GetNextCell());
            }
        }
    } while (csv.NextLine());
    mSounds.Create(soundCount);
    mAreas.Create(areaCount);

    int index = 0;
    int area = 0;
    csv.SetData(mFile.GetBuffer(), mFile.GetSize());
    do {
        std::string name(csv.GetNextCell());
        if (name == "begin") {
            name = csv.GetNextCell();
            if (name == "Header") {
                while (csv.NextLine()) {
                    name = csv.GetNextCell();
                    if (name == "end") {
                        break;
                    }
                    if (name == "Version") {
                        atoi(csv.GetNextCell());
                    }
                }
            }
            if (name == "EnvSePoint") {
                while (csv.NextLine()) {
                    name = csv.GetNextCell();
                    if (name == "end") {
                        break;
                    }
                    if (name[0] != ';') {
                        EnvSe& slot = mSounds[index];
                        slot.mTask = EnvSePoint::SetTask(this, index);
                        if (slot.mTask != 0) {
                            slot.mTask->Load(&csv);
                            slot.mTask->SetTaskPause(1);
                        }
                        index++;
                    }
                }
            } else if (name == "EnvSeLine") {
                while (csv.NextLine()) {
                    name = csv.GetNextCell();
                    if (name == "end") {
                        break;
                    }
                    if (name[0] != ';') {
                        EnvSe& slot = mSounds[index];
                        slot.mTask = EnvSeLine::SetTask(this, index);
                        if (slot.mTask != 0) {
                            slot.mTask->Load(&csv);
                            slot.mTask->SetTaskPause(1);
                        }
                        index++;
                    }
                }
            } else if (name == "EnvSeSphere") {
                while (csv.NextLine()) {
                    name = csv.GetNextCell();
                    if (name == "end") {
                        break;
                    }
                    if (name[0] != ';') {
                        EnvSe& slot = mSounds[index];
                        slot.mTask = EnvSeSphere::SetTask(this, index);
                        if (slot.mTask != 0) {
                            slot.mTask->Load(&csv);
                            slot.mTask->SetTaskPause(1);
                        }
                        index++;
                    }
                }
            } else if (name == "EnvSeBox") {
                while (csv.NextLine()) {
                    name = csv.GetNextCell();
                    if (name == "end") {
                        break;
                    }
                    if (name[0] != ';') {
                        EnvSe& slot = mSounds[index];
                        slot.mTask = EnvSeBox::SetTask(this, index);
                        if (slot.mTask != 0) {
                            slot.mTask->Load(&csv);
                            slot.mTask->SetTaskPause(1);
                        }
                        index++;
                    }
                }
            } else if (name == "EnvSeGlobal") {
                while (csv.NextLine()) {
                    name = csv.GetNextCell();
                    if (name == "end") {
                        break;
                    }
                    if (name[0] != ';') {
                        EnvSe& slot = mSounds[index];
                        slot.mTask = EnvSeGlobal::SetTask(this, index);
                        if (slot.mTask != 0) {
                            slot.mTask->Load(&csv);
                            slot.mTask->SetTaskPause(1);
                        }
                        index++;
                    }
                }
            } else if (name == "EnvSeArea") {
                while (csv.NextLine()) {
                    name = csv.GetNextCell();
                    if (name == "end") {
                        break;
                    }
                    if (name[0] != ';') {
                        EnvSeArea& entry = mAreas[area++];
                        entry.Load(&csv);
                        if (Config::Order()->GetEnableMindows() != 0) {
                            entry.CreateMindows(mFolder);
                        }
                        if (atn::AudioDevice::Order() != 0) {
                            entry.mSoundId = atn::AudioDevice::Order()->GetSoundId(entry.mParam.mName);
                        } else {
                            entry.mSoundId = 0;
                        }
                    }
                }
            } else if (name == "EnvSeConnection") {
                int count = atoi(csv.GetNextCell());
                int line = 0;
                mLines.Create(count);
                while (csv.NextLine()) {
                    name = csv.GetNextCell();
                    if (name == "end") {
                        break;
                    }
                    if (name[0] != ';') {
                        mLines[line].mStart = atoi(csv.GetCurrentCell());
                        mLines[line].mEnd = atoi(csv.GetNextCell());
                        line++;
                    }
                }
            }
        }
    } while (csv.NextLine());

    for (unsigned int i = 0; i < mLines.size(); i++) {
        EnvSeConnection& line = mLines[i];
        EnvSePoint* start = FindPoint(line.mStart);
        EnvSePoint* end = FindPoint(line.mEnd);
        if (start != 0) {
            start->SetIsLinePoint(1);
        }
        if (end != 0) {
            end->SetIsLinePoint(1);
        }
    }
}

EnvSePoint* EnvSeManager::FindPoint(int number) {
    return static_cast<EnvSePoint*>(FindSound(EnvSeParam::ENV_SE_TYPE_POINT, number));
}

void EnvSeManager::SetMusic(int areaId, int frame, int crossFade) {
    EnvSeArea* area = FindArea(areaId);
    mNext = EnvSeCommand();
    if (area != 0) {
        sprintf(mNext.mName, "%s\0", area->mParam.mName);
        mNext.mSoundId = area->mSoundId;
        if (mMusicStopFlags != 0 || (mStreamStopFlags != 0 && atn::AudioDevice::Order() != 0 &&
                             atn::AudioDevice::Order()->IsStreamSound(area->mSoundId))) {
            mNext.mSoundId = 0;
        }
        mNext.mVolume = area->mParam.mVolume;
        mNext.mLpf = area->mParam.mLpf;
        mNext.mReverbParamId = area->mReverbParamId;
        mNext.mReverbArg = area->mReverbArg;
    }
    mNext.mFrame = frame;
    mNext.mCrossFade = crossFade;
    if (areaId != GetAreaId() || mCurrent.mSoundId != mNext.mSoundId) {
        SetAreaId(areaId);
        if (mMusicState == MUSIC_LOADING || mNextPlayer->IsPreparing()) {
            mNextPlayer->Stop(0);
            mNextPlayer->mHandle.Release();
        } else if (mMusicState == MUSIC_CROSS_FADE) {
            mNextPlayer->Stop(frame);
            mNextPlayer->mHandle.Release();
        }
        mMusicState = MUSIC_REQUESTED;
    }
}

void EnvSeManager::ChangeReverb(int reverbParamId, float) {
    if (mCurrent.mReverbParamId != reverbParamId) {
        atn::AudioDevice::Order()->SetReverbPreset(reverbParamId);
        mCurrent.mReverbParamId = reverbParamId;
    }
}

inline int EnvSeManager::CanPlay(EnvSe& slot) {
    if (atn::AudioDevice::Order() == 0 || atn::SoundManager::instance_ == 0) {
        return 0;
    }
    if (!atn::AudioDevice::Order()->IsStreamSound(slot.mParam.mSoundId)) {
        return 1;
    }
    if (slot.mParam.mIsVoice == 1) {
        return CanPlaySound(slot.mParam.mName, atn::SoundManager::CATEGORY_VOICE, 0);
    }
    if (mCurrentPlayer->mHandle.GetCore() == 0 && mNextPlayer->mHandle.GetCore() == 0) {
        return CanPlaySound(slot.mParam.mName, atn::SoundManager::CATEGORY_ENV, 0);
    }
    return 0;
}

int EnvSeManager::Play(int index) {
    EnvSe& slot = mSounds[index];
    EnvSeBase* task = slot.mTask;
    atn::SoundHandle& sound = slot.mSound;
    if (CanPlay(slot) == 0) {
        return 0;
    }
    if (slot.mParam.mIsVoice != 1) {
        atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_ENV;
        if (slot.mParam.mType != EnvSeParam::ENV_SE_TYPE_GLOBAL) {
            sound = atn::SE::Play(slot.mParam.mName, slot.mParam.mPosition, slot.mParam.mVolume, 0, -1);
        } else {
            sound = atn::SE::Play(slot.mParam.mName, slot.mParam.mVolume, 0, -1);
        }
        sound.FadeIn(60);
        atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_NORMAL;
    } else if (CanPlaySound(slot.mParam.mName, atn::SoundManager::CATEGORY_VOICE, 0) != 0) {
        if (slot.mParam.mType != EnvSeParam::ENV_SE_TYPE_GLOBAL) {
            GameVoice* voice = GameVoice::instance_;
            sound = voice->Play(slot.mParam.mName, slot.mParam.mPosition, slot.mParam.mVolume,
                                rand() % 5 * 3000, 0);
        } else {
            GameVoice* voice = GameVoice::instance_;
            sound = voice->Play(slot.mParam.mName, slot.mParam.mVolume, rand() % 5 * 3000, 0);
        }
    }
    sound.SetLpf(slot.mParam.mLpf, 0);
    sound.SetSoundRange(slot.mParam.mDistance, 1);
    if (task != 0) {
        task->SetPlaying(sound.GetCore() != 0);
    }
    return sound.GetCore() != 0;
}

void EnvSeManager::Stop(int index, int fadeFrames) {
    EnvSe& slot = mSounds[index];
    EnvSeBase* task = slot.mTask;
    slot.mSound.Stop(fadeFrames, 0);
    if (task != 0) {
        task->SetPlaying(0);
    }
}

void EnvSeManager::UpdatePosition(int index) {
    EnvSe& slot = mSounds[index];
    slot.mSound.SetPosition(slot.mParam.mPosition);
}

void EnvSeManager::UpdateSound(int index) {
    EnvSe& slot = mSounds[index];
    atn::SoundHandle& sound = slot.mSound;
    sound.SetPosition(slot.mParam.mPosition);
    sound.SetSoundRange(slot.mParam.mDistance, 1);
    sound.SetVolume(slot.mParam.mVolume, 0);
    sound.SetLpf(slot.mParam.mLpf, 0);
}

void EnvSeManager::ChangeVolume(float volume, int frame) {
    const atn::CategoryParam* param = atn::SoundManager::instance_->GetCategoryParam(atn::SoundManager::CATEGORY_ENV);
    mNormalVolume = param != 0 ? param->mVolume : 0.0f;
    if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0) {
        MapTask* map = GameTask::instance_->GetCurrentMap();
        if (map->mType == MapTask::MAP_TYPE_DUNGEON && map->mId == db::DUNGEON_LAST && 9 <= map->mSubId &&
            map->mSubId <= 12) {
            volume = 1.0f;
        }
    }
    mVolume = volume;
    if (frame < 60) {
        frame = 60;
    }
    atn::SoundManager::instance_->SetCategoryVolume(atn::SoundManager::CATEGORY_ENV, mVolume, frame);
}

void EnvSeManager::SetSoundStopFlags(int clear, unsigned int bits, int frame) {
    if (clear != 0) {
        mSoundStopFlags &= ~bits;
    } else {
        mSoundStopFlags |= bits;
    }
    if (clear == 0 && mSoundStopFlags != 0) {
        for (unsigned int i = 0; i < mSounds.size(); i++) {
            Stop(i, frame);
        }
    }
}

void EnvSeManager::SetMusicStopFlags(int clear, unsigned int bits, int frame) {
    if (clear != 0) {
        mMusicStopFlags &= ~bits;
    } else {
        mMusicStopFlags |= bits;
    }
    if (clear != 0) {
        if (mMusicStopFlags == 0) {
            UpdateArea();
        }
    } else if (mMusicStopFlags != 0) {
        mCurrentPlayer->Stop(frame);
        mCurrentPlayer->mHandle.Release();
        mCurrent.mSoundId = 0;
        mNextPlayer->Stop(frame);
        mNextPlayer->mHandle.Release();
        mNext.mSoundId = 0;
    }
}

void EnvSeManager::SetStreamStopFlags(int clear, unsigned int bits, int frame) {
    if (clear != 0) {
        mStreamStopFlags &= ~bits;
    } else {
        mStreamStopFlags |= bits;
    }
    if (clear != 0) {
        if (mStreamStopFlags == 0) {
            UpdateArea();
        }
    } else if (mStreamStopFlags != 0) {
        SetMusic(mAreaId, frame, 1);
    }
}

void EnvSeManager::LoadFromFlags() {}

void EnvSeManager::SaveToFlags() {
    if (GameTask::instance_ != 0) {
        unsigned int number = 0;
        if (mCurrentPlayer != 0 && mCurrentPlayer->mHandle.GetCore() != 0) {
            number = mCurrentPlayer->mHandle.GetSoundId();
        }
        if (number == 0) {
            for (unsigned int i = 0; i < mSounds.size(); i++) {
                EnvSe& slot = mSounds[i];
                if (slot.mParam.mType == EnvSeParam::ENV_SE_TYPE_GLOBAL && slot.mSound.GetCore() != 0 &&
                    slot.mTask != 0 && slot.mTask->IsPlaying()) {
                    number = slot.mSound.GetSoundId();
                    break;
                }
            }
        }
        GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_SAVED_LOADING_SE_NO, number, 0);
    }
}

void EnvSeManager::LoadLoadingSe(int mapType, int mapId, int mapSubId, int pointId, GameSaveData* data) {
    if (GameTask::instance_ != 0) {
        if (mapType == MapTask::MAP_TYPE_MP_PVP) {
            mapType = MapTask::MAP_TYPE_MP_COOP;
        }
        mLoadingEnvSe = 0;
        if (data != 0) {
            mLoadingEnvSe =
                GetLoadingEnvSeBySoundId(GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SAVED_LOADING_SE_NO));
        } else {
            mLoadingEnvSe = GetLoadingEnvSe(mapType, mapId, mapSubId, pointId);
        }
        if (mLoadingEnvSe != 0) {
            char group[0x100];
            if (GetLoadingEnvSeGroupName(mLoadingEnvSe, group) != 0) {
                atn::SE::LoadExtraBank(group);
            }
        }
        mIsLoadingSoundStarted = 0;
        mIsLoadingSoundStopping = 0;
    }
}

int EnvSeManager::StartLoadingSe() {
    if (mIsLoadingSoundStarted != 0) {
        return 0;
    }
    if (atn::SE::IsLoadingExtraBank() == 0) {
        char name[0x100];
        if (mLoadingEnvSe != 0 && GetLoadingEnvSeName(mLoadingEnvSe, name) != 0) {
            atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_ENV;
            mLoadingSound = atn::SE::Play(name, 1.0f, 0, -1);
            atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_NORMAL;
            mLoadingSound.FadeIn(60);
        }
        mIsLoadingSoundStarted = 1;
        mIsLoadingSoundStopping = 0;
        return 0;
    }
    return 1;
}

void EnvSeManager::StopLoadingSe() {
    mLoadingSound.Stop(60, 1);
    mIsLoadingSoundStopping = 1;
}
