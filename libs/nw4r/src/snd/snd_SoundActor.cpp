#include <nw4r/snd.h>

#include <climits>

namespace nw4r {
namespace snd {

SoundActor::SoundActor(SoundArchivePlayer& rPlayer)
    : mSoundArchivePlayer(rPlayer) {
    mActorParam.volume = 1.0f;
    mActorParam.pitch = 1.0f;
    mActorParam.pan = 0.0f;

    for (int i = 0; i < ACTOR_PLAYER_COUNT; i++) {
        mActorPlayer[i].SetPlayableSoundCount(i == 0 ? INT_MAX : 1);
    }
}

SoundActor::~SoundActor() {
    for (int i = 0; i < ACTOR_PLAYER_COUNT; i++) {
        mActorPlayer[i].DetachSoundActor(this);
    }
}

SoundStartable::StartResult
SoundActor::detail_SetupSoundWithArg(SoundHandle* pHandle, u32 id,
                                     const StartInfo* pStartInfo,
                                     void* pSetupArg) {
    return mSoundArchivePlayer.detail_SetupSoundImpl(
        pHandle, id, NULL, this, *static_cast<bool*>(pSetupArg), pStartInfo);
}

SoundStartable::StartResult SoundActor::detail_SetupSoundWithAmbientInfo(
    SoundHandle* pHandle, u32 id, const StartInfo* pStartInfo,
    detail::BasicSound::AmbientInfo* pAmbientInfo, void* pSetupArg) {
    return mSoundArchivePlayer.detail_SetupSoundImpl(
        pHandle, id, pAmbientInfo, this, *static_cast<bool*>(pSetupArg),
        pStartInfo);
}

SoundStartable::StartResult
SoundActor::detail_SetupSound(SoundHandle* pHandle, u32 id, bool hold,
                              const StartInfo* pStartInfo) {
    return detail_SetupSoundWithArg(pHandle, id, pStartInfo, &hold);
}

u32 SoundActor::detail_ConvertLabelStringToSoundId(const char* pLabel) {
    return mSoundArchivePlayer.detail_ConvertLabelStringToSoundId(pLabel);
}

} // namespace snd
} // namespace nw4r
