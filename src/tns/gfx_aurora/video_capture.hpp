#pragma once

// Gives the finished pictures to recording/recorder.cpp: scales them and turns them into NV12 on the
// GPU, and fetches them without waiting for it. Only for the files that see Aurora's headers.
//
// If the encoder or the GPU falls behind, pictures are left out of the recording. The game never waits.

#include "../../../include/tns/config.hpp"
#include "../recording/recorder.hpp"

#include <aurora/gfx.hpp>

#include <cstdint>
#include <string>

namespace tns {
namespace video_capture {

void start();
void shutdown(); // also completes a recording

struct Request {
    std::string path;
    int height = 0; // lines of the video at most
    config::RecordingQuality quality = config::RecordingQuality::Normal;
    recording::TimeSource timeSource = recording::TimeSource::Clock;
    bool sound = true;
};

// In pixels, the picture without the black around it. The size of the recording follows from this and
// the request, and stays when the window changes. Returns an error, or an empty string.
std::string startRecording(const Request& request, uint32_t width, uint32_t height);
void stopRecording();
// The video ends here. Once isDrained(), stopRecording() loses none that the GPU still has, which
// needs some more frames of the game.
void holdRecording();
bool isDrained();

// Whether capture() should be called with the picture that is finished now.
bool wantsPicture();
// `width` and `height` are as in startRecording. The view may have another size, as the game's pictures
// do, and is stretched to them. Black takes its place if the screen is black.
void capture(const wgpu::TextureView& picture, uint32_t width, uint32_t height, bool black);

} // namespace video_capture
} // namespace tns
