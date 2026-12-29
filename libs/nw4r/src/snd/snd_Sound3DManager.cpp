#include <nw4r/snd.h>

namespace nw4r {
namespace snd {
namespace {

// Engine that is used until SetEngine is called
Sound3DEngine sUnk808632A8;

} // namespace

Sound3DManager::Sound3DManager()
    : mEngine(&sUnk808632A8),
      mMaxPriorityReduction(32),
      mPanRange(0.9f),
      mSonicVelocity(0.0f),
      mBiquadFilterType(0) {}

u32 Sound3DManager::GetRequiredMemSize(const SoundArchive* pArchive) {
    u32 numParam = 0;

    SoundArchive::SoundArchivePlayerInfo playerInfo;
    if (pArchive->ReadSoundArchivePlayerInfo(&playerInfo)) {
        numParam += playerInfo.seqSoundCount;
        numParam += playerInfo.strmSoundCount;
        numParam += playerInfo.waveSoundCount;
    }

    return numParam * sizeof(Sound3DParam);
}

bool Sound3DManager::Setup(const SoundArchive* pArchive, void* pBuffer,
                           u32 size) {
#pragma unused(pArchive)

    mParamPool.Create(pBuffer, size);
    return true;
}

void Sound3DManager::SetEngine(detail::Sound3DEngineInterface* pEngine) {
    mEngine = pEngine;
}

void Sound3DManager::detail_Update(void* pArg, u32 id, u32 voiceOutCount,
                                   SoundAmbientParam* pParam) {
    const Sound3DParam* pActorParam = static_cast<const Sound3DParam*>(pArg);

    if (mEngine != NULL) {
        mEngine->UpdateAmbientParam(this, pActorParam, id, voiceOutCount,
                                    pParam);
    }
}

u32 Sound3DManager::GetPriority(void* pArg, u32 id) {
    const Sound3DParam* pActorParam = static_cast<const Sound3DParam*>(pArg);
    int priority = 0;

    if (mEngine != NULL) {
        priority = mEngine->GetAmbientPriority(this, pActorParam, id);
    }

    return priority;
}

u32 Sound3DManager::GetVoiceOutCount(void* pArg, u32 id) {
    const Sound3DParam* pActorParam = static_cast<const Sound3DParam*>(pArg);
    int voiceOutCount = 1;

    if (mEngine != NULL) {
        voiceOutCount =
            mEngine->GetRequiredVoiceOutCount(this, pActorParam, id);
    }

    return voiceOutCount;
}

void* Sound3DManager::detail_AllocAmbientArg(u32 size) {
    if (size != sizeof(Sound3DParam)) {
        return NULL;
    }

    return mParamPool.Alloc();
}

void Sound3DManager::detail_FreeAmbientArg(void* pArg,
                                           const detail::BasicSound* pSound) {
#pragma unused(pSound)

    mParamPool.Free(static_cast<Sound3DParam*>(pArg));
}

Sound3DParam::Sound3DParam()
    : flags(0),
      decayCurve(DECAY_CURVE_LOGARITHMIC),
      decayRatio(128),
      dopplerFactor(0),
      actorUserParam(0),
      soundUserParam(0) {}

} // namespace snd
} // namespace nw4r
