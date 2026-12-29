#include "atn/Sound3dEngine.h"

#include "atn/AudioDevice.h"
#include "atn/SoundCore.h"

namespace atn {

const Sound3dEngine::VolumeFunction Sound3dEngine::sVolumeFunctions[] = {
    &Sound3dEngine::CalcVolumeNone,
    &Sound3dEngine::CalcVolumeDistance,
    &Sound3dEngine::CalcVolumeBoth,
};

// 0x800CAD9C
Sound3dEngine::Sound3dEngine() : mManager(0), mListener(0) {}

Sound3dEngine::~Sound3dEngine() {}

void Sound3dEngine::UpdateAmbientParam(const nw4r::snd::Sound3DManager* pManager, const nw4r::snd::Sound3DParam* pParam,
                                       u32 id, u32 updateFlag, nw4r::snd::SoundAmbientParam* pAmbientParam) {
    if (updateFlag & UPDATE_VOLUME) {
        pAmbientParam->volume = 0.0f;
    }
    if (updateFlag & UPDATE_PRIORITY) {
        pAmbientParam->priority = -pManager->GetMaxPriorityReduction();
    }
    // The local reference follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
    const nw4r::snd::Sound3DListenerList& listenerList = pManager->GetListenerList();
    if (listenerList.GetSize() != 1) {
        updateFlag &= ~(UPDATE_PAN | UPDATE_SURROUND_PAN | UPDATE_PITCH);
    }
    for (nw4r::snd::Sound3DListenerList::ConstIterator it = listenerList.GetBeginIter();
         it != listenerList.GetEndIter(); ++it) {
        const nw4r::snd::Sound3DListener& listener = *it;
        mManager = pManager;
        mListener = &*it;
        if (updateFlag & (UPDATE_VOLUME | UPDATE_PRIORITY)) {
            float volume;
            int priority;
            nw4r::snd::Sound3DCalculator::CalcVolumeAndPriority(*pManager, listener, *pParam, &volume, &priority);
            if (updateFlag & UPDATE_VOLUME) {
                const Calc3dParam* param = (const Calc3dParam*)pParam->actorUserParam;
                if (param != 0) {
                    (this->*sVolumeFunctions[param->mRangeMode])(*param, (const Vector3&)mListener->GetPosition(),
                                                                 &volume);
                }
                pAmbientParam->volume = volume > pAmbientParam->volume ? volume : pAmbientParam->volume;
            }
            if (updateFlag & UPDATE_PRIORITY) {
                pAmbientParam->priority = priority > pAmbientParam->priority ? priority : pAmbientParam->priority;
            }
        }
        if (updateFlag & (UPDATE_PAN | UPDATE_SURROUND_PAN)) {
            float pan;
            float surroundPan;
            nw4r::snd::Sound3DCalculator::CalcPan(*pManager, listener, *pParam, mCalcPanParam, &pan, &surroundPan);
            if (updateFlag & UPDATE_PAN) {
                pAmbientParam->pan = pan;
            }
            if (updateFlag & UPDATE_SURROUND_PAN) {
                pAmbientParam->surroundPan = surroundPan;
            }
        }
        if (updateFlag & UPDATE_PITCH) {
            float pitch;
            nw4r::snd::Sound3DCalculator::CalcPitch(*pManager, listener, *pParam, &pitch);
            pAmbientParam->pitch = pitch;
        }
    }
}

void Sound3dEngine::CalcVolumeNone(const Calc3dParam& param, const Vector3& position, float* volume) {}

void Sound3dEngine::CalcVolumeDistance(const Calc3dParam& param, const Vector3& position, float* volume) {
    float distance = position.GetDistance(param.mPosition);
    if (param.mDistance > 0.0f) {
        *volume = 1.0f - MIN(distance / param.mDistance, 1.0f);
    } else {
        *volume = 1.0f;
    }
}

void Sound3dEngine::CalcVolumeBoth(const Calc3dParam& param, const Vector3& position, float* volume) {
    float distance = position.GetDistance(param.mPosition);
    if (param.mDistance > 0.0f) {
        *volume *= 1.0f - MIN(distance / param.mDistance, 1.0f);
    }
}

float Sound3dEngine::CalcVolume(AudioDevice* device, SoundCore* core) {
    if (device == 0 || core == 0) {
        return 0.0f;
    }
    float volume = 1.0f;
    if ((core->mFlags & SoundCore::FLAG_3D) == SoundCore::FLAG_3D) {
        const nw4r::snd::Sound3DManager& manager = device->m3dManager;
        const nw4r::snd::Sound3DListener& listener = *manager.GetListenerList().GetBeginIter();
        nw4r::snd::SoundArchive::Sound3DParam archiveParam;
        if (device->mArchive.detail_ReadSound3DParam(core->mSoundId - 1, &archiveParam)) {
            nw4r::snd::Sound3DParam param;
            param.position = core->mActor.mActor.GetPosition();
            param.velocity = core->mActor.mActor.GetVelocity();
            param.flags = archiveParam.flags;
            param.decayCurve = archiveParam.decayCurve;
            param.decayRatio = archiveParam.decayRatio;
            param.dopplerFactor = archiveParam.dopplerFactor;
            param.actorUserParam = 0;
            param.soundUserParam = 0;
            int priority;
            nw4r::snd::Sound3DCalculator::CalcVolumeAndPriority(manager, listener, param, &volume, &priority);
        }
    }
    return volume * core->CalcVolume();
}

}  // namespace atn
