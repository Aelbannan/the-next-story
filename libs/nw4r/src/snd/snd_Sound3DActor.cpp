#include <nw4r/math.h>
#include <nw4r/snd.h>

namespace nw4r {
namespace snd {

Sound3DActor::Sound3DActor(SoundArchivePlayer& rPlayer,
                           Sound3DManager& rManager)
    : SoundActor(rPlayer),
      m3DManager(&rManager),
      mSoundArchivePlayer(&rPlayer),
      mUserParam(0),
      mPosition(0.0f, 0.0f, 0.0f),
      mVelocity(0.0f, 0.0f, 0.0f),
      mResetFlag(true) {}

Sound3DActor::~Sound3DActor() {
    ForEachSound(ClearUpdateCallback, false);
}

void Sound3DActor::ClearUpdateCallback(SoundHandle& rHandle) {
    if (rHandle.IsAttachedSound()) {
        rHandle.detail_GetAttachedSound()->ClearAmbientArgUpdateCallback();
    }
}

SoundStartable::StartResult Sound3DActor::detail_SetupSoundWithArg(
    SoundHandle* pHandle, u32 id, const StartInfo* pStartInfo,
    void* pSetupArg) {
    Sound3DParam param;
    param.position = mPosition;
    param.velocity = mVelocity;
    param.actorUserParam = mUserParam;

    if (mSoundArchivePlayer != NULL) {
        const SoundArchive& rArchive = mSoundArchivePlayer->GetSoundArchive();

        SoundArchive::Sound3DParam sound3DParam;
        if (rArchive.detail_ReadSound3DParam(id, &sound3DParam)) {
            param.flags = sound3DParam.flags;
            param.decayRatio = sound3DParam.decayRatio;
            param.dopplerFactor = sound3DParam.dopplerFactor;

            switch (sound3DParam.decayCurve) {
            case Sound3DParam::DECAY_CURVE_LOGARITHMIC:
                param.decayCurve = Sound3DParam::DECAY_CURVE_LOGARITHMIC;
                break;
            case Sound3DParam::DECAY_CURVE_LINEAR:
                param.decayCurve = Sound3DParam::DECAY_CURVE_LINEAR;
                break;
            default:
                param.decayCurve = Sound3DParam::DECAY_CURVE_LOGARITHMIC;
                break;
            }
        }

        param.soundUserParam = rArchive.GetSoundUserParam(id);
    }

    detail::BasicSound::AmbientInfo ambientInfo = {
        m3DManager, this, m3DManager, &param, sizeof(Sound3DParam)};

    StartResult result = SoundActor::detail_SetupSoundWithAmbientInfo(
        pHandle, id, pStartInfo, &ambientInfo, pSetupArg);

    if (pHandle->IsAttachedSound()) {
        pHandle->detail_GetAttachedSound()->SetPanCurve(PAN_CURVE_SINCOS);
    }

    return result;
}

void Sound3DActor::SetPosition(const math::VEC3& rPosition) {
    if (!mResetFlag) {
        math::VEC3Sub(&mVelocity, &rPosition, &mPosition);
    }

    mPosition = rPosition;
    mResetFlag = false;
}

void Sound3DActor::detail_Update(void* pArg,
                                 const detail::BasicSound* pSound) {
#pragma unused(pSound)

    Sound3DParam* pParam = static_cast<Sound3DParam*>(pArg);

    pParam->position = mPosition;
    pParam->velocity = mVelocity;
    pParam->actorUserParam = mUserParam;
}

} // namespace snd
} // namespace nw4r
