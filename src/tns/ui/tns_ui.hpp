#pragma once

// The settings window, its menu bar and the frame rate display, over the game's picture. F1, or the
// Home button of a gamepad, opens and closes the settings. TNS_SHOW_UI=1 opens them at the start, for
// tests, and 2 to 7 open them at one of the other tabs.
//
// In plain types: Aurora's headers and the game's SDK headers must not meet. Everything here is for the
// thread that runs the window, except isOpen().

namespace tns {
namespace ui {

// Aurora calls this once, for the fonts and the colors. `scale` is pixels per window unit.
void initStyle(float scale);
// Once, before the first frame.
void start();
// Once a frame, right after it began.
void draw();
// Before a frame begins: makes what the player has changed in the settings window take effect.
void applyChanges();
// Saves settings that are still unsaved.
void shutdown();

// Whether the settings window is open. The game gets no input meanwhile. Any thread may ask.
bool isOpen();
void toggle();
// Whether the last draw() put anything on the screen.
bool isVisible();
// The user chose Quit.
bool wantsQuit();

// The game has finished a picture. For the frame rate display.
void noteGameFrame();

} // namespace ui
} // namespace tns
