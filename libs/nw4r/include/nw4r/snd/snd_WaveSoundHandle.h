#ifndef NW4R_SND_WAVE_SOUND_HANDLE_H
#define NW4R_SND_WAVE_SOUND_HANDLE_H
#include <nw4r/types_nw4r.h>

#include <nw4r/snd/snd_WaveSound.h>

#include <nw4r/ut.h>

namespace nw4r {
namespace snd {

// Forward declarations
class SoundHandle;

class WaveSoundHandle : private ut::NonCopyable {
public:
    explicit WaveSoundHandle(SoundHandle* pHandle);
    ~WaveSoundHandle() {
        DetachSound();
    }

    void DetachSound();

    bool IsAttachedSound() const {
        return mSound != NULL;
    }

    // The names of these two are descriptive.
    bool ReadWaveDataInfo(WaveDataInfo* pDataInfo) const {
        if (!IsAttachedSound()) {
            return false;
        }

        return mSound->ReadWaveDataInfo(pDataInfo);
    }

    u32 GetPlaySamplePosition() const {
        if (!IsAttachedSound()) {
            return -1;
        }

        return mSound->GetPlaySamplePosition();
    }

private:
    detail::WaveSound* mSound; // at 0x0
};

} // namespace snd
} // namespace nw4r

#endif
