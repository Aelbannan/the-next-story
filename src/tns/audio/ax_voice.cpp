// The voices of AX (AXAlloc.h, AXVPB.h).
//
// The game changes its copy of a voice, the AXVPB, and marks the changes in
// AXVPB::sync. syncVoice() carries them over at the start of a frame.

#include "ax_internal.hpp"

#include "../os/os_internal.hpp"

#include <cmath>

using tns::os::InterruptLock;

namespace {

AXVPB sVoices[AX_VOICE_MAX];
u32 sMaxDspCycles;

// The voices of a priority, the newest first
struct VoiceList {
    AXVPB* head;
    AXVPB* tail;

    void pushFront(AXVPB* vpb) {
        vpb->prev = nullptr;
        vpb->next = head;
        (head != nullptr ? head->prev : tail) = vpb;
        head = vpb;
    }

    void remove(AXVPB* vpb) {
        (vpb->prev != nullptr ? vpb->prev->next : head) = vpb->next;
        (vpb->next != nullptr ? vpb->next->prev : tail) = vpb->prev;
        vpb->prev = nullptr;
        vpb->next = nullptr;
    }
};

VoiceList sLists[AX_PRIORITY_MAX + 1];

void moveVoice(AXVPB* vpb, u32 priority) {
    sLists[vpb->priority].remove(vpb);
    sLists[priority].pushFront(vpb);
    vpb->priority = priority;
}

// Of a voice in use: AX_PRIORITY_FREE is not one of them.
u32 clampPriority(u32 priority) {
    if (priority < AX_PRIORITY_MIN) {
        return AX_PRIORITY_MIN;
    }
    return priority > AX_PRIORITY_MAX ? AX_PRIORITY_MAX : priority;
}

void setDefaults(AXVPB* vpb) {
    AXPB& pb = vpb->pb;
    pb.state = AX_VOICE_STOP;
    pb.itd.flag = 0;
    pb.lpf.on = 0;
    pb.biquad.on = 0;
    pb.remote = 0;
    pb.rmtIIR.lpf.on = 0;
    pb.rmtSrc = AXPBRMTSRC();
    vpb->sync = AX_PBSYNC_STATE | AX_PBSYNC_ITD | AX_PBSYNC_LPF |
                AX_PBSYNC_BIQUAD | AX_PBSYNC_REMOTE | AX_PBSYNC_RMTSRC |
                AX_PBSYNC_RMTIIR;
}

// The addresses that the game changed on their own. All of them together count
// as AX_PBSYNC_ADDR, which then already covers them.
void markAddress(AXVPB* vpb, u32 flag) {
    if (!(vpb->sync & AX_PBSYNC_ADDR)) {
        vpb->sync |= flag;
    }
}

} // namespace

