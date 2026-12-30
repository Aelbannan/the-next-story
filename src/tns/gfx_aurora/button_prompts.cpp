// See button_prompts.hpp. This file only sees Aurora's headers.

#include "button_prompts.hpp"

#include "../../../include/tns/config.hpp"
#include "../gfx_common/button_glyphs.hpp"
#include "input_aurora.hpp"

#include <dolphin/gx.h>

// After dolphin/gx.h, whose types it uses
#include <aurora/texture.hpp>

#include <cstdio>
#include <map>
#include <optional>
#include <utility>

namespace tns {
namespace button_prompts {
namespace {

using button_glyphs::Picture;
using button_glyphs::Sheet;
using button_glyphs::Style;
using config::ButtonPrompts;

constexpr int32_t kPriority = 1; // texture packs have 0

std::optional<Style> s_shown; // nothing for the buttons of the Wii
aurora::texture::ReplacementGroup s_registered;

std::optional<Style> getWanted() {
    switch (config::get().buttonPrompts) {
    case ButtonPrompts::Original:
        return std::nullopt;
    case ButtonPrompts::Xbox:
        return Style::Xbox;
    case ButtonPrompts::PlayStation:
        return Style::PlayStation;
    case ButtonPrompts::Switch:
        return Style::Switch;
    case ButtonPrompts::Keyboard:
        return Style::Keyboard;
    case ButtonPrompts::Automatic:
        break;
    }
    switch (input_aurora::getLastDevice()) {
    case input_aurora::Device::Keyboard:
        return Style::Keyboard;
    case input_aurora::Device::PlayStation:
        return Style::PlayStation;
    case input_aurora::Device::Switch:
        return Style::Switch;
    case input_aurora::Device::Xbox:
        break;
    }
    return Style::Xbox;
}

// Kept, because Aurora reads the pixels when the game first draws the texture.
const Picture& getPicture(Sheet sheet, Style style) {
    static std::map<std::pair<Sheet, Style>, Picture> s_pictures;
    const auto [entry, isNew] = s_pictures.try_emplace({sheet, style});
    if (isNew) {
        entry->second = button_glyphs::render(sheet, style);
    }
    return entry->second;
}

void show(std::optional<Style> style) {
    aurora::texture::unregister_replacements(s_registered);
    s_registered = {};
    if (!style) {
        return;
    }
    for (size_t i = 0; i < button_glyphs::SHEET_COUNT; i++) {
        const Sheet sheet = static_cast<Sheet>(i);
        if (!button_glyphs::isReplaced(sheet, *style)) {
            continue;
        }
        const char* name = button_glyphs::getTextureName(sheet);
        const auto key = aurora::texture::parse_replacement_filename(name);
        if (!key) {
            std::fprintf(stderr, "[prompts] '%s' is no name of a texture\n", name);
            continue;
        }
        const Picture& picture = getPicture(sheet, *style);
        s_registered.registrations.push_back(
            aurora::texture::register_replacement(*key,
                                                  {.bytes = picture.rgba,
                                                   .width = picture.width,
                                                   .height = picture.height,
                                                   .gxFormat = GX_TF_RGBA8_PC,
                                                   .label = name},
                                                  {.priority = kPriority}));
    }
}

} // namespace

void update() {
    const std::optional<Style> wanted = getWanted();
    if (wanted != s_shown) {
        s_shown = wanted;
        show(wanted);
    }
}

void shutdown() {
    s_shown.reset();
    show(std::nullopt);
}

} // namespace button_prompts
} // namespace tns
