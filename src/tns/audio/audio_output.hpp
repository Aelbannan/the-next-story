#ifndef TNS_AUDIO_OUTPUT_HPP
#define TNS_AUDIO_OUTPUT_HPP

// The playback device of the host. This header has no types of the SDK or of
// SDL, so that the two never meet in one file.
//
// Two files implement it, and a target links one of them:
//   output_sdl3.cpp  the default playback device, through SDL3
//   output_null.cpp  no device; for targets that do not link SDL

#include <cstdint>

namespace tns {
namespace audio {

constexpr int OUTPUT_CHANNELS = 2;

// Opens the default device for interleaved 16-bit stereo. The host converts to
// the rate of the device. False if there is none.
bool openOutput(int sampleRate);

// Applies the settings volume and mute, which have changed. Does nothing without a device.
void updateOutputVolume();

// Safe to call from any thread, also while another one pushes.
void closeOutput();

// Sample frames that the device has not taken yet, or -1 if none is open.
int queuedOutputFrames();

void pushOutput(const std::int16_t* samples, int frames);

// Gets everything that the game mixes, before the settings volume and mute, and also without a device. `delay` in
// nanoseconds tells when it is heard, compared to a full queue of the device: 0 or a little less. On the audio thread.
using OutputTap = void (*)(const std::int16_t* samples, int frames, int sampleRate, std::int64_t delay);
// Null for none. For any thread; the last one can still be called for a moment.
void setOutputTap(OutputTap tap);

// Stops the audio thread and closes the device (ax_driver.cpp). Has to come
// before SDL_Quit.
void shutdown();

} // namespace audio
} // namespace tns

#endif
