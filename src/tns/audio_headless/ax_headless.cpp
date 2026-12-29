// Headless AX / AXFX / AI / DSP / WENC: voices can be allocated and set up, but
// nothing is mixed and no audio frame ever elapses.
//
// The AX frame callback and the AI DMA callback are therefore stored but never
// called, and a voice that is started stays in AX_VOICE_RUN.
//
// There is no MIX here: the SDK headers of this game lack it, and neither nw4r nor
// the game calls it. The home button library brings its own mixer (HBMMIX).

// First: the SDK headers would include it inside extern "C"
#include <types.h>

#include <revolution/AI.h>
#include <revolution/AX.h>
#include <revolution/AXFX.h>
#include <revolution/DSP.h>
#include <revolution/OS.h>
#include <revolution/WENC.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace {

// The SDK's own locking. A separate mutex could deadlock: callers hold the
// interrupt lock around AX calls, and voice drop callbacks take it.
class InterruptLock {
public:
    InterruptLock() : mEnabled(OSDisableInterrupts()) {}
    ~InterruptLock() { OSRestoreInterrupts(mEnabled); }
    InterruptLock(const InterruptLock&) = delete;
    InterruptLock& operator=(const InterruptLock&) = delete;

private:
    BOOL mEnabled;
};

AXVPB s_voices[AX_VOICE_MAX];
bool s_voicesReady = false;

struct AuxBus {
    AXAuxCallback callback;
    void* context;
};
AuxBus s_auxA, s_auxB, s_auxC;

std::atomic<AXOutCallback> s_frameCallback{nullptr};
std::atomic<AIDMACallback> s_dmaCallback{nullptr};

std::atomic<bool> s_aiReady{false};
std::atomic<u32> s_dspSampleRate{AI_DSP_32KHZ};
std::atomic<u32> s_dmaLength{0};

std::atomic<bool> s_dspReady{false};

std::atomic<u32> s_outputMode{AX_OUTPUT_STEREO};
std::atomic<u16> s_auxReturnVolumes[3] = {{AX_MAX_VOLUME}, {AX_MAX_VOLUME}, {AX_MAX_VOLUME}};

// Stands for __AXOutAiCallback, which starts the next audio frame on the Wii.
// THPSimpleInit and nw4r::snd chain to the callback that they replace, and take a
// null one for a sound system that is not running.
void onAiDma() {}

AXFXAllocHook s_fxAlloc = std::malloc;
AXFXFreeHook s_fxFree = std::free;

void setVoiceDefaults(AXVPB& vpb) {
    std::memset(&vpb.pb, 0, sizeof(vpb.pb));
    vpb.pb.state = AX_VOICE_STOP;
    vpb.sync = AX_PBSYNC_STATE | AX_PBSYNC_ITD | AX_PBSYNC_LPF | AX_PBSYNC_BIQUAD |
               AX_PBSYNC_REMOTE | AX_PBSYNC_RMTSRC | AX_PBSYNC_RMTIIR;
}

// A voice that is cut off while it plays needs its last sample faded out
void depopIfRunning(AXVPB& vpb) {
    if (vpb.pb.state == AX_VOICE_RUN) {
        vpb.depop = TRUE;
    }
}

void resetVoices() {
    std::memset(s_voices, 0, sizeof(s_voices));
    for (u32 i = 0; i < AX_VOICE_MAX; i++) {
        s_voices[i].index = i;
        s_voices[i].priority = AX_PRIORITY_FREE;
        setVoiceDefaults(s_voices[i]);
    }
    s_voicesReady = true;
}

void registerAux(AuxBus& bus, AXAuxCallback callback, void* context) {
    InterruptLock lock;
    bus = {callback, context};
}

void getAux(const AuxBus& bus, AXAuxCallback* callback, void** context) {
    InterruptLock lock;
    *callback = bus.callback;
    *context = bus.context;
}

} // namespace

