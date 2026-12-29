#pragma once

// The keyboard and gamepad controls.
//
// TNS_CONTROLLER=classic (default) or nunchuk selects what the game sees: a Classic Controller, or a
// Wii Remote with Nunchuk. TNS_INPUT_SCRIPT (../input_common/input_script.hpp) presses buttons on top.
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
// A gamepad has the buttons of the Classic Controller where they are on it: A is the right button, B
// the lower one. The triggers are L and R, the shoulder buttons ZL and ZR. With the Nunchuk the lower
// button is A, and the right button and the right trigger are B.

namespace tns {
namespace input_aurora {

// After WPADInit. Only the first call does something.
void init();

} // namespace input_aurora
} // namespace tns
