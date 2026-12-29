#include <nw4r/snd.h>

namespace nw4r {
namespace snd {
namespace detail {

NW4R_UT_RTTI_DEF_DERIVED(StrmSound, BasicSound);

StrmSound::StrmSound(SoundInstanceManager<StrmSound>* pManager, int priority,
                     int ambientPriority)
    : BasicSound(priority, ambientPriority),
      mTempSpecialHandle(NULL),
      mManager(pManager) {}

void StrmSound::InitParam() {
    BasicSound::InitParam();

    for (int i = 0; i < StrmPlayer::STRM_TRACK_MAX; i++) {
        mTrackVolume[i].InitValue(0.0f);
        mTrackVolume[i].SetTarget(1.0f, 1);
    }
}

int StrmSound::Setup(StrmBufferPool* pPool, int channels, u16 trackMask) {
    InitParam();
    return mStrmPlayer.Setup(pPool, channels, trackMask, GetVoiceOutCount());
}

bool StrmSound::Prepare(StrmPlayer::StartOffsetType offsetType, s32 offset,
                        ut::FileStream* pStream) {
    if (!mStrmPlayer.Prepare(pStream, offsetType, offset)) {
        mStrmPlayer.Shutdown();
        return false;
    }

    return true;
}

void StrmSound::UpdateMoveValue() {
    BasicSound::UpdateMoveValue();

    for (int i = 0; i < StrmPlayer::STRM_TRACK_MAX; i++) {
        if (mStrmPlayer.GetPlayerTrack(i) != NULL) {
            mTrackVolume[i].Update();
        }
    }
}

void StrmSound::UpdateParam() {
    BasicSound::UpdateParam();

    for (int i = 0; i < StrmPlayer::STRM_TRACK_MAX; i++) {
        if (mStrmPlayer.GetPlayerTrack(i) != NULL) {
            mStrmPlayer.SetTrackVolume(1 << i, mTrackVolume[i].GetValue());
        }
    }
}

void StrmSound::SetTrackVolume(u32 trackFlags, f32 volume, int frames) {
    ut::AutoInterruptLock lock;

    for (int i = 0; i < StrmPlayer::STRM_TRACK_MAX && trackFlags != 0;
         trackFlags >>= 1, i++) {
        if (mStrmPlayer.GetPlayerTrack(i) != NULL && (trackFlags & 1)) {
            if (volume < 0.0f) {
                volume = 0.0f;
            }

            mTrackVolume[i].SetTarget(volume, frames);
        }
    }
}

void StrmSound::Shutdown() {
    BasicSound::Shutdown();
    mManager->Free(this);
}

void StrmSound::OnUpdatePlayerPriority() {
    mManager->UpdatePriority(this, CalcCurrentPlayerPriority());
}

bool StrmSound::IsAttachedTempSpecialHandle() {
    return mTempSpecialHandle != NULL;
}

void StrmSound::DetachTempSpecialHandle() {
    mTempSpecialHandle->DetachSound();
}

} // namespace detail
} // namespace snd
} // namespace nw4r
