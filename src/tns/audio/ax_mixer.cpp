// The work of the DSP (AXOut.h, AXAux.h, AXCL.h): turns the voices into one
// frame of stereo samples.
//
// Each running voice is decoded and resampled to 32 kHz, goes through its
// envelope and filters, and is added to up to twelve buffers: left, right and
// surround of the main mix and of the sends A, B and C. The callback of a send
// replaces its buffers by the output of an effect, which is added to the main
// mix.
//
// The real library runs the effects on the frame before last. Here they run on
// the same frame, so they are heard 6 ms earlier.

#include "ax_internal.hpp"

#include "../os/os_internal.hpp"

#include <tns/arena.hpp>

#include <algorithm>
#include <cstring>

using tns::os::InterruptLock;

namespace {

constexpr int FRAME = AX_SAMPLES_PER_FRAME;
constexpr int FRAME_RMT = AX_SAMPLES_PER_FRAME_RMT;

AXPB sDspVoices[AX_VOICE_MAX];

s32 clamp16(s32 x) {
    return std::clamp<s32>(x, -0x8000, 0x7FFF);
}

s32 clamp16(s64 x) {
    return static_cast<s32>(std::clamp<s64>(x, -0x8000, 0x7FFF));
}

s16 toS16(u16 x) {
    return static_cast<s16>(x);
}

// Multiplies by a volume, where 0x8000 is 1.0
s32 scale(s32 sample, u16 volume) {
    return static_cast<s32>((static_cast<s64>(sample) * volume) >> 15);
}

/******************************************************************************
 *
 * Memory
 *
 ******************************************************************************/

// A byte of the console's memory. Voices can run past the end of their data,
// so an address outside of it is not worth a report, unlike in the arena.
bool readByte(u32 physical, u8* out) {
    using namespace tns::arena;
    if (physical < MEM1_SIZE ||
        (physical >= MEM2_OFFSET && physical < TOTAL_SIZE)) {
        *out = base()[physical];
        return true;
    }
    *out = 0;
    return false;
}

/******************************************************************************
 *
 * Decoder
 *
 ******************************************************************************/

// Reads the samples of a voice at the rate of its data. The position counts
// nibbles, bytes or 16-bit words, depending on the format, and the end address
// is that of the last sample.
class Decoder {
public:
    explicit Decoder(AXPB& pb)
        : mPb(pb), mCurrent(join(pb.addr.currentAddressHi,
                                 pb.addr.currentAddressLo)),
          mEnd(join(pb.addr.endAddressHi, pb.addr.endAddressLo)) {}

    ~Decoder() {
        mPb.addr.currentAddressHi = static_cast<u16>(mCurrent >> 16);
        mPb.addr.currentAddressLo = static_cast<u16>(mCurrent);
    }

    // The next sample, or silence once the voice has stopped.
    s16 read() {
        if (mPb.state != AX_VOICE_RUN) {
            return 0;
        }

        s32 sample = 0;
        bool valid = false;
        switch (mPb.addr.format) {
        case AX_SAMPLE_FORMAT_PCM_S16:
            valid = readPcm16(&sample);
            break;
        case AX_SAMPLE_FORMAT_PCM_S8:
            valid = readPcm8(&sample);
            break;
        default:
            valid = readAdpcm(&sample);
            break;
        }
        if (!valid) {
            mPb.state = AX_VOICE_STOP;
            return 0;
        }

        mPb.adpcm.yn2 = mPb.adpcm.yn1;
        mPb.adpcm.yn1 = static_cast<u16>(sample);
        mCurrent++;
        if (isPastEnd()) {
            handleEnd();
        }
        return static_cast<s16>(sample);
    }

private:
    static u32 join(u16 hi, u16 lo) {
        return static_cast<u32>(hi) << 16 | lo;
    }

