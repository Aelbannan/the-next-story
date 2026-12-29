#pragma once

#include <cstdint>
#include <span>

namespace tns::ui {

// The font of the settings window: TeX Gyre Heros Regular of assets/fonts (GUST Font License). The
// build makes the source file, with cmake/embed_ui_font.cmake.
std::span<const uint8_t> getUiFontData();

} // namespace tns::ui
