#pragma once

namespace tns {
namespace timer_win32 {

// SDL asks for sleeps that are exact to 1 ms (timeBeginPeriod), but Windows 11 ignores that while other windows cover
// the game's. Each short sleep then takes 15.6 ms, and Aurora waits for the GPU with many of them.
void keepResolution();

} // namespace timer_win32
} // namespace tns