    bool readPcm16(s32* out) {
        if (mCurrent > 0x7FFFFFFF) {
            return false;
        }
        u8 hi;
        u8 lo;
        const bool valid =
            readByte(mCurrent * 2, &hi) && readByte(mCurrent * 2 + 1, &lo);
        if (valid) {
            const s16 raw = static_cast<s16>(hi << 8 | lo);
            *out = clamp16((static_cast<s32>(raw) * toS16(mPb.adpcm.gain)) >> 11);
        }
        return valid;
    }

    bool readPcm8(s32* out) {
        u8 raw;
        const bool valid = readByte(mCurrent, &raw);
        *out = clamp16(static_cast<s32>(static_cast<s8>(raw)) *
                       toS16(mPb.adpcm.gain));
        return valid;
    }

    bool readAdpcm(s32* out) {
        // The first byte of each eight is the header of the next 14 samples
        if (mCurrent % AX_ADPCM_NIBBLES_PER_FRAME == 0) {
            u8 header;
            if (!readByte(mCurrent / 2, &header)) {
                return false;
            }
            mPb.adpcm.pred_scale = header;
            mCurrent += 2;
        }

        u8 byte;
        if (!readByte(mCurrent / 2, &byte)) {
            return false;
        }
        s32 nibble = mCurrent % 2 == 0 ? byte >> 4 : byte & 0xF;
        if (nibble >= 8) {
            nibble -= 16;
        }

        const AXPBADPCM& adpcm = mPb.adpcm;
        const u16* coefs = adpcm.a[adpcm.pred_scale >> 4 & 7];
        const s64 predicted =
            static_cast<s64>(toS16(coefs[0])) * toS16(adpcm.yn1) +
            static_cast<s64>(toS16(coefs[1])) * toS16(adpcm.yn2);
        *out = clamp16(static_cast<s64>(nibble) *
                           (1 << (adpcm.pred_scale & 0xF)) +
                       ((predicted + 0x400) >> 11));
        return true;
    }

    // An end address on the header of an ADPCM block, which holds no sample,
    // means the last sample before it.
    bool isPastEnd() const {
        if (mPb.addr.format == AX_SAMPLE_FORMAT_DSP_ADPCM &&
            mEnd % AX_ADPCM_NIBBLES_PER_FRAME < 2) {
            return mCurrent == mEnd - mEnd % AX_ADPCM_NIBBLES_PER_FRAME;
        }
        return mCurrent == mEnd + 1;
    }

    // The address jumps to the loop in any case. nw4r depends on it: it points
    // the loop of a voice that does not repeat at a block of zeros and finds
    // out there that the voice has finished.
    void handleEnd() {
        mCurrent = join(mPb.addr.loopAddressHi, mPb.addr.loopAddressLo);
        if (mPb.addr.loopFlag == 0) {
            mPb.state = AX_VOICE_STOP;
            return;
        }
        if (mPb.addr.format != AX_SAMPLE_FORMAT_DSP_ADPCM) {
            return;
        }
        mPb.adpcm.pred_scale = mPb.adpcmLoop.loop_pred_scale;
        // The data of a stream goes on where the loop starts
        if (mPb.type != AX_VOICE_STREAM) {
            mPb.adpcm.yn1 = mPb.adpcmLoop.loop_yn1;
            mPb.adpcm.yn2 = mPb.adpcmLoop.loop_yn2;
        }
    }

