#ifndef NW4R_SND_SOUND_3D_MANAGER_H
#define NW4R_SND_SOUND_3D_MANAGER_H
#include <nw4r/types_nw4r.h>

#include <nw4r/snd/snd_BasicSound.h>
#include <nw4r/snd/snd_InstancePool.h>
#include <nw4r/snd/snd_Sound3DEngine.h>
#include <nw4r/snd/snd_Sound3DListener.h>
#include <nw4r/snd/snd_SoundArchive.h>

#include <nw4r/math.h>

namespace nw4r {
namespace snd {

// Parameters of a sound started by a Sound3DActor
struct Sound3DParam {
    enum DecayCurve {
        DECAY_CURVE_NONE,
        DECAY_CURVE_LOGARITHMIC,
        DECAY_CURVE_LINEAR,
    };

    // The names are descriptive.
    enum Flag {
        FLAG_DISABLE_VOLUME = (1 << 0),
        FLAG_DISABLE_PAN = (1 << 1),
        FLAG_DISABLE_SURROUND_PAN = (1 << 2),
        FLAG_DISABLE_PRIORITY = (1 << 3),
        FLAG_ENABLE_BIQUAD_FILTER = (1 << 4)
    };

    Sound3DParam();

    math::VEC3 position; // at 0x0
    math::VEC3 velocity; // at 0xC
    u32 flags;           // at 0x18
    u8 decayCurve;       // at 0x1C
    u8 decayRatio;       // at 0x1D
    u8 dopplerFactor;    // at 0x1E
    uintptr_t actorUserParam; // at 0x20
    u32 soundUserParam;  // at 0x24
};

class Sound3DManager : public detail::BasicSound::AmbientParamUpdateCallback,
                       public detail::BasicSound::AmbientArgAllocaterCallback {
public:
    Sound3DManager();

    virtual void detail_Update(void* pArg, u32 id, u32 voiceOutCount,
                               SoundAmbientParam* pParam); // at 0xC
    virtual u32 GetPriority(void* pArg, u32 id);           // at 0x10
    virtual u32 GetVoiceOutCount(void* pArg, u32 id);      // at 0x14

    virtual void* detail_AllocAmbientArg(u32 size);
    virtual void detail_FreeAmbientArg(void* pArg,
                                       const detail::BasicSound* pSound);

    u32 GetRequiredMemSize(const SoundArchive* pArchive);
    bool Setup(const SoundArchive* pArchive, void* pBuffer, u32 size);
    void SetEngine(detail::Sound3DEngineInterface* pEngine);

    void AddListener(Sound3DListener* pListener) {
        mListenerList.PushBack(pListener);
    }
    void RemoveListener(Sound3DListener* pListener) {
        mListenerList.Erase(pListener);
    }
    const Sound3DListenerList& GetListenerList() const {
        return mListenerList;
    }

    int GetMaxPriorityReduction() const {
        return mMaxPriorityReduction;
    }
    void SetMaxPriorityReduction(int max) {
        mMaxPriorityReduction = max;
    }

    f32 GetPanRange() const {
        return mPanRange;
    }

    f32 GetSonicVelocity() const {
        return mSonicVelocity;
    }

    int GetBiquadFilterType() const {
        return mBiquadFilterType;
    }

private:
    detail::InstancePool<Sound3DParam> mParamPool; // at 0x8
    Sound3DListenerList mListenerList;             // at 0xC
    detail::Sound3DEngineInterface* mEngine;       // at 0x18

    int mMaxPriorityReduction; // at 0x1C
    f32 mPanRange;             // at 0x20
    f32 mSonicVelocity;        // at 0x24
    int mBiquadFilterType;     // at 0x28
};

} // namespace snd
} // namespace nw4r

#endif
