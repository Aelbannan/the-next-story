// See tns/graphics_presets.hpp.

#include <tns/graphics_presets.hpp>

namespace tns {
namespace config {
namespace {

// To change a preset, change its values here. To add a setting to the presets, add a line with its name and values as
// in tns.ini, and write it with writeGraphics in config.cpp. Vanilla has to have the defaults. The tests find names and
// values that do not exist.
//
// Not here: what is a matter of taste (glow, sharpening, colors), or belongs to the player's screen and files (window,
// aspect ratio, HUD size, texture packs).
constexpr struct {
    const char* name;
    const char* key;
} PRESETS[GRAPHICS_PRESET_COUNT] = {
    {"Vanilla", "vanilla"}, {"Medium", "medium"}, {"High", "high"}, {"Ultra", "ultra"}};
constexpr struct {
    const char* key;
    const char* values[GRAPHICS_PRESET_COUNT];
} PRESET_SETTINGS[] = {
    // clang-format off
    //                         Vanilla  Medium   High        Ultra
    {"res_scale",             {"1",     "1",     "1",        "auto"}},
    {"anti_aliasing",         {"off",   "fxaa",  "smaa",     "smaa"}},
    {"anisotropic_filtering", {"off",   "8x",    "16x",      "16x"}},
    {"ambient_occlusion",     {"off",   "off",   "standard", "gtao"}},
    {"per_pixel_lighting",    {"false", "true",  "true",     "true"}},
    {"lod_distance",          {"1.0",   "1.0",   "2.0",      "4.0"}},
    {"draw_distance",         {"1.0",   "1.0",   "1.5",      "2.0"}},
    // clang-format on
};

} // namespace

const char* getGraphicsPresetName(int preset) {
    return preset >= 0 && preset < GRAPHICS_PRESET_COUNT ? PRESETS[preset].name : "Custom";
}

const char* getGraphicsPresetKey(int preset) {
    return preset >= 0 && preset < GRAPHICS_PRESET_COUNT ? PRESETS[preset].key : CUSTOM_PRESET_NAME;
}

int findGraphicsPreset(const std::string& key) {
    for (int i = 0; i < GRAPHICS_PRESET_COUNT; i++) {
        if (key == PRESETS[i].key) {
            return i;
        }
    }
    return -1;
}

bool isInGraphicsPresets(const std::string& key) {
    for (const auto& setting : PRESET_SETTINGS) {
        if (key == setting.key) {
            return true;
        }
    }
    return false;
}

bool applyGraphicsPreset(Config& config, int preset) {
    if (preset < 0 || preset >= GRAPHICS_PRESET_COUNT) {
        return false;
    }
    bool isValid = true;
    for (const auto& setting : PRESET_SETTINGS) {
        isValid = applySetting(config, setting.key, setting.values[preset]) == Applied::Yes && isValid;
    }
    return isValid;
}

int findGraphicsPreset(const Config& config) {
    for (int i = 0; i < GRAPHICS_PRESET_COUNT; i++) {
        Config preset = config;
        applyGraphicsPreset(preset, i);
        if (hasSameSettings(preset, config)) {
            return i;
        }
    }
    return -1;
}

} // namespace config
} // namespace tns
