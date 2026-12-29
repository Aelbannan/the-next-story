#ifndef NW4R_SND_FX_REVERB_STD_DPL2_H
#define NW4R_SND_FX_REVERB_STD_DPL2_H
#include <nw4r/types_nw4r.h>

#include <nw4r/snd/snd_AxfxImpl.h>
#include <nw4r/snd/snd_FxBase.h>

#include <revolution/AXFX.h>

namespace nw4r {
namespace snd {

// Time between the sound and its first echoes.
enum FxReverbEarlyReflectionMode {
    FX_REVERB_EARLY_REFLECTION_5MS,
    FX_REVERB_EARLY_REFLECTION_10MS,
    FX_REVERB_EARLY_REFLECTION_15MS,
    FX_REVERB_EARLY_REFLECTION_20MS,
    FX_REVERB_EARLY_REFLECTION_25MS,
    FX_REVERB_EARLY_REFLECTION_30MS,
    FX_REVERB_EARLY_REFLECTION_35MS,
    FX_REVERB_EARLY_REFLECTION_40MS,
};

enum FxReverbFusedMode {
    FX_REVERB_FUSED_OLD_AXFX,
    FX_REVERB_FUSED_METAL_TANK,
    FX_REVERB_FUSED_SMALL_ROOM,
    FX_REVERB_FUSED_LARGE_ROOM,
    FX_REVERB_FUSED_HALL,
    FX_REVERB_FUSED_CAVERNOUS,
};

namespace detail {

// The parameter blob consumed by SetParam and stored as mParam. Lives in
// detail so the SetParam mangled name matches retail
// (SetParam__...FRCQ44nw4r3snd6detail16FxReverbStdParam).
struct FxReverbStdParam {
    FxReverbStdParam()
        : preDelayTime(0.02f), fusedTime(3.0f), coloration(0.6f), damping(0.4f),
          outGain(1.0f), earlyMode(FX_REVERB_EARLY_REFLECTION_30MS),
          preDelayTimeMax(0.02f), fusedMode(FX_REVERB_FUSED_OLD_AXFX),
          earlyGain(0.0f), fusedGain(1.0f) {}

    f32 preDelayTime;                      // 0x0
    f32 fusedTime;                         // 0x4
    f32 coloration;                        // 0x8
    f32 damping;                           // 0xC
    f32 outGain;                           // 0x10
    FxReverbEarlyReflectionMode earlyMode; // 0x14
    f32 preDelayTimeMax;                   // 0x18
    FxReverbFusedMode fusedMode;           // 0x1C
    f32 earlyGain;                         // 0x20
    f32 fusedGain;                         // 0x24
};

} // namespace detail

class FxReverbStdDpl2 : public FxBase {
public:
    FxReverbStdDpl2();

    virtual ~FxReverbStdDpl2() { Shutdown(); ReleaseWorkBuffer(); }

    virtual bool StartUp();  // vtable 0xC
    virtual void Shutdown(); // vtable 0x10

    virtual void UpdateBuffer(int channels, void** ppBuffer, u32 size,
                              SampleFormat format, f32 sampleRate,
                              OutputMode mode); // vtable 0x14

    virtual void OnChangeOutputMode(); // vtable 0x18

    virtual bool AssignWorkBuffer(void* pBuffer, u32 size); // vtable 0x1C
    virtual void ReleaseWorkBuffer();                       // vtable 0x20

    u32 GetRequiredMemSize();
    bool SetParam(const detail::FxReverbStdParam& rParam);

private:
    // The way the effect was started. The names are descriptive.
    enum EffectMode {
        MODE_NORMAL, // the effect with three channels
        MODE_DPL2,   // the effect with four channels, OUTPUT_MODE_DPL2
    };

    bool mIsActive;                   // 0xC
    EffectMode mOutputMode;           // 0x10
    detail::AxfxImpl mImpl;           // 0x14
    detail::FxReverbStdParam mParam;  // 0x1C (0x28 bytes -> 0x44)
    AXFX_REVERBSTD_EXP mMono;         // 0x44 (0xE8 bytes)
    AXFX_REVERBSTD_EXP_DPL2 mDpl2;    // 0x12C (0x104 bytes)
};

} // namespace snd
} // namespace nw4r

#endif
