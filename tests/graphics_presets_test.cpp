// The sets of graphics settings (tns/graphics_presets.hpp).

#include "test.hpp"

#include <tns/graphics_presets.hpp>

#include <string>

using namespace tns::config;

namespace {

std::string noVariables(const char*) { return ""; }

std::string presetVariable(const char* name) {
    const std::string variable = name;
    return variable == "TNS_GRAPHICS_PRESET" ? "ultra" : variable == "TNS_ANTI_ALIASING" ? "fxaa" : "";
}

std::string getListed(const Config& config) {
    for (const auto& setting : listSettings(config)) {
        if (setting.first == GRAPHICS_PRESET_KEY) {
            return setting.second;
        }
    }
    return "none";
}

Config readIni(const std::string& text, size_t warningCount = 0) {
    Config config;
    Warnings warnings;
    applyIni(config, text, warnings);
    CHECK(warnings.size() == warningCount);
    return config;
}

void testTable() {
    for (int i = 0; i < GRAPHICS_PRESET_COUNT; i++) {
        Config config;
        CHECK(applyGraphicsPreset(config, i)); // every name and value exists
        CHECK(findGraphicsPreset(config) == i); // and no two presets are the same
        CHECK(findGraphicsPreset(std::string(getGraphicsPresetKey(i))) == i);
        CHECK(getListed(config) == getGraphicsPresetKey(i));
        CHECK(config.pictureFinish.isVanilla()); // a matter of taste
        CHECK(hasSameSettings(config, Config()) == (i == 0));
    }
    Config vanilla;
    CHECK(applyGraphicsPreset(vanilla, 0));
    CHECK(hasSameSettings(vanilla, Config()));

    Config config;
    CHECK(!applyGraphicsPreset(config, -1));
    CHECK(!applyGraphicsPreset(config, GRAPHICS_PRESET_COUNT));
    CHECK(hasSameSettings(config, Config()));
    CHECK(getGraphicsPresetKey(-1) == std::string(CUSTOM_PRESET_NAME));
    CHECK(getGraphicsPresetName(-1) == std::string("Custom"));
    CHECK(findGraphicsPreset(std::string("extreme")) == -1);
    CHECK(isInGraphicsPresets("anti_aliasing") && !isInGraphicsPresets("glow"));
}

void testCustom() {
    Config config;
    CHECK(applySetting(config, "graphics_preset", "High") == Applied::Yes);
    CHECK(config.antiAliasing == AntiAliasing::Smaa);
    // Settings that are in no preset do not make it another one
    config.volume = 10;
    config.pictureFinish.glow = 50;
    CHECK(getListed(config) == "high");
    config.lodDistance = 3.0f;
    CHECK(findGraphicsPreset(config) == -1);
    CHECK(getListed(config) == "custom");

    // "custom" changes nothing, and a name that does not exist neither
    const Config before = config;
    CHECK(applySetting(config, "graphics_preset", "custom") == Applied::Yes);
    CHECK(applySetting(config, "graphics_preset", "extreme") == Applied::BadValue);
    CHECK(hasSameSettings(config, before));
    CHECK(hasSameSettings(readIni(toIni(config)), config));

    // Back, without touching the others
    CHECK(applySetting(config, "graphics_preset", "vanilla") == Applied::Yes);
    CHECK(config.volume == 10 && config.pictureFinish.glow == 50);
    CHECK(config.antiAliasing == AntiAliasing::Off && config.lodDistance == 1.0f);
}

void testSources() {
    // What stands by itself wins, on whichever side of the preset it is
    for (const char* text : {"graphics_preset = ultra\nanti_aliasing = off", "anti_aliasing = off\ngraphics_preset = ultra"}) {
        const Config config = readIni(text);
        CHECK(config.antiAliasing == AntiAliasing::Off);
        CHECK(config.ambientOcclusion == AmbientOcclusion::Gtao);
    }
    CHECK(hasSameSettings(readIni("graphics_preset = extreme", 1), Config()));

    // Whoever edits a file that the program wrote can change the preset, or one of its settings
    std::string text = toIni(Config());
    const std::string line = "\ngraphics_preset = vanilla\n";
    size_t pos = text.find(line);
    CHECK(pos != std::string::npos);
    if (pos != std::string::npos) {
        text.replace(pos, line.size(), "\ngraphics_preset = medium\n");
        CHECK(getListed(readIni(text)) == "medium");
        pos = text.find("; anti_aliasing = off");
        CHECK(pos != std::string::npos);
        text.replace(pos, 2, "");
        CHECK(readIni(text).antiAliasing == AntiAliasing::Off);
        CHECK(readIni(text).perPixelLighting);
    }

    Warnings warnings;
    Config config = load("", {}, presetVariable, warnings);
    CHECK(config.antiAliasing == AntiAliasing::Fxaa && config.ambientOcclusion == AmbientOcclusion::Gtao);

    const char* const arguments[] = {"TheNextStory", "--draw-distance=3", "--graphics-preset", "high"};
    const CommandLine commandLine = parseCommandLine(4, arguments);
    CHECK(commandLine.error.empty());
    config = load("", commandLine, noVariables, warnings);
    CHECK(config.drawDistance == 3.0f && config.antiAliasing == AntiAliasing::Smaa);
    // The preset of the command line wins over the environment
    config = load("", commandLine, presetVariable, warnings);
    CHECK(config.antiAliasing == AntiAliasing::Smaa && config.ambientOcclusion == AmbientOcclusion::Standard);
    CHECK(warnings.empty());
    const char* const wrong[] = {"TheNextStory", "--graphics-preset=extreme"};
    CHECK(!parseCommandLine(2, wrong).error.empty());
}

void testChange() {
    set(Config());
    setFile("", Config());
    CHECK(isVanilla());
    for (int i = GRAPHICS_PRESET_COUNT; i-- > 0;) {
        CHECK(change("graphics_preset", getGraphicsPresetKey(i)));
        CHECK(findGraphicsPreset(get()) == i);
    }
    CHECK(isVanilla());
    CHECK(!change("graphics_preset", "extreme"));
    CHECK(change("graphics_preset", "ultra"));
    CHECK(getLodDistance() > 1.0f && getAmbientOcclusion() == AmbientOcclusion::Gtao);
    CHECK(change("ambient_occlusion", "off"));
    CHECK(getListed(get()) == "custom");
    resetToVanilla();
    CHECK(isVanilla() && getListed(get()) == "vanilla");
    setFile("", Config());
    set(Config());
}

} // namespace

void tns_tests::testGraphicsPresets() {
    testTable();
    testCustom();
    testSources();
    testChange();
}
