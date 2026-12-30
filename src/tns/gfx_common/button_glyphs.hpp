#pragma once

// Pictures of the buttons of gamepads and keyboards, drawn from lines and simple shapes at run time. They have the
// layout of the game's own button textures, so that they can stand in for those (../gfx_aurora/button_prompts.hpp).
//
// Needs only the standard library.

#include <cstddef>
#include <cstdint>
#include <vector>

namespace tns {
namespace button_glyphs {

enum class Style { Xbox, PlayStation, Switch, Keyboard };
constexpr size_t STYLE_COUNT = 4;

// The textures of the game that show buttons, in data/texture
enum class Sheet {
    PromptColor, // icon_tutorial_c: 4x4 buttons, in texts and tutorials
    PromptMask,  // icon_tutorial_a: their outlines, and the letters on the sticks
    HudGlyphs,   // ui_font_con: 4x4 letters, which the game puts into circles
    DpadColor,   // icon_tutorial_3_c
    DpadMask,    // icon_tutorial_3_a
    HudDpad,     // icon_juji
    CloseButton, // icon_plus
    // The game's pictures of sticks fit every gamepad, so these are only for the keyboard
    Stick,       // icon_lever01: the shadow of a stick, and the stick
    StickUp,     // icon_lever_up
    StickOthers, // icon_lever_other: the other three directions
    StickGlow,   // icon_lever02
};
constexpr size_t SHEET_COUNT = 11;

// The name of the game's texture as in a texture pack: size, hash and format.
const char* getTextureName(Sheet sheet);

// Whether `style` has a picture of its own for the texture.
bool isReplaced(Sheet sheet, Style style);

struct Picture {
    std::vector<uint8_t> rgba; // rows from the top
    uint32_t width = 0;
    uint32_t height = 0;
};
// Of the same shape as the game's texture, with more pixels. Empty without isReplaced().
Picture render(Sheet sheet, Style style);

} // namespace button_glyphs
} // namespace tns