    AXPB& mPb;
    u32 mCurrent;
    const u32 mEnd;
};

// Fills a frame at 32 kHz. Every type of interpolation except for none is
// linear here; the console also has filters with four taps.
void resample(AXPB& pb, s32* out) {
    constexpr u16 SRC_SELECT_NONE = 2;

    Decoder decoder(pb);
    AXPBSRC& src = pb.src;
    const auto advance = [&decoder, &src] {
        std::copy(src.last_samples + 1, src.last_samples + 4,
                  src.last_samples);
        src.last_samples[3] = static_cast<u16>(decoder.read());
    };

    if (pb.srcSelect == SRC_SELECT_NONE) {
        for (int i = 0; i < FRAME; i++) {
            advance();
            out[i] = toS16(src.last_samples[3]);
        }
        return;
    }

    const u32 ratio = static_cast<u32>(src.ratioHi) << 16 | src.ratioLo;
    u64 position = src.currentAddressFrac;
    for (int i = 0; i < FRAME; i++) {
        for (position += ratio; position >= 0x10000; position -= 0x10000) {
            advance();
        }
        const s32 from = toS16(src.last_samples[2]);
        const s32 to = toS16(src.last_samples[3]);
        out[i] = from + static_cast<s32>((static_cast<s64>(to - from) *
                                          static_cast<s64>(position)) >>
                                         16);
    }
    src.currentAddressFrac = static_cast<u16>(position);
}

/******************************************************************************
 *
 * Envelope and filters
 *
 ******************************************************************************/

void applyEnvelope(AXPBVE& ve, s32* samples) {
    for (int i = 0; i < FRAME; i++) {
        samples[i] = clamp16(scale(samples[i], ve.currentVolume));
        ve.currentVolume = static_cast<u16>(ve.currentVolume + ve.currentDelta);
    }
}

void applyLpf(AXPBLPF& lpf, s32* samples) {
    s32 y = toS16(lpf.yn1);
    for (int i = 0; i < FRAME; i++) {
        y = clamp16((static_cast<s64>(samples[i]) * lpf.a0 +
                     static_cast<s64>(y) * lpf.b0) >>
                    15);
        samples[i] = y;
    }
    lpf.yn1 = static_cast<u16>(y);
}

void applyBiquad(AXPBBIQUAD& biquad, s32* samples) {
    for (int i = 0; i < FRAME; i++) {
        const s64 sum =
            static_cast<s64>(samples[i]) * toS16(biquad.b0) +
            static_cast<s64>(toS16(biquad.xn1)) * toS16(biquad.b1) +
            static_cast<s64>(toS16(biquad.xn2)) * toS16(biquad.b2) +
            static_cast<s64>(toS16(biquad.yn1)) * toS16(biquad.a1) +
            static_cast<s64>(toS16(biquad.yn2)) * toS16(biquad.a2);
        const s32 y = clamp16(sum >> 14);
        biquad.xn2 = biquad.xn1;
        biquad.xn1 = static_cast<u16>(samples[i]);
        biquad.yn2 = biquad.yn1;
        biquad.yn1 = static_cast<u16>(y);
        samples[i] = y;
    }
}

/******************************************************************************
 *
 * Mixing
 *
 ******************************************************************************/

enum Bus { MAIN, AUX_A, AUX_B, AUX_C, BUS_NUM };
enum Channel { LEFT, RIGHT, SURROUND, CHANNEL_NUM };

// Where the volume of a buffer is in the voice
struct Send {
    u16 AXPBMIX::* volume;
    u16 AXPBMIX::* delta;
    s16 AXPBDPOP::* depop;
    u32 on;
    u32 ramp;
};

const Send sSends[BUS_NUM][CHANNEL_NUM] = {
    {{&AXPBMIX::vL, &AXPBMIX::vDeltaL, &AXPBDPOP::aL, AX_MIXER_CTRL_L,
      AX_MIXER_CTRL_DELTA},
     {&AXPBMIX::vR, &AXPBMIX::vDeltaR, &AXPBDPOP::aR, AX_MIXER_CTRL_R,
      AX_MIXER_CTRL_DELTA},
     {&AXPBMIX::vS, &AXPBMIX::vDeltaS, &AXPBDPOP::aS, AX_MIXER_CTRL_S,
      AX_MIXER_CTRL_DELTA_S}},
    {{&AXPBMIX::vAuxAL, &AXPBMIX::vDeltaAuxAL, &AXPBDPOP::aAuxAL,
      AX_MIXER_CTRL_AL, AX_MIXER_CTRL_DELTA_A},
     {&AXPBMIX::vAuxAR, &AXPBMIX::vDeltaAuxAR, &AXPBDPOP::aAuxAR,
      AX_MIXER_CTRL_AR, AX_MIXER_CTRL_DELTA_A},
     {&AXPBMIX::vAuxAS, &AXPBMIX::vDeltaAuxAS, &AXPBDPOP::aAuxAS,
      AX_MIXER_CTRL_AS, AX_MIXER_CTRL_DELTA_AS}},
    {{&AXPBMIX::vAuxBL, &AXPBMIX::vDeltaAuxBL, &AXPBDPOP::aAuxBL,
      AX_MIXER_CTRL_BL, AX_MIXER_CTRL_DELTA_B},
     {&AXPBMIX::vAuxBR, &AXPBMIX::vDeltaAuxBR, &AXPBDPOP::aAuxBR,
      AX_MIXER_CTRL_BR, AX_MIXER_CTRL_DELTA_B},
     {&AXPBMIX::vAuxBS, &AXPBMIX::vDeltaAuxBS, &AXPBDPOP::aAuxBS,
      AX_MIXER_CTRL_BS, AX_MIXER_CTRL_DELTA_BS}},
    {{&AXPBMIX::vAuxCL, &AXPBMIX::vDeltaAuxCL, &AXPBDPOP::aAuxCL,
      AX_MIXER_CTRL_CL, AX_MIXER_CTRL_DELTA_C},
     {&AXPBMIX::vAuxCR, &AXPBMIX::vDeltaAuxCR, &AXPBDPOP::aAuxCR,
      AX_MIXER_CTRL_CR, AX_MIXER_CTRL_DELTA_C},
     {&AXPBMIX::vAuxCS, &AXPBMIX::vDeltaAuxCS, &AXPBDPOP::aAuxCS,
      AX_MIXER_CTRL_CS, AX_MIXER_CTRL_DELTA_CS}},
};

s32 sBuffers[BUS_NUM][CHANNEL_NUM][FRAME];

// What voices that were cut off still add to each buffer. It fades out, which
// takes away the click.
s32 sDepop[BUS_NUM][CHANNEL_NUM];

template <typename TFunc> void forEachSend(TFunc func) {
    for (int bus = 0; bus < BUS_NUM; bus++) {
        for (int channel = 0; channel < CHANNEL_NUM; channel++) {
            func(bus, channel);
        }
    }
}

void depopVoice(AXPB& pb) {
    forEachSend([&pb](int bus, int channel) {
        sDepop[bus][channel] += pb.dpop.*sSends[bus][channel].depop;
    });
    pb.dpop = AXPBDPOP();
}

void startBuffers() {
    forEachSend([](int bus, int channel) {
        s32& level = sDepop[bus][channel];
        const s32 step = std::clamp<s32>(level / FRAME, -20, 20);
        for (int i = 0; i < FRAME; i++) {
            sBuffers[bus][channel][i] = step != 0 ? level - step * i : 0;
        }
        level = step != 0 ? level - step * FRAME : 0;
    });
}

void mixVoice(AXPB& pb, const s32* samples) {
    forEachSend([&](int bus, int channel) {
        const Send& send = sSends[bus][channel];
        s32 last = 0;
        if (pb.mixerCtrl & send.on) {
            u16& volume = pb.mix.*send.volume;
            const u16 delta = pb.mixerCtrl & send.ramp ? pb.mix.*send.delta : 0;
            for (int i = 0; i < FRAME; i++) {
                last = scale(samples[i], volume);
                sBuffers[bus][channel][i] += last;
                volume = static_cast<u16>(volume + delta);
            }
        }
        pb.dpop.*send.depop = static_cast<s16>(clamp16(last));
    });
}

/******************************************************************************
 *
 * Remote speakers
 *
 ******************************************************************************/

constexpr int RMT_RING = FRAME_RMT * 10;

s16 sRmtRing[AX_RMT_MAX][RMT_RING];
s32 sRmtWrite;
s32 sRmtRead;
s32 sRmtBuffers[AX_RMT_MAX][FRAME_RMT];

struct RmtSend {
    u16 AXPBRMTMIX::* volume;
    u16 AXPBRMTMIX::* delta;
    u32 on;
    u32 ramp;
};

const RmtSend sRmtSends[AX_RMT_MAX] = {
    {&AXPBRMTMIX::vMain0, &AXPBRMTMIX::vDeltaMain0, AX_MIXER_CTRL_RMT_M0,
     AX_MIXER_CTRL_RMT_DELTA_M0},
    {&AXPBRMTMIX::vMain1, &AXPBRMTMIX::vDeltaMain1, AX_MIXER_CTRL_RMT_M1,
     AX_MIXER_CTRL_RMT_DELTA_M1},
    {&AXPBRMTMIX::vMain2, &AXPBRMTMIX::vDeltaMain2, AX_MIXER_CTRL_RMT_M2,
     AX_MIXER_CTRL_RMT_DELTA_M2},
    {&AXPBRMTMIX::vMain3, &AXPBRMTMIX::vDeltaMain3, AX_MIXER_CTRL_RMT_M3,
     AX_MIXER_CTRL_RMT_DELTA_M3},
};

// The speaker of a remote plays 6 kHz: each of its samples is the average of
// the 5 or 6 samples that it replaces.
void mixRemote(AXPB& pb, const s32* samples) {
    s32 reduced[FRAME_RMT];
    for (int i = 0; i < FRAME_RMT; i++) {
        const int begin = i * FRAME / FRAME_RMT;
        const int end = (i + 1) * FRAME / FRAME_RMT;
        s32 sum = 0;
        for (int j = begin; j < end; j++) {
            sum += samples[j];
        }
        reduced[i] = sum / (end - begin);
    }

    for (int chan = 0; chan < AX_RMT_MAX; chan++) {
        const RmtSend& send = sRmtSends[chan];
        if (!(pb.rmtMixerCtrl & send.on)) {
            continue;
        }
        u16& volume = pb.rmtMix.*send.volume;
        const u16 delta =
            pb.rmtMixerCtrl & send.ramp ? pb.rmtMix.*send.delta : 0;
        for (int i = 0; i < FRAME_RMT; i++) {
            sRmtBuffers[chan][i] += scale(reduced[i], volume);
            volume = static_cast<u16>(volume + delta);
        }
    }
}

void finishRemote() {
    for (int chan = 0; chan < AX_RMT_MAX; chan++) {
        for (int i = 0; i < FRAME_RMT; i++) {
            sRmtRing[chan][sRmtWrite + i] =
                static_cast<s16>(clamp16(sRmtBuffers[chan][i]));
        }
    }
    sRmtWrite = (sRmtWrite + FRAME_RMT) % RMT_RING;
    // Nobody read the oldest frame: it is lost
    if (sRmtRead >= sRmtWrite && sRmtRead < sRmtWrite + FRAME_RMT) {
        sRmtRead = (sRmtWrite + FRAME_RMT) % RMT_RING;
    }
}

/******************************************************************************
 *
 * Output
 *
 ******************************************************************************/

struct Aux {
    AXAuxCallback callback;
    void* context;
    u16 returnVolume;
};

Aux sAux[BUS_NUM]; // MAIN is not used
AXOutCallback sFrameCallback;
u16 sMasterVolume;
u32 sMode;

// In Dolby Pro Logic II each bus has a left and a right surround channel. The
// second one is taken from send C, which that mode does not have.
s32* rearRight(int bus) {
    return sBuffers[AUX_C][bus];
}

void processAux(int bus) {
    const Aux& aux = sAux[bus];
    const bool dpl2 = sMode == AX_OUTPUT_DPL2;
    if (aux.callback == nullptr || (dpl2 && bus == AUX_C)) {
        return;
    }

    void* channels[AX_DPL2_MAX] = {
        sBuffers[bus][LEFT],
        sBuffers[bus][RIGHT],
        sBuffers[bus][SURROUND],
        dpl2 ? rearRight(bus) : nullptr,
    };
    aux.callback(channels, aux.context);

    for (int channel = 0; channel < (dpl2 ? 4 : 3); channel++) {
        const s32* wet = static_cast<const s32*>(channels[channel]);
        s32* out = channel < 3 ? sBuffers[MAIN][channel] : rearRight(MAIN);
        for (int i = 0; i < FRAME; i++) {
            out[i] += scale(wet[i], aux.returnVolume);
        }
    }
}

// Left and right for the two channels of the host. The surround channels are
// folded into them as they are, instead of encoded for a decoder that most
// listeners do not have. Stereo leaves the surround channel out, like the
// console.
void writeOutput(s16* out) {
    constexpr u16 MINUS_3_DB = 0x5A82;

    for (int i = 0; i < FRAME; i++) {
        s32 left = sBuffers[MAIN][LEFT][i];
        s32 right = sBuffers[MAIN][RIGHT][i];
        if (sMode != AX_OUTPUT_STEREO) {
            const s32 rearLeft = sBuffers[MAIN][SURROUND][i];
            left += scale(rearLeft, MINUS_3_DB);
            right += scale(
                sMode == AX_OUTPUT_DPL2 ? rearRight(MAIN)[i] : rearLeft,
                MINUS_3_DB);
        }
        out[i * 2] = static_cast<s16>(clamp16(scale(left, sMasterVolume)));
        out[i * 2 + 1] = static_cast<s16>(clamp16(scale(right, sMasterVolume)));
    }
}

void renderVoice(AXPB& pb) {
    s32 samples[FRAME];
    resample(pb, samples);
    applyEnvelope(pb.ve, samples);
    if (pb.lpf.on) {
        applyLpf(pb.lpf, samples);
    }
    if (pb.biquad.on) {
        applyBiquad(pb.biquad, samples);
    }
    mixVoice(pb, samples);
    if (pb.remote) {
        mixRemote(pb, samples);
    }
}

// Takes over the changes of the game. Voices that were cut off start to fade
// out, and those that the DSP has no time for are returned in dropped.
int syncVoices(AXVPB** dropped) {
    int dropCount = 0;
    for (u32 prio = AX_PRIORITY_FREE; prio <= AX_PRIORITY_MAX; prio++) {
        for (AXVPB* vpb = tns::audio::firstVoice(prio); vpb != nullptr;
             vpb = vpb->next) {
            AXPB& dsp = sDspVoices[vpb->index];
            const bool drop = prio != AX_PRIORITY_FREE &&
                              vpb->pb.state == AX_VOICE_RUN &&
                              !tns::audio::hasDspTime();
            if (vpb->depop || drop) {
                depopVoice(dsp);
                vpb->depop = FALSE;
            }
            if (prio == AX_PRIORITY_FREE) {
                dsp.state = AX_VOICE_STOP;
            } else if (drop) {
                dsp.state = AX_VOICE_STOP;
                dropped[dropCount++] = vpb;
            } else {
                tns::audio::syncVoice(*vpb, dsp);
            }
        }
    }
    return dropCount;
}

void setAux(Bus bus, AXAuxCallback callback, void* context) {
    InterruptLock lock;
    sAux[bus].callback = callback;
    sAux[bus].context = context;
}

void setReturnVolume(Bus bus, u16 volume) {
    InterruptLock lock;
    sAux[bus].returnVolume = volume;
}

u16 getReturnVolume(Bus bus) {
    InterruptLock lock;
    return sAux[bus].returnVolume;
}

void getAux(Bus bus, AXAuxCallback* callback, void** context) {
    InterruptLock lock;
    *callback = sAux[bus].callback;
    *context = sAux[bus].context;
}

} // namespace

