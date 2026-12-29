#pragma once

// Presses buttons without a person at the controller, to test the game.
//
// TNS_INPUT_SCRIPT=<read>:<button>[:<reads held>],... holds buttons of the controller on channel 0. The game reads it
// once a frame. Buttons: a b x y plus minus home l r zl zr up down left right, named after the Classic Controller. For
// a Wii Remote with Nunchuk x is 1, y is 2, l is C and r is Z. The default is to hold a button for 4 reads.

#include <types.h>

#include <revolution/KPAD.h>

namespace tns {
namespace input_script {

// Adds the buttons that are held now. Counts as one read.
void apply(KPADStatus& status);

} // namespace input_script
} // namespace tns
