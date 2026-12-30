#pragma once

// Turns pictures and sound into a video file: H.264 and AAC in MP4, with what the system brings along.
//
// Each system has one file that implements createEncoder. Everything it is given is in plain types, so
// that a new one needs nothing of the game, of Aurora or of the other systems:
//   encoder_apple.mm  AVAssetWriter
//   encoder_win32.cpp the sink writer of Media Foundation
//   encoder_none.cpp  for systems without one yet

#include <cstdint>
#include <memory>
#include <string>

namespace tns {
namespace recording {

constexpr int kAudioRate = 48000; // the encoders of all systems take it, unlike the 32000 of the game
constexpr int kAudioChannels = 2;

struct VideoSettings {
    uint32_t width = 0; // multiples of what EncoderLimits says
    uint32_t height = 0;
    uint32_t maxFps = 60; // frames have times of their own and can be further apart
    uint32_t videoBitRate = 0; // bits per second
    uint32_t audioBitRate = 0; // 0: a video without sound
    bool realTime = true; // the game does not wait for the encoder
};

// NV12: the plane of Y, and one of half the size with Cb and Cr by turns. BT.709, 16 to 235.
struct VideoFrame {
    const uint8_t* y = nullptr;
    const uint8_t* cbcr = nullptr;
    uint32_t stride = 0; // of both, in bytes
    int64_t time = 0; // in nanoseconds since the start, and larger than that of the frame before
};

// One file. All calls come from one thread, which may be blocked for a short time,
// but not for good: the game can wait for it.
class Encoder {
public:
    virtual ~Encoder() = default;

    // In UTF-8. The functions return false with an error that the player can read; after that the only
    // valid call is the destructor.
    virtual bool start(const std::string& path, const VideoSettings& settings, std::string& error) = 0;
    // The frame's memory is used again after the call.
    virtual bool addVideo(const VideoFrame& frame, std::string& error) = 0;
    // Interleaved 16-bit samples that follow those of the last call without a gap. The first are at 0.
    virtual bool addAudio(const int16_t* samples, uint32_t frames, std::string& error) = 0;
    // Completes the file. Its last picture stays until `endTime`; where the system cannot say
    // that, the encoder has to add the picture again.
    virtual bool finish(int64_t endTime, std::string& error) = 0;
};

struct EncoderLimits {
    uint32_t maxWidth = 0; // 0: there is no encoder for this system
    uint32_t maxHeight = 0;
    uint32_t widthMultiple = 4; // at least
    uint32_t heightMultiple = 2; // at least
};
EncoderLimits getEncoderLimits(); // called with every frame, so look only once
std::unique_ptr<Encoder> createEncoder(); // null if there is none

} // namespace recording
} // namespace tns
