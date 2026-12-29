#ifndef NW4R_SND_SOUND_3D_ENGINE_H
#define NW4R_SND_SOUND_3D_ENGINE_H
#include <nw4r/types_nw4r.h>

#include <nw4r/snd/snd_Sound3DCalculator.h>

namespace nw4r {
namespace snd {

// Forward declarations
class Sound3DManager;
struct Sound3DParam;
struct SoundAmbientParam;

namespace detail {

class Sound3DEngineInterface {
public:
    virtual ~Sound3DEngineInterface() {} // at 0x8

    virtual void UpdateAmbientParam(const Sound3DManager* pManager,
                                    const Sound3DParam* pParam, u32 id,
                                    int voiceOutCount,
                                    SoundAmbientParam* pAmbientParam) = 0; // at 0xC

    virtual int GetAmbientPriority(const Sound3DManager* pManager,
                                   const Sound3DParam* pParam,
                                   u32 id) = 0; // at 0x10

    virtual int GetRequiredVoiceOutCount(const Sound3DManager* pManager,
                                         const Sound3DParam* pParam,
                                         u32 id) = 0; // at 0x14
};

} // namespace detail

class Sound3DEngine : public detail::Sound3DEngineInterface {
public:
    // The names are descriptive.
    enum UpdateFlag {
        UPDATE_VOLUME = (1 << 0),
        UPDATE_PAN = (1 << 1),
        UPDATE_SURROUND_PAN = (1 << 2),
        UPDATE_PRIORITY = (1 << 3),
        UPDATE_PITCH = (1 << 4),
        UPDATE_BIQUAD_FILTER = (1 << 5),

        UPDATE_START_PRIORITY = (1 << 24)
    };

public:
    Sound3DEngine();

    virtual void UpdateAmbientParam(const Sound3DManager* pManager,
                                    const Sound3DParam* pParam, u32 id,
                                    int voiceOutCount,
                                    SoundAmbientParam* pAmbientParam); // at 0xC

    virtual int GetAmbientPriority(const Sound3DManager* pManager,
                                   const Sound3DParam* pParam,
                                   u32 id); // at 0x10

    virtual int GetRequiredVoiceOutCount(const Sound3DManager* pManager,
                                         const Sound3DParam* pParam,
                                         u32 id); // at 0x14

protected:
    virtual void UpdateAmbientParam(const Sound3DManager* pManager,
                                    const Sound3DParam* pParam, u32 id,
                                    u32 updateFlag,
                                    SoundAmbientParam* pAmbientParam); // at 0x18

protected:
    Sound3DCalculator::CalcPanParam mCalcPanParam; // at 0x4
};

} // namespace snd
} // namespace nw4r

#endif
