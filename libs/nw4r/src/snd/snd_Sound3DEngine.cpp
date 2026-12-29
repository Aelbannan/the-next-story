#include <nw4r/snd.h>

namespace nw4r {
namespace snd {

Sound3DEngine::Sound3DEngine() {}

void Sound3DEngine::UpdateAmbientParam(const Sound3DManager* pManager,
                                       const Sound3DParam* pParam, u32 id,
                                       u32 updateFlag,
                                       SoundAmbientParam* pAmbientParam) {
#pragma unused(id)

    if (updateFlag & UPDATE_VOLUME) {
        pAmbientParam->volume = 0.0f;
    }

    if (updateFlag & UPDATE_PRIORITY) {
        pAmbientParam->priority = -pManager->GetMaxPriorityReduction();
    }

    // The pan and the pitch need a single listener
    if (pManager->GetListenerList().GetSize() > 1) {
        updateFlag &= ~(UPDATE_PAN | UPDATE_SURROUND_PAN | UPDATE_PITCH);
    }

    for (Sound3DListenerList::ConstIterator it =
             pManager->GetListenerList().GetBeginIter();
         it != pManager->GetListenerList().GetEndIter(); ++it) {
        const Sound3DListener& rListener = *it;

        if (updateFlag & (UPDATE_VOLUME | UPDATE_PRIORITY)) {
            f32 volume;
            int priority;
            Sound3DCalculator::CalcVolumeAndPriority(
                *pManager, rListener, *pParam, &volume, &priority);

            if (updateFlag & UPDATE_VOLUME) {
                pAmbientParam->volume = ut::Max(volume, pAmbientParam->volume);
            }

            if (updateFlag & UPDATE_PRIORITY) {
                pAmbientParam->priority =
                    ut::Max(priority, pAmbientParam->priority);
            }
        }

        if (updateFlag & (UPDATE_PAN | UPDATE_SURROUND_PAN)) {
            f32 pan, surroundPan;
            Sound3DCalculator::CalcPan(*pManager, rListener, *pParam,
                                       mCalcPanParam, &pan, &surroundPan);

            if (updateFlag & UPDATE_PAN) {
                pAmbientParam->pan = pan;
            }

            if (updateFlag & UPDATE_SURROUND_PAN) {
                pAmbientParam->surroundPan = surroundPan;
            }
        }

        if (updateFlag & UPDATE_PITCH) {
            f32 pitch;
            Sound3DCalculator::CalcPitch(*pManager, rListener, *pParam, &pitch);
            pAmbientParam->pitch = pitch;
        }

        if (updateFlag & UPDATE_BIQUAD_FILTER) {
            f32 value;
            Sound3DCalculator::CalcBiquadFilterValue(*pManager, rListener,
                                                     *pParam, &value);

            pAmbientParam->biquadFilterType = pManager->GetBiquadFilterType();
            pAmbientParam->biquadFilterValue =
                ut::Min(value, pAmbientParam->biquadFilterValue);
        }
    }
}

void Sound3DEngine::UpdateAmbientParam(const Sound3DManager* pManager,
                                       const Sound3DParam* pParam, u32 id,
                                       int voiceOutCount,
                                       SoundAmbientParam* pAmbientParam) {
#pragma unused(voiceOutCount)

    u32 updateFlag = UPDATE_VOLUME | UPDATE_PAN | UPDATE_SURROUND_PAN |
                     UPDATE_PRIORITY | UPDATE_PITCH;

    if (pParam->flags & Sound3DParam::FLAG_DISABLE_VOLUME) {
        updateFlag &= ~UPDATE_VOLUME;
    }
    if (pParam->flags & Sound3DParam::FLAG_DISABLE_PAN) {
        updateFlag &= ~UPDATE_PAN;
    }
    if (pParam->flags & Sound3DParam::FLAG_DISABLE_SURROUND_PAN) {
        updateFlag &= ~UPDATE_SURROUND_PAN;
    }
    if (pParam->flags & Sound3DParam::FLAG_DISABLE_PRIORITY) {
        updateFlag &= ~UPDATE_PRIORITY;
    }
    if (pParam->dopplerFactor == 0) {
        updateFlag &= ~UPDATE_PITCH;
    }
    if (pParam->flags & Sound3DParam::FLAG_ENABLE_BIQUAD_FILTER) {
        updateFlag |= UPDATE_BIQUAD_FILTER;
    }

    UpdateAmbientParam(pManager, pParam, id, updateFlag, pAmbientParam);
}

int Sound3DEngine::GetAmbientPriority(const Sound3DManager* pManager,
                                      const Sound3DParam* pParam, u32 id) {
    u32 updateFlag = UPDATE_PRIORITY | UPDATE_START_PRIORITY;

    if (pParam->flags & Sound3DParam::FLAG_DISABLE_PRIORITY) {
        updateFlag &= ~UPDATE_PRIORITY;
    }

    SoundAmbientParam ambientParam;
    UpdateAmbientParam(pManager, pParam, id, updateFlag, &ambientParam);

    return ambientParam.priority;
}

int Sound3DEngine::GetRequiredVoiceOutCount(const Sound3DManager* pManager,
                                            const Sound3DParam* pParam,
                                            u32 id) {
#pragma unused(pManager)
#pragma unused(pParam)
#pragma unused(id)

    return 1;
}

} // namespace snd
} // namespace nw4r