namespace tns {
namespace audio {

void resetMixer() {
    std::memset(sDspVoices, 0, sizeof(sDspVoices));
    std::memset(sDepop, 0, sizeof(sDepop));
    std::memset(sRmtRing, 0, sizeof(sRmtRing));
    sRmtWrite = 0;
    sRmtRead = 0;
    for (Aux& aux : sAux) {
        aux = {nullptr, nullptr, AX_MAX_VOLUME};
    }
    sFrameCallback = nullptr;
    sMasterVolume = AX_MAX_VOLUME;
    sMode = AX_OUTPUT_STEREO;
}

int renderFrame(s16* out) {
    InterruptLock lock;

    AXVPB* dropped[AX_VOICE_MAX];
    const int dropCount = syncVoices(dropped);

    startBuffers();
    std::memset(sRmtBuffers, 0, sizeof(sRmtBuffers));
    int running = 0;
    for (AXPB& pb : sDspVoices) {
        if (pb.state == AX_VOICE_RUN) {
            running++;
            renderVoice(pb);
        }
    }

    for (int i = 0; i < dropCount; i++) {
        dropVoice(*dropped[i]);
    }

    finishRemote();
    processAux(AUX_A);
    processAux(AUX_B);
    processAux(AUX_C);
    writeOutput(out);

    if (sFrameCallback != nullptr) {
        sFrameCallback();
    }
    return running;
}

} // namespace audio
} // namespace tns

