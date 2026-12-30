#pragma once

// Sets of graphics settings that the player picks at once. Their values are in a table at the top of
// src/tns/config/graphics_presets.cpp.

#include "config.hpp"

namespace tns {
namespace config {

constexpr int GRAPHICS_PRESET_COUNT = 4;

// The name in tns.ini that stands for all settings of a preset, and its value if they belong to none.
constexpr const char* GRAPHICS_PRESET_KEY = "graphics_preset";
constexpr const char* CUSTOM_PRESET_NAME = "custom";

// For the player, e.g. "High". `preset` counts from 0, which is Vanilla.
const char* getGraphicsPresetName(int preset);
// As in tns.ini, e.g. "high". CUSTOM_PRESET_NAME for every other number.
const char* getGraphicsPresetKey(int preset);
// The preset with this name in tns.ini, or -1.
int findGraphicsPreset(const std::string& key);

// Whether a preset sets the setting `key`.
bool isInGraphicsPresets(const std::string& key);
// Leaves the settings alone that are not in the table. False if the table has a mistake.
bool applyGraphicsPreset(Config& config, int preset);
// Which preset has the values of `config`, or -1. Nothing else remembers what the player picked.
int findGraphicsPreset(const Config& config);

} // namespace config
} // namespace tns
