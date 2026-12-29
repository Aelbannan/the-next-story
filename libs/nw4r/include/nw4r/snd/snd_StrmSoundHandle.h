#ifndef NW4R_SND_STRM_SOUND_HANDLE_H
#define NW4R_SND_STRM_SOUND_HANDLE_H
#include <nw4r/types_nw4r.h>

#include <nw4r/snd/snd_StrmSound.h>

#include <nw4r/ut.h>

namespace nw4r {
namespace snd {

// Forward declarations
class SoundHandle;

class StrmSoundHandle : private ut::NonCopyable {
public:
    explicit StrmSoundHandle(SoundHandle* pHandle);
    ~StrmSoundHandle() {
        DetachSound();
    }

    void DetachSound();

    bool IsAttachedSound() const {
        return mSound != NULL;
    }

    void SetTrackVolume(u32 trackFlags, f32 volume, int frames) {
        if (IsAttachedSound()) {
            mSound->SetTrackVolume(trackFlags, volume, frames);
        }
    }

    bool ReadStrmDataInfo(StrmDataInfo* pInfo) const {
        if (!IsAttachedSound()) {
            return false;
        }

        return mSound->ReadStrmDataInfo(pInfo);
    }

    u32 GetPlaySamplePosition() const {
        if (!IsAttachedSound()) {
            return -1;
        }

        return mSound->GetPlaySamplePosition();
    }

    f32 GetFilledBufferPercentage() const {
        if (!IsAttachedSound()) {
            return 0.0f;
        }

        return mSound->GetFilledBufferPercentage();
    }

private:
    detail::StrmSound* mSound; // at 0x0
};

} // namespace snd
} // namespace nw4r

#endif