namespace tns {
namespace audio {

void resetVoices() {
    for (VoiceList& list : sLists) {
        list = VoiceList();
    }
    for (u32 i = 0; i < AX_VOICE_MAX; i++) {
        AXVPB* vpb = &sVoices[i];
        *vpb = AXVPB();
        vpb->index = i;
        setDefaults(vpb);
        vpb->priority = AX_PRIORITY_FREE;
        sLists[AX_PRIORITY_FREE].pushFront(vpb);
    }
    sMaxDspCycles = OS_BUS_CLOCK_SPEED / 667;
}

AXVPB* firstVoice(u32 priority) {
    return sLists[priority].head;
}

void dropVoice(AXVPB& vpb) {
    vpb.pb.state = AX_VOICE_STOP;
    if (vpb.callback != nullptr) {
        vpb.callback(&vpb);
    }
    // The callback may have freed it
    if (vpb.priority != AX_PRIORITY_FREE) {
        moveVoice(&vpb, AX_PRIORITY_FREE);
    }
}

bool hasDspTime() {
    return sMaxDspCycles != 0;
}

void syncVoice(AXVPB& vpb, AXPB& dsp) {
    AXPB& pb = vpb.pb;
    const u32 sync = vpb.sync;
    const u16 dspState = dsp.state;
    const AXPBADDR dspAddr = dsp.addr;
    const u16 dspVolume = dsp.ve.currentVolume;

    if (sync & AX_PBSYNC_ALL) {
        dsp = pb;
        vpb.sync = 0;
        return;
    }

    if (sync & AX_PBSYNC_SELECT) {
        dsp.srcSelect = pb.srcSelect;
        dsp.coefSelect = pb.coefSelect;
    }
    if (sync & AX_PBSYNC_MIXER_CTRL) {
        dsp.mixerCtrl = pb.mixerCtrl;
    }
    if (sync & AX_PBSYNC_STATE) {
        dsp.state = pb.state;
    } else {
        pb.state = dspState;
    }
    if (sync & AX_PBSYNC_TYPE) {
        dsp.type = pb.type;
    }
    if (sync & AX_PBSYNC_MIX) {
        dsp.mix = pb.mix;
    }
    if (sync & AX_PBSYNC_DPOP) {
        dsp.dpop = pb.dpop;
    }

    if (sync & AX_PBSYNC_VE_DELTA) {
        pb.ve.currentVolume = dspVolume;
        dsp.ve.currentDelta = pb.ve.currentDelta;
    } else if (sync & AX_PBSYNC_VE) {
        dsp.ve = pb.ve;
    } else if (sync == 0) {
        pb.ve.currentVolume = dspVolume;
    }

    const u32 partial = AX_PBSYNC_LOOP_FLAG | AX_PBSYNC_LOOP_ADDR |
                        AX_PBSYNC_END_ADDR | AX_PBSYNC_CURR_ADDR;
    if ((sync & AX_PBSYNC_ADDR) && !(sync & partial)) {
        dsp.addr = pb.addr;
    } else {
        if (sync & AX_PBSYNC_LOOP_FLAG) {
            dsp.addr.loopFlag = pb.addr.loopFlag;
        }
        if (sync & AX_PBSYNC_LOOP_ADDR) {
            dsp.addr.loopAddressHi = pb.addr.loopAddressHi;
            dsp.addr.loopAddressLo = pb.addr.loopAddressLo;
        }
        if (sync & AX_PBSYNC_END_ADDR) {
            dsp.addr.endAddressHi = pb.addr.endAddressHi;
            dsp.addr.endAddressLo = pb.addr.endAddressLo;
        }
        if (sync & AX_PBSYNC_CURR_ADDR) {
            dsp.addr.currentAddressHi = pb.addr.currentAddressHi;
            dsp.addr.currentAddressLo = pb.addr.currentAddressLo;
        } else {
            pb.addr.currentAddressHi = dspAddr.currentAddressHi;
            pb.addr.currentAddressLo = dspAddr.currentAddressLo;
        }
    }

    if (sync & AX_PBSYNC_ADPCM) {
        dsp.adpcm = pb.adpcm;
    }
    // nw4r can mark a whole block and a part of it in the same frame: the whole
    // block has the part too.
    if (sync & AX_PBSYNC_SRC) {
        dsp.src = pb.src;
    } else if (sync & AX_PBSYNC_SRC_RATIO) {
        dsp.src.ratioHi = pb.src.ratioHi;
        dsp.src.ratioLo = pb.src.ratioLo;
    }
    if (sync & AX_PBSYNC_ADPCM_LOOP) {
        dsp.adpcmLoop = pb.adpcmLoop;
    }

    if (sync & AX_PBSYNC_LPF) {
        dsp.lpf = pb.lpf;
    } else if (sync & AX_PBSYNC_LPF_COEFS) {
        dsp.lpf.a0 = pb.lpf.a0;
        dsp.lpf.b0 = pb.lpf.b0;
    }
    if (sync & AX_PBSYNC_BIQUAD) {
        dsp.biquad = pb.biquad;
    } else if (sync & AX_PBSYNC_BIQUAD_COEFS) {
        dsp.biquad.b0 = pb.biquad.b0;
        dsp.biquad.b1 = pb.biquad.b1;
        dsp.biquad.b2 = pb.biquad.b2;
        dsp.biquad.a1 = pb.biquad.a1;
        dsp.biquad.a2 = pb.biquad.a2;
    }

    if (sync & AX_PBSYNC_REMOTE) {
        dsp.remote = pb.remote;
    }
    if (sync & AX_PBSYNC_RMT_MIXER_CTRL) {
        dsp.rmtMixerCtrl = pb.rmtMixerCtrl;
    }
    if (sync & AX_PBSYNC_RMTMIX) {
        dsp.rmtMix = pb.rmtMix;
    }
    if (sync & AX_PBSYNC_RMTSRC) {
        dsp.rmtSrc = pb.rmtSrc;
    }

    vpb.sync = 0;
}

} // namespace audio
} // namespace tns

