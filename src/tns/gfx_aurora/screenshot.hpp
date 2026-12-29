#pragma once

// Saves frames as PNG files, to check the picture without a person at the screen.
//
// TNS_SCREENSHOT_PATH=<file.png> turns it on.
// TNS_SCREENSHOT_FRAME=N[,N...] selects the Aurora frames. The first picture that the
// game finishes from frame N on is saved. With several frames, "_N" is added to the file
// name. The default is frame 300. The game's picture must not get into the repository.

#include <cstdint>

namespace tns {
namespace screenshot {

// Before the copy to the display, which clears the frame buffer.
void capture(uint32_t frame);
// Once a frame: writes the pictures that have arrived from the GPU.
void update();

} // namespace screenshot
} // namespace tns
