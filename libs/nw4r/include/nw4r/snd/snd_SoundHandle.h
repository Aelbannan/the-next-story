#ifndef NW4R_SND_SOUND_HANDLE_H
#define NW4R_SND_SOUND_HANDLE_H
#include <nw4r/types_nw4r.h>

#include <nw4r/db/db_assert.h>
#include <nw4r/snd/snd_BasicSound.h>

#include <nw4r/ut.h>

namespace nw4r {
namespace snd {

class SoundHandle : private ut::NonCopyable {
public:
    SoundHandle() : mSound(NULL) {}
    ~SoundHandle() {
        DetachSound();
    }

    void detail_AttachSound(detail::BasicSound* pSound);
    void detail_AttachSoundAsTempHandle(detail::BasicSound* pSound);

    bool IsAttachedSound() const {
        return mSound != NULL;
    }

    detail::BasicSound* detail_GetAttachedSound() {
        return mSound;
    }

    void DetachSound();

    bool IsPrepared() const {
        return IsAttachedSound() && mSound->IsPrepared();
    }

    u32 GetId() const {
        if (IsAttachedSound()) {
            return mSound->GetId();
        }

        return -1;
    }

    void StartPrepared() {
        if (IsAttachedSound()) {
            mSound->StartPrepared();
        }
    }
    void Stop(int frames) {
        if (IsAttachedSound()) {
            mSound->Stop(frames);
        }
    }

    void FadeIn(int frames) {
        if (IsAttachedSound()) {
            mSound->FadeIn(frames);
        }
    }

    int GetRemainingFadeFrames() const {
        if (IsAttachedSound()) {
            return mSound->GetRemainingFadeFrames();
        }

        return 0;
    }

    void Pause(bool flag, int frames) {
        if (IsAttachedSound()) {
            mSound->Pause(flag, frames);
        }
    }
    bool IsPause() const {
        return IsAttachedSound() && mSound->IsPause();
    }

    void SetVolume(f32 volume, int frames) {
        if (IsAttachedSound()) {
            mSound->SetVolume(volume, frames);
        }
    }
    void SetPan(f32 pan) {
        if (IsAttachedSound()) {
            mSound->SetPan(pan);
        }
    }
    void SetPitch(f32 pitch) {
        if (IsAttachedSound()) {
            mSound->SetPitch(pitch);
        }
    }
    void SetLpfFreq(f32 freq) {
        if (IsAttachedSound()) {
            mSound->SetLpfFreq(freq);
        }
    }
    void SetBiquadFilter(int type, f32 value) {
// The retail binary reports this assert as "SoundHandle.h":128 (0x800C8728).
#line 128 "SoundHandle.h"
        NW4R_ASSERTMSG(type >= 0 && type <= 127, "type is out of bounds(%d)\n%d <= type <= %d not satisfied.", type, 0, 127);
        if (IsAttachedSound()) {
            mSound->SetBiquadFilter(type, value);
        }
    }

    void SetOutputLine(int flag) {
        if (IsAttachedSound()) {
            mSound->SetOutputLine(flag);
        }
    }

    void SetMainOutVolume(f32 volume) {
        if (IsAttachedSound()) {
            mSound->SetMainOutVolume(volume);
        }
    }
    void SetRemoteOutVolume(int remote, f32 volume) {
        if (IsAttachedSound()) {
            mSound->SetRemoteOutVolume(remote, volume);
        }
    }

    void SetFxSend(AuxBus bus, f32 send) {
        if (IsAttachedSound()) {
            mSound->SetFxSend(bus, send);
        }
    }

private:
    detail::BasicSound* mSound; // at 0x0
};

} // namespace snd
} // namespace nw4r

#endif