extern "C" {

s32 AXGetMaxVoices(void) {
    return AX_VOICE_MAX;
}

void AXSetMaxDspCycles(u32 num) {
    InterruptLock lock;
    sMaxDspCycles = num;
}

AXVPB* AXAcquireVoice(u32 prio, AXVoiceCallback callback, u32 userContext) {
    InterruptLock lock;
    prio = clampPriority(prio);

    AXVPB* vpb = sLists[AX_PRIORITY_FREE].head;
    if (vpb != nullptr) {
        moveVoice(vpb, prio);
    } else {
        // The oldest voice of the lowest priority
        for (u32 i = AX_PRIORITY_MIN; vpb == nullptr && i < prio; i++) {
            vpb = sLists[i].tail;
        }
        if (vpb == nullptr) {
            return nullptr;
        }

        // It has its new place before the old owner knows of it: the callback
        // may acquire a voice itself, and must not get this one.
        const AXVoiceCallback oldCallback = vpb->callback;
        moveVoice(vpb, prio);
        vpb->callback = nullptr;
        if (vpb->pb.state == AX_VOICE_RUN) {
            vpb->depop = TRUE;
        }
        if (oldCallback != nullptr) {
            oldCallback(vpb);
        }
        if (vpb->priority != prio) {
            // The callback has freed it.
            moveVoice(vpb, prio);
        }
    }

    vpb->callback = callback;
    vpb->userContext = userContext;
    setDefaults(vpb);
    return vpb;
}

void AXFreeVoice(AXVPB* vpb) {
    InterruptLock lock;
    if (vpb->pb.state == AX_VOICE_RUN) {
        vpb->depop = TRUE;
    }
    setDefaults(vpb);
    moveVoice(vpb, AX_PRIORITY_FREE);
}

void AXSetVoicePriority(AXVPB* vpb, u32 prio) {
    InterruptLock lock;
    moveVoice(vpb, clampPriority(prio));
}

void AXSetVoiceState(AXVPB* vpb, u16 state) {
    InterruptLock lock;
    if (vpb->pb.state == state) {
        return;
    }
    vpb->pb.state = state;
    vpb->sync |= AX_PBSYNC_STATE;
    if (state == AX_VOICE_STOP) {
        vpb->depop = TRUE;
    }
}

void AXSetVoiceType(AXVPB* vpb, u16 type) {
    InterruptLock lock;
    vpb->pb.type = type;
    vpb->sync |= AX_PBSYNC_TYPE;
}

void AXSetVoiceAddr(AXVPB* vpb, AXPBADDR* addr) {
    InterruptLock lock;
    vpb->pb.addr = *addr;
    vpb->sync &= ~(AX_PBSYNC_LOOP_FLAG | AX_PBSYNC_LOOP_ADDR |
                   AX_PBSYNC_END_ADDR | AX_PBSYNC_CURR_ADDR);
    vpb->sync |= AX_PBSYNC_ADDR;

    // The decoder also plays PCM: without prediction, only with a gain
    if (addr->format != AX_SAMPLE_FORMAT_DSP_ADPCM) {
        vpb->pb.adpcm = AXPBADPCM();
        vpb->pb.adpcm.gain =
            addr->format == AX_SAMPLE_FORMAT_PCM_S8 ? 0x0100 : 0x0800;
    }
    vpb->sync |= AX_PBSYNC_ADPCM;
}

void AXSetVoiceLoop(AXVPB* vpb, u16 loop) {
    InterruptLock lock;
    vpb->pb.addr.loopFlag = loop;
    markAddress(vpb, AX_PBSYNC_LOOP_FLAG);
}

void AXSetVoiceLoopAddr(AXVPB* vpb, u32 addr) {
    InterruptLock lock;
    vpb->pb.addr.loopAddressHi = static_cast<u16>(addr >> 16);
    vpb->pb.addr.loopAddressLo = static_cast<u16>(addr);
    markAddress(vpb, AX_PBSYNC_LOOP_ADDR);
}

void AXSetVoiceEndAddr(AXVPB* vpb, u32 addr) {
    InterruptLock lock;
    vpb->pb.addr.endAddressHi = static_cast<u16>(addr >> 16);
    vpb->pb.addr.endAddressLo = static_cast<u16>(addr);
    markAddress(vpb, AX_PBSYNC_END_ADDR);
}

void AXSetVoiceCurrentOffset(AXVPB* vpb, u32 addr) {
    InterruptLock lock;
    vpb->pb.addr.currentAddressHi = static_cast<u16>(addr >> 16);
    vpb->pb.addr.currentAddressLo = static_cast<u16>(addr);
    markAddress(vpb, AX_PBSYNC_CURR_ADDR);
}

void AXSetVoiceAdpcm(AXVPB* vpb, AXPBADPCM* adpcm) {
    InterruptLock lock;
    vpb->pb.adpcm = *adpcm;
    vpb->sync |= AX_PBSYNC_ADPCM;
}

void AXSetVoiceAdpcmLoop(AXVPB* vpb, AXPBADPCMLOOP* adpcmLoop) {
    InterruptLock lock;
    vpb->pb.adpcmLoop = *adpcmLoop;
    vpb->sync |= AX_PBSYNC_ADPCM_LOOP;
}

void AXSetVoiceSrcType(AXVPB* vpb, u32 type) {
    InterruptLock lock;
    switch (type) {
    case AX_SRC_TYPE_NONE:
        vpb->pb.srcSelect = 2;
        break;
    case AX_SRC_TYPE_LINEAR:
        vpb->pb.srcSelect = 1;
        break;
    case AX_SRC_TYPE_4TAP_8K:
    case AX_SRC_TYPE_4TAP_12K:
    case AX_SRC_TYPE_4TAP_16K:
        vpb->pb.srcSelect = 0;
        vpb->pb.coefSelect = static_cast<u16>(type - AX_SRC_TYPE_4TAP_8K);
        break;
    }
    vpb->sync |= AX_PBSYNC_SELECT;
}

void AXSetVoiceSrc(AXVPB* vpb, AXPBSRC* src) {
    InterruptLock lock;
    vpb->pb.src = *src;
    vpb->sync &= ~AX_PBSYNC_SRC_RATIO;
    vpb->sync |= AX_PBSYNC_SRC;
}

void AXSetVoiceSrcRatio(AXVPB* vpb, f32 ratio) {
    InterruptLock lock;
    const u32 fixed = static_cast<u32>(65536.0f * ratio);
    vpb->pb.src.ratioHi = static_cast<u16>(fixed >> 16);
    vpb->pb.src.ratioLo = static_cast<u16>(fixed);
    if (!(vpb->sync & AX_PBSYNC_SRC)) {
        vpb->sync |= AX_PBSYNC_SRC_RATIO;
    }
}

void AXSetVoiceVe(AXVPB* vpb, AXPBVE* ve) {
    InterruptLock lock;
    vpb->pb.ve = *ve;
    vpb->sync &= ~AX_PBSYNC_VE_DELTA;
    vpb->sync |= AX_PBSYNC_VE;
}

void AXSetVoiceVeDelta(AXVPB* vpb, s16 delta) {
    InterruptLock lock;
    vpb->pb.ve.currentDelta = delta;
    if (!(vpb->sync & AX_PBSYNC_VE)) {
        vpb->sync |= AX_PBSYNC_VE_DELTA;
    }
}

void AXSetVoiceMix(AXVPB* vpb, AXPBMIX* mix) {
    InterruptLock lock;
    vpb->pb.mix = *mix;

    // Every volume and ramp that is not zero needs its bit
    u32 ctrl = 0;
    const auto add = [&ctrl](u16 volume, u16 delta, u32 on, u32 ramp) {
        ctrl |= volume != 0 ? on : 0;
        ctrl |= delta != 0 ? on | ramp : 0;
    };
    add(mix->vL, mix->vDeltaL, AX_MIXER_CTRL_L, AX_MIXER_CTRL_DELTA);
    add(mix->vR, mix->vDeltaR, AX_MIXER_CTRL_R, AX_MIXER_CTRL_DELTA);
    add(mix->vS, mix->vDeltaS, AX_MIXER_CTRL_S, AX_MIXER_CTRL_DELTA_S);
    add(mix->vAuxAL, mix->vDeltaAuxAL, AX_MIXER_CTRL_AL, AX_MIXER_CTRL_DELTA_A);
    add(mix->vAuxAR, mix->vDeltaAuxAR, AX_MIXER_CTRL_AR, AX_MIXER_CTRL_DELTA_A);
    add(mix->vAuxAS, mix->vDeltaAuxAS, AX_MIXER_CTRL_AS,
        AX_MIXER_CTRL_DELTA_AS);
    add(mix->vAuxBL, mix->vDeltaAuxBL, AX_MIXER_CTRL_BL, AX_MIXER_CTRL_DELTA_B);
    add(mix->vAuxBR, mix->vDeltaAuxBR, AX_MIXER_CTRL_BR, AX_MIXER_CTRL_DELTA_B);
    add(mix->vAuxBS, mix->vDeltaAuxBS, AX_MIXER_CTRL_BS,
        AX_MIXER_CTRL_DELTA_BS);
    add(mix->vAuxCL, mix->vDeltaAuxCL, AX_MIXER_CTRL_CL, AX_MIXER_CTRL_DELTA_C);
    add(mix->vAuxCR, mix->vDeltaAuxCR, AX_MIXER_CTRL_CR, AX_MIXER_CTRL_DELTA_C);
    add(mix->vAuxCS, mix->vDeltaAuxCS, AX_MIXER_CTRL_CS,
        AX_MIXER_CTRL_DELTA_CS);
    vpb->pb.mixerCtrl = ctrl;

    vpb->sync |= AX_PBSYNC_MIX | AX_PBSYNC_MIXER_CTRL;
}

void AXSetVoiceRmtOn(AXVPB* vpb, u16 on) {
    InterruptLock lock;
    vpb->pb.remote = on;
    vpb->sync |= AX_PBSYNC_REMOTE;
}

void AXGetLpfCoefs(u16 freq, u16* a, u16* b) {
    const f64 c = 2.0 - std::cos(2.0 * 3.14159265358979323846 * freq /
                                 AX_SAMPLE_RATE);
    *b = static_cast<u16>(32768.0 * (c - std::sqrt(c * c - 1.0)));
    *a = static_cast<u16>(32767 - *b);
}

} // extern "C"
