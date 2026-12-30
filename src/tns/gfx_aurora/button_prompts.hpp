#pragma once

// The buttons that the game's menus and hints show: those of the player's device in the place of the Wii's, by the
// setting "button_prompts". They replace the game's textures as a texture pack does, and win over one. The pictures
// are drawn by ../gfx_common/button_glyphs.hpp.
//
// Only for the thread that runs the window.

namespace tns {
namespace button_prompts {

// Once a frame, between frames and after the events. Exchanges the pictures if the setting or the device has changed.
void update();
// Before Aurora ends.
void shutdown();

} // namespace button_prompts
} // namespace tns
