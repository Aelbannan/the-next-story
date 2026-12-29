// The parts of AXFX (AXFX.h) that the SDK sources in this repository lack: the
// memory hooks, the simple chorus and delay, and the high quality reverb with
// four channels. The latter follows AXFXReverbHiExp.c, but the lengths of its
// last filter and its crosstalk are guesses for the fourth channel. The game
// uses none of the three effects; nw4r links them.

#include <types.h>

#include <revolution/AX.h>
#include <revolution/AXFX.h>

#include "../os/os_internal.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

using tns::os::InterruptLock;

namespace {

constexpr f32 SAMPLES_PER_SEC = AX_SAMPLE_RATE;
constexpr u32 SAMPLES_PER_MSEC = AX_SAMPLE_RATE / 1000;

bool isRatio(f32 x) {
    return x >= 0.0f && x <= 1.0f;
}

// A delay line, zeroed. NULL if there is no memory.
template <typename T> T* allocLine(u32 length) {
    void* line = __AXFXAlloc(length * sizeof(T));
    if (line != nullptr) {
        std::memset(line, 0, length * sizeof(T));
    }
    return static_cast<T*>(line);
}

template <typename T> void freeLine(T*& line) {
    if (line != nullptr) {
        __AXFXFree(line);
        line = nullptr;
    }
}

void advance(u32& position, u32 length) {
    if (++position >= length) {
        position = 0;
    }
}

// An effect that is not ready must not pass its input on: the result is added
// to the mix, which already has the dry sound.
void silence(s32* const* channels, int count) {
    for (int i = 0; i < count; i++) {
        std::memset(channels[i], 0, AX_FRAME_SIZE);
    }
}

/******************************************************************************
 *
 * Reverb with four channels
 *
 ******************************************************************************/

constexpr int REAR_CHANNELS = 4;

constexpr u32 EARLY_LENGTH_MAX = 3889;
constexpr u32 COMB_LENGTH[3] = {1789, 1999, 2333};
constexpr u32 COMB_LENGTH_MAX[3] = {1823, 2357, 2693};
constexpr u32 ALLPASS_LENGTH[2] = {433, 149};
constexpr u32 ALLPASS_LENGTH_MAX[2] = {571, 179};
constexpr u32 LAST_LENGTH[REAR_CHANNELS] = {47, 73, 67, 71};

void freeReverb(AXFX_REVERBHI_EXP_DPL2& fx) {
    for (int ch = 0; ch < REAR_CHANNELS; ch++) {
        freeLine(fx.earlyLine[ch]);
        freeLine(fx.preDelayLine[ch]);
        for (f32*& line : fx.combLine[ch]) {
            freeLine(line);
        }
        for (f32*& line : fx.allpassLine[ch]) {
            freeLine(line);
        }
        freeLine(fx.lastAllpassLine[ch]);
    }
}

bool allocReverb(AXFX_REVERBHI_EXP_DPL2& fx) {
    bool ok = true;
    for (int ch = 0; ch < REAR_CHANNELS; ch++) {
        fx.earlyLine[ch] = nullptr; // no early reflections in this effect
        fx.preDelayLine[ch] = nullptr;
        if (fx.preDelayMaxLength != 0) {
            fx.preDelayLine[ch] = allocLine<f32>(fx.preDelayMaxLength);
            ok = ok && fx.preDelayLine[ch] != nullptr;
        }
        for (int i = 0; i < 3; i++) {
            fx.combLine[ch][i] = allocLine<f32>(fx.combMaxLength[i]);
            ok = ok && fx.combLine[ch][i] != nullptr;
        }
        for (int i = 0; i < 2; i++) {
            fx.allpassLine[ch][i] = allocLine<f32>(fx.allpassMaxLength[i]);
            ok = ok && fx.allpassLine[ch][i] != nullptr;
        }
        fx.lastAllpassLine[ch] = allocLine<f32>(fx.lastAllpassMaxLength[ch]);
        ok = ok && fx.lastAllpassLine[ch] != nullptr;
    }
    return ok;
}

f32 allpass(f32* line, u32 position, f32 coef, f32 in) {
    const f32 delayed = line[position];
    line[position] = in + delayed * coef;
    return delayed - line[position] * coef;
}

} // namespace

