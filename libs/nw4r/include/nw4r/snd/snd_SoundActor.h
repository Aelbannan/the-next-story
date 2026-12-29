#ifndef NW4R_SND_SOUND_ACTOR_H
#define NW4R_SND_SOUND_ACTOR_H
#include <nw4r/types_nw4r.h>

#include <nw4r/snd/snd_ExternalSoundPlayer.h>
#include <nw4r/snd/snd_SoundStartable.h>

#include <climits>

namespace nw4r {
namespace snd {

// Forward declarations
class SoundArchivePlayer;
class SoundHandle;

class SoundActor : public SoundStartable {
public:
    explicit SoundActor(SoundArchivePlayer& rPlayer);
    virtual ~SoundActor(); // at 0x8

    virtual StartResult
    detail_SetupSound(SoundHandle* pHandle, u32 id, bool hold,
                      const StartInfo* pStartInfo); // at 0xC

    virtual u32
    detail_ConvertLabelStringToSoundId(const char* pLabel); // at 0x10

    // The names of these two are descriptive.
    virtual StartResult
    detail_SetupSoundWithArg(SoundHandle* pHandle, u32 id,
                             const StartInfo* pStartInfo,
                             void* pSetupArg); // at 0x14

    virtual StartResult detail_SetupSoundWithAmbientInfo(
        SoundHandle* pHandle, u32 id, const StartInfo* pStartInfo,
        detail::BasicSound::AmbientInfo* pAmbientInfo,
        void* pSetupArg); // at 0x18

    detail::ExternalSoundPlayer* detail_GetActorSoundPlayer(int idx) {
        if (0 > idx || ACTOR_PLAYER_COUNT <= idx) {
            return NULL;
        }
        return &mActorPlayer[idx];
    }

    const detail::SoundActorParam& detail_GetActorParam() const {
        return mActorParam;
    }

    template <typename TForEachFunc>
    TForEachFunc ForEachSound(TForEachFunc pFunc, bool reverse) {
        for (int i = 0; i < ACTOR_PLAYER_COUNT; i++) {
            mActorPlayer[i].ForEachSound(pFunc, reverse);
        }

        return pFunc;
    }

private:
    static const int ACTOR_PLAYER_COUNT = 4;

private:
    SoundArchivePlayer& mSoundArchivePlayer;                      // at 0x4
    detail::ExternalSoundPlayer mActorPlayer[ACTOR_PLAYER_COUNT]; // at 0x8
    detail::SoundActorParam mActorParam;                          // at 0x48
};

} // namespace snd
} // namespace nw4r

#endif
