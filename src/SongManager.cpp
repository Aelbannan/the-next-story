#include "SongManager.h"

#include "EnvSeManager.h"
#include "GameBgm.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/MathConstant.h"
#include "atn/MatrixUtil.h"
#include "atn/SoundCore.h"
#include "atn/SoundManager.h"
#include "db/MapTable.h"

namespace {

// The name is descriptive.
struct Song {
    const char* mName;
    int mHasTrack0;
    int mHasTrack1;
    int mIsDirectional;  // the volume of the tracks depends on the direction of the player
};

// The songs, chosen with mSongNo: which of the two tracks are heard,
// and whether the direction of the player mixes them.
const Song sSongs[3] = {
    { "SE_DG063_100", 1, 1, 1 },
    { "SE_DG063_101", 1, 1, 1 },
    { "SE_DG063_101", 1, 0, 0 },
};

}  // namespace

SongManager* SongManager::instance_;

SongManager::SongManager(atn::Task* parent)
    : atn::Task(parent),
      mState(0),
      mSongNo(0),
      mPosition(atn::constant::VEC3_ZERO),
      mDistance(300.0f),
      mMinVolume(0.1f),
      mMaxVolume(1.0f),
      mReduceEnvSe(0),
      mFadeFrame(0),
      mBgm(0),
      mLoading(0) {}

SongManager* SongManager::SetTask(atn::Task* parent) {
    if (parent != 0 && instance_ == 0) {
        instance_ = new (MEMORY_TAG_12, "", "", 0) SongManager(parent);
    }
    return instance_;
}

int SongManager::IsSongMap(int mapType, int mapId, int mapSubId) {
    if (mapType == MapTask::MAP_TYPE_DUNGEON &&
        (mapId == db::DUNGEON_CASTLE_VICTORY || mapId == db::DUNGEON_WITCH_CORRIDOR ||
         mapId == db::DUNGEON_TEST)) {
        return 1;
    }
    return 0;
}

SongManager::~SongManager() {
    if (mBgm != 0) {
        mBgm->Stop(GetFadeFrame());
        mBgm->mHandle.Release();
        mBgm = 0;
    }
    instance_ = 0;
}

void SongManager::Execute() {
    if (mBgm == 0) {
        return;
    }
    if (mLoading != 0) {
        if (mBgm->IsPreparing()) {
            return;
        }
        mLoading = 0;
        mBgm->Start(1.75f, 60);
        if (mState == 1 && EnvSeManager::instance_ != 0) {
            if (mReduceEnvSe != 0) {
                if (EnvSeManager::instance_->IsVolumeReduced() == 0) {
                    EnvSeManager::instance_->ReduceVolumeNow(GetFadeFrame());
                }
            } else {
                if (EnvSeManager::instance_->IsVolumeReduced() != 0) {
                    EnvSeManager::instance_->RestoreVolumeNow(GetFadeFrame());
                }
            }
        }
        if (mBgm->mHandle.HasCore()) {
            mBgm->GetHandle().GetCore()->SetStreamTrackVolume(0, 0.0f, 0);
            mBgm->GetHandle().GetCore()->SetStreamTrackVolume(1, 0.0f, 0);
        }
        return;
    }

    mPosition.Update();
    mDistance.Update();
    mMaxVolume.Update();
    mMinVolume.Update();

    if (mBgm->mHandle.HasCore()) {
        mBgm->mHandle.SetPosition(mPosition.mValue);
        mBgm->GetHandle().GetCore()->SetSoundRange(mDistance.mValue, 1);

        PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
        if (player == 0) {
            return;
        }

        atn::Vector3 diff = mBgm->mHandle.GetPosition() - player->GetPosition();
        float dist = diff.GetLengthXZ();
        if (dist > 0.0f) {
            diff.Normalize();
        }

        atn::Vector3 dir(0.0f, 0.0f, 1.0f);
        atn::Matrix3x4 rot = atn::RotMatrixY(player->GetRotation().y);
        dir.Transform(rot);
        float dot = diff.Dot(dir);

        float rate = MIN(MAX(dist / mDistance.mValue, 0.0f), 1.0f);
        float volume = (1.0f - rate) * (mMaxVolume.mValue - mMinVolume.mValue) + mMinVolume.mValue;

        if (mBgm->mHandle.HasCore()) {
            if (sSongs[mSongNo].mIsDirectional != 0) {
                float ratio = 1.0f;
                if (dot >= 0.9659258f) {
                    ratio = 1.0f;
                } else if (dot >= 0.8660254f) {
                    ratio = 0.75f;
                } else if (dot >= 0.70710677f) {
                    ratio = 0.5f;
                } else if (dot >= 0.5f) {
                    ratio = 0.25f;
                } else {
                    ratio = 0.0f;
                }
                float restRatio = 1.0f - ratio;
                ratio *= volume;
                restRatio *= volume;
                mBgm->GetHandle().GetCore()->SetStreamTrackVolume(0, ratio, 60);
                mBgm->GetHandle().GetCore()->SetStreamTrackVolume(1, restRatio, 60);
            } else {
                if (sSongs[mSongNo].mHasTrack0 != 0) {
                    mBgm->GetHandle().GetCore()->SetStreamTrackVolume(0, volume, 60);
                } else {
                    mBgm->GetHandle().GetCore()->SetStreamTrackVolume(0, 0.0f, 60);
                }
                if (sSongs[mSongNo].mHasTrack1 != 0) {
                    mBgm->GetHandle().GetCore()->SetStreamTrackVolume(1, volume, 60);
                } else {
                    mBgm->GetHandle().GetCore()->SetStreamTrackVolume(1, 0.0f, 60);
                }
            }
        }
    } else {
        mState = 0;
        mBgm = 0;
    }
}

