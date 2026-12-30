#pragma once

// The keyboard and gamepad controls.
//
// The setting "controller" (tns/config.hpp) selects what the game sees: a Classic Controller, or a Wii
// Remote with Nunchuk. It may change at any time. TNS_INPUT_SCRIPT (../input_common/input_script.hpp) presses buttons on top.
//
// Keyboard          Classic Controller   Wii Remote and Nunchuk
// W A S D           left stick           stick
// I J K L           right stick          -
// arrows            +Control Pad         +Control Pad
// Enter, Z          A                    A (also the left mouse button)
// Escape, X         B                    B (also the right mouse button)
// C / V             X / Y                1 / 2
// Q / E             L / R                C / Z
// 1 / 3             ZL / ZR              -
// Space, Tab        +                    +
// Minus, left Shift -                    -
// Backspace         HOME                 HOME
// F / G             -                    shake the remote / the Nunchuk
//
// F1 and the Home button of a gamepad open the settings (../ui/tns_ui.hpp), and the game gets no input
// until they close. F11 switches between window and fullscreen, F12 saves a screenshot.
//
// A gamepad has the buttons of the Classic Controller where they are on it: A is the right button, B
// the lower one. The triggers are L and R, the shoulder buttons ZL and ZR. With the Nunchuk the lower
// button is A, and the right button and the right trigger are B.
//
// With the setting "coop" the game sees a second controller on channel 1. The settings coop_player1 and coop_player2 say
// who has which device; the keys are the same for either player.

#include <string>
#include <vector>

union SDL_Event;

namespace tns {
namespace input_aurora {

// After WPADInit. Only the first call does something.
void init();

// Once a frame, before its events are handled.
void update();

// The hotkeys, and what getLastDevice needs. For every event, on the thread that runs the window.
void noteEvent(const SDL_Event& event);

// What the first player used last. A gamepad has the name of the console whose buttons it has.
// Only for the thread that runs the window, as noteEvent changes it there without a lock.
enum class Device { Keyboard, Xbox, PlayStation, Switch };
Device getLastDevice();

// Input for test_rpc, on top of what the devices report.
struct Override {
    std::vector<std::string> buttons;   // the names of getButtons in input_aurora.cpp
    float leftStick[2] = {0.0f, 0.0f};  // x to the right and y up, from -1 to 1
    float rightStick[2] = {0.0f, 0.0f}; // only on the Classic Controller
};
bool isButton(const std::string& name);
// Held from the next update() on, until this is called again. Player 1 is the second one, whose controller is connected
// from the first call on.
void setOverride(int player, const Override& input);

// --- The second player, see tns/coop.hpp ---

// What the player (0 or 1) plays with, like "Keyboard" or the name of a gamepad. Empty if it is not connected.
std::string getDeviceName(int player);

} // namespace input_aurora
} // namespace tns