extern "C" {

/******************************************************************************
 *
 * Hooks
 *
 ******************************************************************************/

static void* allocDefault(size_t size) {
    return std::malloc(size);
}
static void freeDefault(void* block) {
    std::free(block);
}

AXFXAllocHook __AXFXAlloc = allocDefault;
AXFXFreeHook __AXFXFree = freeDefault;

void AXFXSetHooks(AXFXAllocHook alloc, AXFXFreeHook free) {
    __AXFXAlloc = alloc;
    __AXFXFree = free;
}

void AXFXGetHooks(AXFXAllocHook* alloc, AXFXFreeHook* free) {
    *alloc = __AXFXAlloc;
    *free = __AXFXFree;
}

/******************************************************************************
 *
 * AXFXReverbHi
 *
 ******************************************************************************/

u32 AXFXReverbHiGetMemSize(AXFX_REVERBHI* fx) {
    u32 perChannel = EARLY_LENGTH_MAX +
                     static_cast<u32>(SAMPLES_PER_SEC * fx->preDelay);
    for (u32 length : COMB_LENGTH_MAX) {
        perChannel += length;
    }
    for (u32 length : ALLPASS_LENGTH_MAX) {
        perChannel += length;
    }
    return (perChannel * 3 + LAST_LENGTH[0] + LAST_LENGTH[1] + LAST_LENGTH[2]) *
           sizeof(f32);
}

BOOL AXFXReverbHiSettings(AXFX_REVERBHI* fx) {
    InterruptLock lock;
    AXFXReverbHiShutdown(fx);
    return AXFXReverbHiInit(fx);
}

u32 AXFXReverbHiGetMemSizeDpl2(AXFX_REVERBHI_DPL2* fx) {
    u32 size = static_cast<u32>(SAMPLES_PER_SEC * fx->preDelay);
    for (u32 length : COMB_LENGTH_MAX) {
        size += length;
    }
    for (u32 length : ALLPASS_LENGTH_MAX) {
        size += length;
    }
    size *= REAR_CHANNELS;
    for (u32 length : LAST_LENGTH) {
        size += length;
    }
    return size * sizeof(f32);
}

BOOL AXFXReverbHiInitDpl2(AXFX_REVERBHI_DPL2* fx) {
    InterruptLock lock;
    AXFX_REVERBHI_EXP_DPL2& exp = fx->exp;
    exp = AXFX_REVERBHI_EXP_DPL2();
    exp.active = 1;

    if (AXGetMode() != AX_OUTPUT_DPL2 || !isRatio(fx->coloration) ||
        !isRatio(fx->mix) || !isRatio(fx->damping) || !isRatio(fx->crosstalk) ||
        !(fx->time > 0.0f) || !(fx->preDelay >= 0.0f)) {
        return FALSE;
    }

    exp.preDelayLength = exp.preDelayMaxLength =
        static_cast<u32>(SAMPLES_PER_SEC * fx->preDelay);
    for (int i = 0; i < 3; i++) {
        exp.combLength[i] = COMB_LENGTH[i];
        exp.combMaxLength[i] = COMB_LENGTH_MAX[i];
        // Falls by 60 dB in the time of the reverb
        exp.combCoef[i] = std::pow(
            10.0f, -3.0f * COMB_LENGTH[i] / (fx->time * SAMPLES_PER_SEC));
    }
    for (int i = 0; i < 2; i++) {
        exp.allpassLength[i] = ALLPASS_LENGTH[i];
        exp.allpassMaxLength[i] = ALLPASS_LENGTH_MAX[i];
    }
    for (int ch = 0; ch < REAR_CHANNELS; ch++) {
        exp.lastAllpassLength[ch] = exp.lastAllpassMaxLength[ch] =
            LAST_LENGTH[ch];
    }
    exp.allpassCoef = fx->coloration;
    exp.lpfCoef = std::min(1.0f - fx->damping, 0.95f);
    exp.crosstalk = fx->crosstalk;
    exp.fusedGain = 1.0f;
    exp.outGain = fx->mix;

    if (!allocReverb(exp)) {
        freeReverb(exp);
        return FALSE;
    }
    exp.active = 0;
    return TRUE;
}

BOOL AXFXReverbHiShutdownDpl2(AXFX_REVERBHI_DPL2* fx) {
    InterruptLock lock;
    fx->exp.active = 1;
    freeReverb(fx->exp);
    return TRUE;
}

BOOL AXFXReverbHiSettingsDpl2(AXFX_REVERBHI_DPL2* fx) {
    InterruptLock lock;
    AXFXReverbHiShutdownDpl2(fx);
    return AXFXReverbHiInitDpl2(fx);
}

void AXFXReverbHiCallbackDpl2(void* chans, void* context) {
    // The effect is the first member of AXFX_REVERBHI_DPL2
    AXFX_REVERBHI_EXP_DPL2& fx = *static_cast<AXFX_REVERBHI_EXP_DPL2*>(context);
    s32* const* channels = static_cast<s32* const*>(chans);
    if (fx.active != 0) {
        silence(channels, REAR_CHANNELS);
        return;
    }

    const f32 crosstalkGain = 0.5f * fx.crosstalk;
    for (int i = 0; i < AX_SAMPLES_PER_FRAME; i++) {
        f32 fused[REAR_CHANNELS];
        for (int ch = 0; ch < REAR_CHANNELS; ch++) {
            f32 in = static_cast<f32>(channels[ch][i]);
            if (fx.preDelayLength != 0) {
                std::swap(in, fx.preDelayLine[ch][fx.preDelayPos]);
            }

            f32 sum = 0.0f;
            for (int j = 0; j < 3; j++) {
                f32& delayed = fx.combLine[ch][j][fx.combPos[j]];
                sum += delayed;
                delayed = in + delayed * fx.combCoef[j];
            }
            for (int j = 0; j < 2; j++) {
                sum = allpass(fx.allpassLine[ch][j], fx.allpassPos[j],
                              fx.allpassCoef, sum);
            }
            fx.lastLpfOut[ch] =
                (1.0f - fx.lpfCoef) * sum + fx.lpfCoef * fx.lastLpfOut[ch];
            fused[ch] =
                0.6f * fx.fusedGain *
                allpass(fx.lastAllpassLine[ch], fx.lastAllpassPos[ch],
                        fx.allpassCoef, fx.lastLpfOut[ch]);
            advance(fx.lastAllpassPos[ch], fx.lastAllpassLength[ch]);
        }

        const f32 all = fused[0] + fused[1] + fused[2] + fused[3];
        for (int ch = 0; ch < REAR_CHANNELS; ch++) {
            const f32 out = fused[ch] + (all - fused[ch]) * crosstalkGain;
            channels[ch][i] = static_cast<s32>(out * fx.outGain);
        }

        if (fx.preDelayLength != 0) {
            advance(fx.preDelayPos, fx.preDelayLength);
        }
        for (int j = 0; j < 3; j++) {
            advance(fx.combPos[j], fx.combLength[j]);
        }
        for (int j = 0; j < 2; j++) {
            advance(fx.allpassPos[j], fx.allpassLength[j]);
        }
    }
}

/******************************************************************************
 *
 * AXFXChorus: AXFXChorusExp with the times in milliseconds
 *
 ******************************************************************************/

static void convertChorus(AXFX_CHORUS* fx) {
    const f32 delay = static_cast<f32>(std::max<u32>(fx->baseDelay, 1));
    fx->exp.delayTime = std::min(delay, 50.0f);
    fx->exp.depth = std::min(static_cast<f32>(fx->variation) / delay, 1.0f);
    fx->exp.rate =
        std::clamp(1000.0f / std::max<u32>(fx->period, 1), 0.1f, 2.0f);
    fx->exp.feedback = 0.0f;
    fx->exp.busIn = nullptr;
    fx->exp.busOut = nullptr;
    fx->exp.outGain = 1.0f;
    fx->exp.sendGain = 0.0f;
}

u32 AXFXChorusGetMemSize(const AXFX_CHORUS* fx) {
    return AXFXChorusExpGetMemSize(&fx->exp);
}

BOOL AXFXChorusInit(AXFX_CHORUS* fx) {
    convertChorus(fx);
    return AXFXChorusExpInit(&fx->exp);
}

BOOL AXFXChorusShutdown(AXFX_CHORUS* fx) {
    AXFXChorusExpShutdown(&fx->exp);
    return TRUE;
}

BOOL AXFXChorusSettings(AXFX_CHORUS* fx) {
    InterruptLock lock;
    AXFXChorusShutdown(fx);
    return AXFXChorusInit(fx);
}

void AXFXChorusCallback(void* chans, void* context) {
    AXFXChorusExpCallback(static_cast<AXFX_BUS*>(chans),
                          &static_cast<AXFX_CHORUS*>(context)->exp);
}

/******************************************************************************
 *
 * AXFXDelay: a delay in milliseconds, feedback and output in percent for each
 * channel
 *
 ******************************************************************************/

u32 AXFXDelayGetMemSize(const AXFX_DELAY* fx) {
    return (fx->delay[0] + fx->delay[1] + fx->delay[2]) * SAMPLES_PER_MSEC *
           sizeof(s32);
}

BOOL AXFXDelayInit(AXFX_DELAY* fx) {
    InterruptLock lock;
    fx->active = 1;

    bool ok = true;
    for (int ch = 0; ch < 3; ch++) {
        fx->line[ch] = nullptr;
        ok = ok && fx->delay[ch] != 0 && fx->feedback[ch] < 100 &&
             fx->output[ch] <= 100;
    }
    for (int ch = 0; ok && ch < 3; ch++) {
        fx->curPos[ch] = 0;
        fx->length[ch] = fx->delay[ch] * SAMPLES_PER_MSEC;
        fx->feedbackGain[ch] = static_cast<s32>(fx->feedback[ch] * 128 / 100);
        fx->outGain[ch] = static_cast<s32>(fx->output[ch] * 128 / 100);
        fx->line[ch] = allocLine<s32>(fx->length[ch]);
        ok = fx->line[ch] != nullptr;
    }
    if (!ok) {
        AXFXDelayShutdown(fx);
        return FALSE;
    }
    fx->active = 0;
    return TRUE;
}

void AXFXDelayShutdown(AXFX_DELAY* fx) {
    InterruptLock lock;
    fx->active = 1;
    for (s32*& line : fx->line) {
        freeLine(line);
    }
}

BOOL AXFXDelaySettings(AXFX_DELAY* fx) {
    InterruptLock lock;
    AXFXDelayShutdown(fx);
    return AXFXDelayInit(fx);
}

void AXFXDelayCallback(void* chans, void* context) {
    AXFX_DELAY* fx = static_cast<AXFX_DELAY*>(context);
    s32* const* channels = static_cast<s32* const*>(chans);
    if (fx->active != 0) {
        silence(channels, 3);
        return;
    }

    for (int ch = 0; ch < 3; ch++) {
        for (int i = 0; i < AX_SAMPLES_PER_FRAME; i++) {
            s32& slot = fx->line[ch][fx->curPos[ch]];
            const s64 delayed = slot;
            slot = channels[ch][i] +
                   static_cast<s32>((delayed * fx->feedbackGain[ch]) >> 7);
            channels[ch][i] =
                static_cast<s32>((delayed * fx->outGain[ch]) >> 7);
            advance(fx->curPos[ch], fx->length[ch]);
        }
    }
}

} // extern "C"
