#pragma once

// Writes one recording at a time, on a thread of its own. The pictures come from
// gfx_aurora/video_capture.cpp, the sound from audio/ax_driver.cpp. In plain types.

#include "encoder.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace tns {
namespace recording {

enum class State {
    Idle,
    Recording,
    Saving, // no more pictures; the file is being completed
};

// What the times of the pictures follow.
enum class TimeSource {
    Clock,  // of the computer, as the player sees it
    Frames, // of the game: the speed of the Wii however fast it runs, and no time while it stands still
};

struct Options {
    std::string path; // a file there is replaced
    VideoSettings settings;
    TimeSource timeSource = TimeSource::Clock;
};

struct Status {
    State state = State::Idle;
    TimeSource timeSource = TimeSource::Clock;
    // Of the recording so far, or of the last one
    std::string path;
    uint32_t width = 0;
    uint32_t height = 0;
    double seconds = 0.0;
    uint32_t pictures = 0;
    uint64_t fileSize = 0; // once it is saved
    uint32_t dropped = 0; // pictures that the computer was too slow for
    // How the last one ended. Both empty before that.
    std::string savedPath;
    std::string error;
    uint32_t ended = 0; // how many have, to notice a new one
};

bool isSupported();
Status getStatus();

// --- For the thread that runs the window ---

// False while the last file is being completed. Errors come later, with the status.
bool start(const Options& options);
// `frame` counts the retraces, as in placeVideo.
void stop(uint32_t frame);
// The recording ends here, but still takes the pictures that are on their way, until stop().
void hold(uint32_t frame);
// Also completes the file, and waits for that.
void shutdown(uint32_t frame);
// Until the encoder has opened the file or failed.
void awaitStart();
// After stop(): until the file is complete.
void awaitEnd();
// With TimeSource::Frames, until the encoder has caught up with the game.
void awaitEncoder();

// Whether the encoder waits for pictures.
bool wantsVideo();
// Where a picture that is finished now belongs. The first one starts the clock. Nothing if none is wanted.
std::optional<int64_t> placeVideo(uint32_t frame);

// --- For any thread ---

// Counts a lost picture of that recording, unless it has ended.
void noteDropped(uint32_t session);

// Ends the recording with this error.
void fail(const std::string& error);

// Counts the recordings, so that late pictures of the last one do not end up in the next.
uint32_t getSession();
// `release` is called with `slot` once `frame` is not used anymore, from any thread, and perhaps before
// this returns.
void addVideo(uint32_t session, const VideoFrame& frame, void (*release)(uint32_t slot), uint32_t slot);

} // namespace recording
} // namespace tns