extern "C" {

AXOutCallback AXRegisterCallback(AXOutCallback callback) {
    InterruptLock lock;
    const AXOutCallback old = sFrameCallback;
    sFrameCallback = callback;
    return old;
}

void AXSetMode(u32 mode) {
    InterruptLock lock;
    sMode = mode;
}
u32 AXGetMode(void) {
    InterruptLock lock;
    return sMode;
}

void AXSetMasterVolume(u16 volume) {
    InterruptLock lock;
    sMasterVolume = volume;
}

void AXSetAuxAReturnVolume(u16 volume) { setReturnVolume(AUX_A, volume); }
void AXSetAuxBReturnVolume(u16 volume) { setReturnVolume(AUX_B, volume); }
void AXSetAuxCReturnVolume(u16 volume) { setReturnVolume(AUX_C, volume); }
u16 AXGetAuxAReturnVolume(void) { return getReturnVolume(AUX_A); }
u16 AXGetAuxBReturnVolume(void) { return getReturnVolume(AUX_B); }
u16 AXGetAuxCReturnVolume(void) { return getReturnVolume(AUX_C); }

void AXRegisterAuxACallback(AXAuxCallback callback, void* context) {
    setAux(AUX_A, callback, context);
}
void AXRegisterAuxBCallback(AXAuxCallback callback, void* context) {
    setAux(AUX_B, callback, context);
}
void AXRegisterAuxCCallback(AXAuxCallback callback, void* context) {
    setAux(AUX_C, callback, context);
}
void AXGetAuxACallback(AXAuxCallback* callback, void** context) {
    getAux(AUX_A, callback, context);
}
void AXGetAuxBCallback(AXAuxCallback* callback, void** context) {
    getAux(AUX_B, callback, context);
}
void AXGetAuxCCallback(AXAuxCallback* callback, void** context) {
    getAux(AUX_C, callback, context);
}

s32 AXRmtGetSamplesLeft(void) {
    InterruptLock lock;
    return (sRmtWrite - sRmtRead + RMT_RING) % RMT_RING;
}

s32 AXRmtGetSamples(s32 chan, s16* out, s32 num) {
    InterruptLock lock;
    const s32 count = std::min(num, AXRmtGetSamplesLeft());
    for (s32 i = 0; i < count; i++) {
        out[i] = sRmtRing[chan][(sRmtRead + i) % RMT_RING];
    }
    return count;
}

s32 AXRmtAdvancePtr(s32 num) {
    InterruptLock lock;
    const s32 count = std::min(num, AXRmtGetSamplesLeft());
    sRmtRead = (sRmtRead + count) % RMT_RING;
    return count;
}

} // extern "C"
