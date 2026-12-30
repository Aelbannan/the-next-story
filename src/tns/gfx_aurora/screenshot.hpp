#pragma once

// Saves frames as PNG files: when the user asks for one with F12, or to check the picture without a
// person at the screen.
//
// TNS_SCREENSHOT_PATH=<file.png> turns the latter on.
// TNS_SCREENSHOT_FRAME=N[,N...] selects the Aurora frames. The first picture that the
// game finishes from frame N on is saved. With several frames, "_N" is added to the file
// name. The default is frame 300. The game's picture must not get into the repository.

#include <cstdint>
#include <string>

namespace tns {
namespace screenshot {

// Where the pictures of request() go, with a separator at its end. UTF-8.
void setUserDirectory(const std::string& directory);
const std::string& getUserDirectory();
// A new file in that folder of the user's directory, named after the current time. Empty if there is no place for it.
std::string makePath(const char* folder, const char* extension);
// Saves the next picture that the game finishes in "screenshots" of the user's directory.
void request();

// Before the copy to the display, which clears the frame buffer. The picture of request().
void captureRequested(uint32_t frame);
// The same for TNS_SCREENSHOT_PATH, whose pictures also show the settings window.
void capture(uint32_t frame);
// Whether capture() is going to save something.
bool willCapture(uint32_t frame);
// Once a frame: writes the pictures that have arrived from the GPU.
void update();

} // namespace screenshot
} // namespace tns