extern "C" {

// ---------------------------------------------------------------------------
// AI
// ---------------------------------------------------------------------------

void AIInit(void*) {
    if (!s_aiReady.exchange(true)) {
        s_dmaCallback = nullptr;
        s_dspSampleRate = AI_DSP_32KHZ;
    }
}

BOOL AICheckInit(void) {
    return s_aiReady;
}

AIDMACallback AIRegisterDMACallback(AIDMACallback callback) {
    return s_dmaCallback.exchange(callback);
}

void AIInitDMA(void*, u32 length) {
    s_dmaLength = length;
}
void AIStartDMA(void) {}
void AIStopDMA(void) {}

u32 AIGetDMABytesLeft(void) {
    return 0;
}

// The buffer has no physical address, and its pointer does not fit into 32 bits.
// Only DMA callbacks ask for it, and those are never called.
u32 AIGetDMAStartAddr(void) {
    return 0;
}

u32 AIGetDMALength(void) {
    return s_dmaLength;
}

void AISetDSPSampleRate(u32 rate) {
    s_dspSampleRate = rate;
}

u32 AIGetDSPSampleRate(void) {
    return s_dspSampleRate;
}

// ---------------------------------------------------------------------------
// DSP: takes every mail and task, and never answers
// ---------------------------------------------------------------------------

void DSPInit(void) {
    s_dspReady = true;
}

BOOL DSPCheckInit(void) {
    return s_dspReady;
}

// Whether the DSP has yet to read the last mail
BOOL DSPCheckMailToDSP(void) {
    return FALSE;
}

BOOL DSPCheckMailFromDSP(void) {
    return FALSE;
}

DSPMail DSPReadMailFromDSP(void) {
    return nullptr;
}

void DSPSendMailToDSP(DSPMail) {}
void DSPAssertInt(void) {}

DSPTask* DSPAddTask(DSPTask* task) {
    InterruptLock lock;
    task->state = DSP_TASK_STATE_0;
    task->flags = DSP_TASK_ACTIVE;
    return task;
}

DSPTask* DSPCancelTask(DSPTask* task) {
    InterruptLock lock;
    task->flags = task->flags | DSP_TASK_CANCELED;
    return task;
}

DSPTask* DSPAssertTask(DSPTask* task) {
    return task;
}

// ---------------------------------------------------------------------------
// AX: setup and output
// ---------------------------------------------------------------------------

void AXInit(void) {
    InterruptLock lock;
    if (!s_voicesReady) {
        resetVoices();
        AIInit(nullptr); // or else a later call would remove the callback
        s_dmaCallback = onAiDma;
    }
}

void AXInitEx(u32) {
    AXInit();
}

BOOL AXIsInit(void) {
    InterruptLock lock;
    return s_voicesReady;
}

AXOutCallback AXRegisterCallback(AXOutCallback callback) {
    return s_frameCallback.exchange(callback);
}

void AXSetMode(u32 mode) {
    s_outputMode = mode;
}
u32 AXGetMode(void) {
    return s_outputMode;
}

void AXSetCompressor(BOOL) {}
void AXSetMaxDspCycles(u32) {}
void AXSetMasterVolume(u16) {}

void AXSetAuxAReturnVolume(u16 volume) {
    s_auxReturnVolumes[0] = volume;
}
u16 AXGetAuxAReturnVolume(void) {
    return s_auxReturnVolumes[0];
}
void AXSetAuxBReturnVolume(u16 volume) {
    s_auxReturnVolumes[1] = volume;
}
u16 AXGetAuxBReturnVolume(void) {
    return s_auxReturnVolumes[1];
}
void AXSetAuxCReturnVolume(u16 volume) {
    s_auxReturnVolumes[2] = volume;
}
u16 AXGetAuxCReturnVolume(void) {
    return s_auxReturnVolumes[2];
}

void AXRegisterAuxACallback(AXAuxCallback callback, void* context) {
    registerAux(s_auxA, callback, context);
}
void AXRegisterAuxBCallback(AXAuxCallback callback, void* context) {
    registerAux(s_auxB, callback, context);
}
void AXRegisterAuxCCallback(AXAuxCallback callback, void* context) {
    registerAux(s_auxC, callback, context);
}

void AXGetAuxACallback(AXAuxCallback* callback, void** context) {
    getAux(s_auxA, callback, context);
}
void AXGetAuxBCallback(AXAuxCallback* callback, void** context) {
    getAux(s_auxB, callback, context);
}
void AXGetAuxCCallback(AXAuxCallback* callback, void** context) {
    getAux(s_auxC, callback, context);
}

// The remote speaker stream never has any samples
s32 AXRmtGetSamplesLeft(void) {
    return 0;
}
s32 AXRmtGetSamples(s32, s16*, s32) {
    return 0;
}
s32 AXRmtAdvancePtr(s32) {
    return 0;
}

// ---------------------------------------------------------------------------
// AX: voices
// ---------------------------------------------------------------------------

s32 AXGetMaxVoices(void) {
    return AX_VOICE_MAX;
}

// Takes a free voice or else drops the one with the lowest priority below prio.
// Null only if every voice is in use at prio or higher, as on the Wii.
AXVPB* AXAcquireVoice(u32 prio, AXVoiceCallback callback, u32 userContext) {
    InterruptLock lock;
    AXInit(); // if the game has not done it
    // 0 marks free voices. Neither 0 nor the minimum can drop another voice.
    prio = std::max<u32>(prio, AX_PRIORITY_MIN);

    AXVPB* best = nullptr;
    for (AXVPB& vpb : s_voices) {
        if ((vpb.priority == AX_PRIORITY_FREE || vpb.priority < prio) &&
            (best == nullptr || vpb.priority < best->priority)) {
            best = &vpb;
        }
    }
    if (best == nullptr) {
        return nullptr;
    }

    // The voice belongs to the new owner before the old one hears of it, so that
    // the callback can acquire voices itself
    const bool dropped = best->priority != AX_PRIORITY_FREE;
    const AXVoiceCallback dropCallback = best->callback;
    best->priority = prio;
    best->callback = nullptr;
    if (dropped) {
        depopIfRunning(*best);
        if (dropCallback != nullptr) {
            dropCallback(best);
        }
    }

    setVoiceDefaults(*best);
    best->priority = prio; // the callback may have freed the voice
    best->callback = callback;
    best->userContext = userContext;
    return best;
}

void AXFreeVoice(AXVPB* vpb) {
    InterruptLock lock;
    depopIfRunning(*vpb);
    setVoiceDefaults(*vpb);
    vpb->priority = AX_PRIORITY_FREE;
    vpb->callback = nullptr;
}

void AXSetVoicePriority(AXVPB* vpb, u32 prio) {
    InterruptLock lock;
    vpb->priority = std::max<u32>(prio, AX_PRIORITY_MIN); // 0 would free it
}

void AXSetVoiceState(AXVPB* vpb, u16 state) {
    InterruptLock lock;
    if (vpb->pb.state != state) {
        vpb->pb.state = state;
        vpb->sync |= AX_PBSYNC_STATE;
        if (state == AX_VOICE_STOP) {
            vpb->depop = TRUE;
        }
    }
}

void AXSetVoiceAddr(AXVPB* vpb, AXPBADDR* addr) {
    InterruptLock lock;
    vpb->pb.addr = *addr;

    if (addr->format == AX_SAMPLE_FORMAT_PCM_S16 || addr->format == AX_SAMPLE_FORMAT_PCM_S8) {
        // PCM goes through the ADPCM decoder with a fixed gain
        std::memset(&vpb->pb.adpcm, 0, sizeof(vpb->pb.adpcm));
        vpb->pb.adpcm.gain = addr->format == AX_SAMPLE_FORMAT_PCM_S16 ? 0x0800 : 0x0100;
    }

    vpb->sync &= ~(AX_PBSYNC_LOOP_FLAG | AX_PBSYNC_LOOP_ADDR | AX_PBSYNC_END_ADDR |
                   AX_PBSYNC_CURR_ADDR);
    vpb->sync |= AX_PBSYNC_ADDR | AX_PBSYNC_ADPCM;
}

void AXGetLpfCoefs(u16 freq, u16* a, u16* b) {
    const f32 k =
        2.0f - static_cast<f32>(std::cos(2.0 * 3.14159265358979323846 * freq / AX_SAMPLE_RATE));
    const f32 r = k - static_cast<f32>(std::sqrt(k * k - 1.0f));

    *b = static_cast<u16>(32768.0f * r);
    *a = static_cast<u16>(32767 - *b);
}

// ---------------------------------------------------------------------------
// AXFX: effects that need no memory, always succeed and pass audio through
// ---------------------------------------------------------------------------

void AXFXSetHooks(AXFXAllocHook alloc, AXFXFreeHook free) {
    s_fxAlloc = alloc;
    s_fxFree = free;
}

void AXFXGetHooks(AXFXAllocHook* alloc, AXFXFreeHook* free) {
    *alloc = s_fxAlloc;
    *free = s_fxFree;
}

u32 AXFXChorusGetMemSize(const AXFX_CHORUS*) { return 0; }
BOOL AXFXChorusInit(AXFX_CHORUS*) { return TRUE; }
BOOL AXFXChorusSettings(AXFX_CHORUS*) { return TRUE; }
BOOL AXFXChorusShutdown(AXFX_CHORUS*) { return TRUE; }
void AXFXChorusCallback(void*, void*) {}

u32 AXFXChorusExpGetMemSize(const AXFX_CHORUS_EXP*) { return 0; }
BOOL AXFXChorusExpInit(AXFX_CHORUS_EXP*) { return TRUE; }
BOOL AXFXChorusExpSettings(AXFX_CHORUS_EXP*) { return TRUE; }
BOOL AXFXChorusExpSettingsUpdate(AXFX_CHORUS_EXP*) { return TRUE; }
void AXFXChorusExpShutdown(AXFX_CHORUS_EXP*) {}
void AXFXChorusExpCallback(AXFX_BUS*, AXFX_CHORUS_EXP*) {}

u32 AXFXChorusExpGetMemSizeDpl2(const AXFX_CHORUS_EXP_DPL2*) { return 0; }
BOOL AXFXChorusExpInitDpl2(AXFX_CHORUS_EXP_DPL2*) { return TRUE; }
BOOL AXFXChorusExpSettingsUpdateDpl2(AXFX_CHORUS_EXP_DPL2*) { return TRUE; }
void AXFXChorusExpShutdownDpl2(AXFX_CHORUS_EXP_DPL2*) {}
void AXFXChorusExpCallbackDpl2(AXFX_BUS_DPL2*, AXFX_CHORUS_EXP_DPL2*) {}

u32 AXFXDelayGetMemSize(const AXFX_DELAY*) { return 0; }
BOOL AXFXDelayInit(AXFX_DELAY*) { return TRUE; }
BOOL AXFXDelaySettings(AXFX_DELAY*) { return TRUE; }
void AXFXDelayShutdown(AXFX_DELAY*) {}
void AXFXDelayCallback(void*, void*) {}

u32 AXFXDelayExpGetMemSize(AXFX_DELAY_EXP*) { return 0; }
BOOL AXFXDelayExpInit(AXFX_DELAY_EXP*) { return TRUE; }
BOOL AXFXDelayExpSettings(AXFX_DELAY_EXP*) { return TRUE; }
BOOL AXFXDelayExpSettingsUpdate(AXFX_DELAY_EXP*) { return TRUE; }
void AXFXDelayExpShutdown(AXFX_DELAY_EXP*) {}
void AXFXDelayExpCallback(AXFX_BUS*, AXFX_DELAY_EXP*) {}

u32 AXFXDelayExpGetMemSizeDpl2(AXFX_DELAY_EXP_DPL2*) { return 0; }
BOOL AXFXDelayExpInitDpl2(AXFX_DELAY_EXP_DPL2*) { return TRUE; }
BOOL AXFXDelayExpSettingsDpl2(AXFX_DELAY_EXP_DPL2*) { return TRUE; }
BOOL AXFXDelayExpSettingsUpdateDpl2(AXFX_DELAY_EXP_DPL2*) { return TRUE; }
void AXFXDelayExpShutdownDpl2(AXFX_DELAY_EXP_DPL2*) {}
void AXFXDelayExpCallbackDpl2(AXFX_BUS_DPL2*, AXFX_DELAY_EXP_DPL2*) {}

u32 AXFXReverbHiGetMemSize(AXFX_REVERBHI*) { return 0; }
BOOL AXFXReverbHiInit(AXFX_REVERBHI*) { return TRUE; }
BOOL AXFXReverbHiSettings(AXFX_REVERBHI*) { return TRUE; }
BOOL AXFXReverbHiShutdown(AXFX_REVERBHI*) { return TRUE; }
void AXFXReverbHiCallback(void*, void*) {}

u32 AXFXReverbHiGetMemSizeDpl2(AXFX_REVERBHI_DPL2*) { return 0; }
BOOL AXFXReverbHiInitDpl2(AXFX_REVERBHI_DPL2*) { return TRUE; }
BOOL AXFXReverbHiSettingsDpl2(AXFX_REVERBHI_DPL2*) { return TRUE; }
BOOL AXFXReverbHiShutdownDpl2(AXFX_REVERBHI_DPL2*) { return TRUE; }
void AXFXReverbHiCallbackDpl2(void*, void*) {}

u32 AXFXReverbHiExpGetMemSize(const AXFX_REVERBHI_EXP*) { return 0; }
BOOL AXFXReverbHiExpInit(AXFX_REVERBHI_EXP*) { return TRUE; }
BOOL AXFXReverbHiExpSettings(AXFX_REVERBHI_EXP*) { return TRUE; }
void AXFXReverbHiExpShutdown(AXFX_REVERBHI_EXP*) {}
void AXFXReverbHiExpCallback(AXFX_BUS*, AXFX_REVERBHI_EXP*) {}

u32 AXFXReverbHiExpGetMemSizeDpl2(const AXFX_REVERBHI_EXP_DPL2*) { return 0; }
BOOL AXFXReverbHiExpInitDpl2(AXFX_REVERBHI_EXP_DPL2*) { return TRUE; }
BOOL AXFXReverbHiExpSettingsDpl2(AXFX_REVERBHI_EXP_DPL2*) { return TRUE; }
void AXFXReverbHiExpShutdownDpl2(AXFX_REVERBHI_EXP_DPL2*) {}
void AXFXReverbHiExpCallbackDpl2(AXFX_BUS_DPL2*, AXFX_REVERBHI_EXP_DPL2*) {}

u32 AXFXReverbStdExpGetMemSize(AXFX_REVERBSTD_EXP*) { return 0; }
BOOL AXFXReverbStdExpInit(AXFX_REVERBSTD_EXP*) { return TRUE; }
BOOL AXFXReverbStdExpSettings(AXFX_REVERBSTD_EXP*) { return TRUE; }
BOOL AXFXReverbStdExpSettingsUpdate(AXFX_REVERBSTD_EXP*) { return TRUE; }
void AXFXReverbStdExpShutdown(AXFX_REVERBSTD_EXP*) {}
void AXFXReverbStdExpCallback(AXFX_BUS*, AXFX_REVERBSTD_EXP*) {}

u32 AXFXReverbStdExpGetMemSizeDpl2(AXFX_REVERBSTD_EXP_DPL2*) { return 0; }
BOOL AXFXReverbStdExpInitDpl2(AXFX_REVERBSTD_EXP_DPL2*) { return TRUE; }
BOOL AXFXReverbStdExpSettingsDpl2(AXFX_REVERBSTD_EXP_DPL2*) { return TRUE; }
BOOL AXFXReverbStdExpSettingsUpdateDpl2(AXFX_REVERBSTD_EXP_DPL2*) { return TRUE; }
void AXFXReverbStdExpShutdownDpl2(AXFX_REVERBSTD_EXP_DPL2*) {}
void AXFXReverbStdExpCallbackDpl2(AXFX_BUS_DPL2*, AXFX_REVERBSTD_EXP_DPL2*) {}

// ---------------------------------------------------------------------------
// WENC: Wii remote speaker ADPCM. The output is discarded, so encode silence.
// ---------------------------------------------------------------------------

s32 WENCGetEncodeData(WENCInfo* info, u32 flag, const s16*, s32 samples, u8* adpcmData) {
    if (samples <= 0) {
        return 0;
    }
    if ((flag & WENC_FLAG_USER_INFO) == 0) {
        std::memset(info, 0, sizeof(*info));
        info->dl = 127; // initial step size
    }
    std::memset(adpcmData, 0, static_cast<size_t>((samples + 1) / 2));
    return samples;
}

} // extern "C"
