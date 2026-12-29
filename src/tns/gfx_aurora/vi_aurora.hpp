#pragma once

namespace tns {
namespace vi_aurora {

// Opens the first Aurora frame. The calling thread runs the window from then on,
// and all of the game's graphics commands have to come from it.
void start();

// Ends the last frame, once the game has returned.
void stop();

// GXCopyDisp has filled a frame buffer. For the report at the end of a smoke test.
void noteDisplayCopy();

} // namespace vi_aurora
} // namespace tns
