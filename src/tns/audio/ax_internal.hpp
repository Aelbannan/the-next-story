#ifndef TNS_AUDIO_AX_INTERNAL_HPP
#define TNS_AUDIO_AX_INTERNAL_HPP

// The software AX, the audio library of the console and its DSP program.
//
//   ax_voice.cpp    the 96 voices: allocation and AXSetVoice*
//   ax_mixer.cpp    the work of the DSP: decodes, resamples and mixes a frame
//   ax_driver.cpp   the thread that asks for the frames; AXInit, AI
//   ai_dsp.cpp      the rest of AI and DSP, which do nothing
//   axfx_extra.cpp  the effects that the SDK sources in this repository lack
//
// Everything is protected by the interrupt lock.

// Before the SDK, which includes it inside of extern "C"
#include <types.h>

#include <revolution/AX.h>

namespace tns {
namespace audio {

// Forgets all voices, callbacks and volumes.
void resetVoices();
void resetMixer();

// Runs one audio frame: AX_SAMPLES_PER_FRAME stereo samples, interleaved. The
// callbacks of the voices, the effects and the frame run inside of it. Returns
// how many voices played.
int renderFrame(s16* out);

// Copies what the game changed in a voice to the DSP, and the position and
// the state back. Clears the changes.
void syncVoice(AXVPB& vpb, AXPB& dsp);

// First voice of a priority, AX_PRIORITY_FREE to AX_PRIORITY_MAX. They are
// linked by AXVPB::next.
AXVPB* firstVoice(u32 priority);

// Takes a voice from its owner because the DSP has no time for it.
void dropVoice(AXVPB& vpb);

// The buffer of AIInitDMA (ai_dsp.cpp), once. Null if there is none since the
// last call. `length` is in bytes.
const s16* takeDmaBuffer(u32* length);

// Whether AXSetMaxDspCycles leaves time for voices at all.
bool hasDspTime();

} // namespace audio
} // namespace tns

// Functions of the library that no header of the SDK declares.
extern "C" {
void AXSetVoiceSrcType(AXVPB* vpb, u32 type);
void AXSetVoiceSrc(AXVPB* vpb, AXPBSRC* src);
void AXSetVoiceSrcRatio(AXVPB* vpb, f32 ratio);
void AXSetVoiceRmtOn(AXVPB* vpb, u16 on);
void AXSetVoiceAdpcm(AXVPB* vpb, AXPBADPCM* adpcm);
void AXSetVoiceAdpcmLoop(AXVPB* vpb, AXPBADPCMLOOP* adpcmLoop);
void AXSetVoiceMix(AXVPB* vpb, AXPBMIX* mix);
void AXSetVoiceVe(AXVPB* vpb, AXPBVE* ve);
void AXSetVoiceVeDelta(AXVPB* vpb, s16 delta);
void AXSetVoiceType(AXVPB* vpb, u16 type);
void AXSetVoiceLoop(AXVPB* vpb, u16 loop);
void AXSetVoiceLoopAddr(AXVPB* vpb, u32 addr);
void AXSetVoiceEndAddr(AXVPB* vpb, u32 addr);
void AXSetVoiceCurrentOffset(AXVPB* vpb, u32 addr);
}

#endif