void SongManager::Draw() {}

void SongManager::SetState(int state) {
    int prevState = mState;
    mState = state;
    if (prevState == 0 && mState == 1) {
        GameBgm::instance_->ChangeBgm(-100, 1.0f, GetFadeFrame(), 0, 0);
        mBgm = GameBgm::instance_->mActivePlayers[1];
        atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_BGM;
        mBgm->Prepare(sSongs[mSongNo].mName, mPosition.mValue, 0);
        atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_NORMAL;
        mLoading = 1;
    } else if (prevState == 1 && mState == 0) {
        if (mBgm != 0) {
            GameBgm::instance_->ChangeBgm(-200, 1.0f, GetFadeFrame() > 0 ? GetFadeFrame() : 90, 0, 0);
            mBgm->Stop(GetFadeFrame());
            mBgm = 0;
            if (mReduceEnvSe != 0) {
                SetReduceEnvSe(0);  // BUG: does nothing, because mState is 0 already.
                mReduceEnvSe = 1;
            }
        }
    }
}

void SongManager::SetSongNo(int value) {
    int prev = mSongNo;
    mSongNo = value;
    if (mState == 1 && prev != mSongNo) {
        int startTime = 0;
        if (mBgm != 0 && mBgm->mHandle.GetCore() != 0 && mBgm->mHandle.IsAttachedSound()) {
            startTime = mBgm->GetHandle().GetCore()->GetPlayBufferPositionMsec() + 133;
            mBgm->Stop(GetFadeFrame());
        }
        GameBgm::instance_->ChangeBgm(mSongNo * -100 - 1000, 1.0f, GetFadeFrame(), 1, 0);
        mBgm = GameBgm::instance_->mActivePlayers[1];
        atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_BGM;
        mBgm->Prepare(sSongs[mSongNo].mName, mPosition.mValue, startTime);
        atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_NORMAL;
        mLoading = 1;
    }
}

void SongManager::SetPosition(const atn::Vector3& position) {
    float speed = 1.0f;
    mPosition.Start(position, GetFadeFrame(), speed);
}

void SongManager::SetDistance(float value) {
    float frame = GetFadeFrame();
    mDistance.Start(value, frame);
}

void SongManager::SetMinVolume(float value) {
    float frame = GetFadeFrame();
    mMinVolume.Start(value, frame);
}

void SongManager::SetMaxVolume(float value) {
    float frame = GetFadeFrame();
    mMaxVolume.Start(value, frame);
}

void SongManager::SetReduceEnvSe(int value) {
    mReduceEnvSe = value;
    if (mState == 1 && EnvSeManager::instance_ != 0) {
        if (mReduceEnvSe != 0) {
            if (EnvSeManager::instance_->IsVolumeReduced() == 0) {
                EnvSeManager::instance_->ReduceVolumeNow(GetFadeFrame());
            }
        } else {
            if (EnvSeManager::instance_->IsVolumeReduced() != 0) {
                EnvSeManager::instance_->RestoreVolumeNow(GetFadeFrame());
            }
        }
    }
}
