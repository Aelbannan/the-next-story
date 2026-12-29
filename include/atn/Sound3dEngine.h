#pragma once
#ifndef ATN_SOUND3DENGINE_H
#define ATN_SOUND3DENGINE_H

#include "atn/Vector3.h"

#include <nw4r/snd/snd_Sound3DEngine.h>

namespace nw4r {
namespace snd {
class Sound3DListener;
}  // namespace snd
}  // namespace nw4r

namespace atn {

class AudioDevice;
class SoundCore;
struct Calc3dParam;

class Sound3dEngine : public nw4r::snd::Sound3DEngine {
public:
    Sound3dEngine();  // 0x800CAD9C
    virtual ~Sound3dEngine();

    // 0x800CB1F4, name descriptive: volume of the library for the distance, times that of the core. The own range of
    // the sound is left out.
    float CalcVolume(AudioDevice* device, SoundCore* core);

protected:
    // 0x800CAE64
    virtual void UpdateAmbientParam(const nw4r::snd::Sound3DManager* pManager, const nw4r::snd::Sound3DParam* pParam,
                                    u32 id, u32 updateFlag, nw4r::snd::SoundAmbientParam* pAmbientParam);

private:
    // Changes the volume of a sound that has its own range.
    typedef void (Sound3dEngine::*VolumeFunction)(const Calc3dParam& param, const Vector3& position, float* volume);
    static const VolumeFunction sVolumeFunctions[];  // 0x80734188, by Calc3dParam::mRangeMode, the name is descriptive

    // 0x800CB09C, name descriptive: no change
    void CalcVolumeNone(const Calc3dParam& param, const Vector3& position, float* volume);
    // 0x800CB0A0, name descriptive: by the own range alone
    void CalcVolumeDistance(const Calc3dParam& param, const Vector3& position, float* volume);
    // 0x800CB14C, name descriptive: the volume of the library times that of the own range
    void CalcVolumeBoth(const Calc3dParam& param, const Vector3& position, float* volume);

    const nw4r::snd::Sound3DManager* mManager;    // +0x14
    const nw4r::snd::Sound3DListener* mListener;  // +0x18: used by the last update
};

}  // namespace atn

#endif  // ATN_SOUND3DENGINE_H
