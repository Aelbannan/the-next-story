// See tns/config.hpp.
//
// Nothing here touches the heaps of the game, so it works before OSInit: new without a tag is malloc
// (atn/MemoryManager.cpp), and there are no static constructors.

#include "../fs/host_files.hpp"

#include <tns/config.hpp>
#include <tns/graphics_presets.hpp>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <mutex>

namespace tns {
namespace config {
namespace {

// Environment variables, by the setting they override. The preset is before what it sets.
constexpr struct {
    const char* variable;
    const char* key;
} ENVIRONMENT[] = {
    {"TNS_DISC_IMAGE", "disc"},
    {"TNS_DATA_DIR", "data_dir"},
    {"TNS_GRAPHICS_PRESET", "graphics_preset"},
    {"TNS_RES_SCALE", "res_scale"},
    {"TNS_ASPECT", "aspect"},
    {"TNS_VSYNC", "vsync"},
    {"TNS_FRAME_RATE", "frame_rate"},
    {"TNS_WINDOW_WIDTH", "window_width"},
    {"TNS_WINDOW_HEIGHT", "window_height"},
    {"TNS_FPS_OVERLAY", "fps_overlay"},
    {"TNS_ASYNC_SHADERS", "async_shaders"},
    {"TNS_HUD_SCALE", "hud_scale"},
    {"TNS_ANTI_ALIASING", "anti_aliasing"},
    {"TNS_ANISOTROPIC_FILTERING", "anisotropic_filtering"},
    {"TNS_AMBIENT_OCCLUSION", "ambient_occlusion"},
    {"TNS_PER_PIXEL_LIGHTING", "per_pixel_lighting"},
    {"TNS_LOD_DISTANCE", "lod_distance"},
    {"TNS_DRAW_DISTANCE", "draw_distance"},
    {"TNS_GLOW", "glow"},
    {"TNS_SHARPENING", "sharpening"},
    {"TNS_PICTURE_BRIGHTNESS", "picture_brightness"},
    {"TNS_PICTURE_CONTRAST", "picture_contrast"},
    {"TNS_PICTURE_SATURATION", "picture_saturation"},
    {"TNS_TEXTURE_PACKS", "texture_packs"},
    {"TNS_TEXTURE_PACK_DIR", "texture_pack_dir"},
    {"TNS_FULLSCREEN", "fullscreen"},
    {"TNS_CONTROLLER", "controller"},
    {"TNS_BUTTON_PROMPTS", "button_prompts"},
    {"TNS_COOP", "coop"},
    {"TNS_COOP_PLAYER1", "coop_player1"},
    {"TNS_COOP_PLAYER2", "coop_player2"},
    {"TNS_VOLUME", "volume"},
    {"TNS_MUTE", "mute"},
    {"TNS_RECORDING_HEIGHT", "recording_height"},
    {"TNS_RECORDING_QUALITY", "recording_quality"},
    {"TNS_MULTIPLAYER_MODE", "multiplayer_mode"},
    {"TNS_MULTIPLAYER_HOST", "multiplayer_host"},
    {"TNS_MULTIPLAYER_PORT", "multiplayer_port"},
    {"TNS_WFC_SERVER", "wfc_server"},
    {"TNS_WFC_NAND_DIR", "wfc_nand_dir"},
    {"TNS_CHECK_FOR_UPDATES", "check_for_updates"},
};

// Options with a value.
constexpr struct {
    const char* option;
    const char* key;
} VALUE_OPTIONS[] = {
    {"--disc", "disc"},
    {"--data-dir", "data_dir"},
    {"--res-scale", "res_scale"},
    {"--aspect", "aspect"},
    {"--window-width", "window_width"},
    {"--window-height", "window_height"},
    {"--frame-rate", "frame_rate"},
    {"--fps-overlay", "fps_overlay"},
    {"--hud-scale", "hud_scale"},
    {"--graphics-preset", "graphics_preset"},
    {"--anti-aliasing", "anti_aliasing"},
    {"--anisotropic-filtering", "anisotropic_filtering"},
    {"--ambient-occlusion", "ambient_occlusion"},
    {"--lod-distance", "lod_distance"},
    {"--draw-distance", "draw_distance"},
    {"--glow", "glow"},
    {"--sharpening", "sharpening"},
    {"--picture-brightness", "picture_brightness"},
    {"--picture-contrast", "picture_contrast"},
    {"--picture-saturation", "picture_saturation"},
    {"--texture-pack-dir", "texture_pack_dir"},
    {"--controller", "controller"},
    {"--button-prompts", "button_prompts"},
    {"--coop", "coop"},
    {"--coop-player1", "coop_player1"},
    {"--coop-player2", "coop_player2"},
    {"--volume", "volume"},
    {"--recording-height", "recording_height"},
    {"--recording-quality", "recording_quality"},
    {"--mp-mode", "multiplayer_mode"},
    {"--mp-host", "multiplayer_host"},
    {"--mp-port", "multiplayer_port"},
    {"--wfc-server", "wfc_server"},
    {"--wfc-nand-dir", "wfc_nand_dir"},
};

// Options without one.
constexpr struct {
    const char* option;
    const char* key;
    const char* value;
} SWITCHES[] = {
    {"--fullscreen", "fullscreen", "true"},
    {"--windowed", "fullscreen", "false"},
    {"--mute", "mute", "true"},
    {"--vsync", "vsync", "true"},
    {"--no-vsync", "vsync", "false"},
    {"--async-shaders", "async_shaders", "true"},
    {"--no-async-shaders", "async_shaders", "false"},
    {"--per-pixel-lighting", "per_pixel_lighting", "true"},
    {"--no-per-pixel-lighting", "per_pixel_lighting", "false"},
    {"--texture-packs", "texture_packs", "true"},
    {"--no-texture-packs", "texture_packs", "false"},
    {"--check-for-updates", "check_for_updates", "true"},
    {"--no-check-for-updates", "check_for_updates", "false"},
};

// By their values
constexpr const char* ASPECT_NAMES[] = {"vanilla", "auto", "ultrawide", "standard"};
constexpr const char* FRAME_RATE_NAMES[] = {"vanilla", "60", "uncapped"};
constexpr const char* RECORDING_QUALITY_NAMES[] = {"normal", "high"};
constexpr const char* MULTIPLAYER_MODE_NAMES[] = {"off", "lan", "direct", "wfc", "wiimmfi"};
constexpr const char* COOP_NAMES[] = {"off", "left_right", "top_bottom"};
constexpr const char* COOP_DEVICE_NAMES[] = {"auto", "keyboard", "gamepad1", "gamepad2"};
constexpr const char* ANTI_ALIASING_NAMES[] = {"off", "fxaa", "smaa"};
constexpr const char* ANISOTROPIC_FILTERING_NAMES[] = {"off", "8x", "16x"};
constexpr const char* AMBIENT_OCCLUSION_NAMES[] = {"off", "standard", "gtao"};
constexpr const char* CORNER_NAMES[] = {"off", "top-left", "top-right", "bottom-left",
                                        "bottom-right"};
constexpr const char* PROMPT_NAMES[] = {"original", "auto", "xbox", "playstation", "switch",
                                        "keyboard"};

// SCGetAspectRatio says 16:9
constexpr float WII_ASPECT = 16.0f / 9.0f;
constexpr float ULTRAWIDE_ASPECT = 21.0f / 9.0f;

// Of the names of the DNS
constexpr size_t MAX_HOST_LENGTH = 253;

// About 4K: 2560x1440 is not to get four times as many pixels, but the borders of a window do not count
constexpr double MAX_AUTO_PIXELS = 3840.0 * 2160.0 * 1.125;

// What the settings are now, and what the file is to have
struct State {
    Config config;
    std::string filePath;
    Config fileConfig;
    bool isUnsaved = false;
};

State& state() {
    static NeverDestroyed<State> sState;
    return sState.get();
}

// For the functions that other threads call
std::atomic<AspectMode> gAspectMode{AspectMode::Vanilla};
std::atomic<float> gRuntimeAspect{WII_ASPECT};

std::atomic<FrameRate> gFrameRate{FrameRate::Vanilla};
std::atomic<int> gHudScale{VANILLA_HUD_SCALE};

std::atomic<AntiAliasing> gAntiAliasing{AntiAliasing::Off};
std::atomic<AmbientOcclusion> gAmbientOcclusion{AmbientOcclusion::Off};
std::atomic<bool> gPerPixelLighting{false};
std::atomic<float> gLodDistance{VANILLA_DISTANCE};
std::atomic<float> gDrawDistance{VANILLA_DISTANCE};
std::atomic<int> gGlow{0};
std::atomic<int> gSharpening{0};
std::atomic<int> gPictureBrightness{VANILLA_PICTURE_COLOR};
std::atomic<int> gPictureContrast{VANILLA_PICTURE_COLOR};
std::atomic<int> gPictureSaturation{VANILLA_PICTURE_COLOR};

std::atomic<Coop> gCoop{Coop::Off};
std::atomic<Coop> gSplit{Coop::Off};

std::mutex gMultiplayerMutex;
Multiplayer& multiplayer() {
    static NeverDestroyed<Multiplayer> sMultiplayer;
    return sMultiplayer.get();
}

void publish() {
    constexpr auto RELAXED = std::memory_order_relaxed;
    const Config& config = state().config;
    {
        const std::lock_guard<std::mutex> lock(gMultiplayerMutex);
        multiplayer() = config.multiplayer;
    }
    gAspectMode.store(config.aspect, RELAXED);
    gFrameRate.store(config.frameRate, RELAXED);
    gHudScale.store(config.hudScale, RELAXED);
    gCoop.store(config.coop, RELAXED);
    gAntiAliasing.store(config.antiAliasing, RELAXED);
    gAmbientOcclusion.store(config.ambientOcclusion, RELAXED);
    gPerPixelLighting.store(config.perPixelLighting, RELAXED);
    gLodDistance.store(config.lodDistance, RELAXED);
    gDrawDistance.store(config.drawDistance, RELAXED);
    gGlow.store(config.pictureFinish.glow, RELAXED);
    gSharpening.store(config.pictureFinish.sharpening, RELAXED);
    gPictureBrightness.store(config.pictureFinish.brightness, RELAXED);
    gPictureContrast.store(config.pictureFinish.contrast, RELAXED);
    gPictureSaturation.store(config.pictureFinish.saturation, RELAXED);
}

// The defaults, with the paths of `config`.
Config makeVanilla(const Config& config) {
    Config vanilla;
    vanilla.discPath = config.discPath;
    vanilla.dataDir = config.dataDir;
    vanilla.texturePackDir = config.texturePackDir;
    return vanilla;
}

bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

std::string trim(const std::string& text) {
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && isSpace(text[begin])) {
        begin++;
    }
    while (end > begin && isSpace(text[end - 1])) {
        end--;
    }
    return text.substr(begin, end - begin);
}

// ASCII only, whatever the locale is
std::string toLower(std::string text) {
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c + ('a' - 'A'));
        }
    }
    return text;
}

Applied parseBool(const std::string& text, bool& out) {
    const std::string value = toLower(text);
    if (value == "true" || value == "1" || value == "yes" || value == "on") {
        out = true;
    } else if (value == "false" || value == "0" || value == "no" || value == "off") {
        out = false;
    } else {
        return Applied::BadValue;
    }
    return Applied::Yes;
}

Applied parseInt(const std::string& text, int min, int max, int& out) {
    char* end;
    // Gives the largest or smallest long for a number beyond, which is clamped as well
    const long value = std::strtol(text.c_str(), &end, 10);
    if (end == text.c_str() || *end != '\0') {
        return Applied::BadValue;
    }
    const long allowed = std::clamp<long>(value, min, max);
    out = static_cast<int>(allowed);
    return allowed == value ? Applied::Yes : Applied::Clamped;
}

// Hundredths, so that the file has the same number as the program.
constexpr double FACTOR_STEPS = 100.0;

// A number like 2 or 1.5, always with a point: strtod would follow the locale.
Applied parseFactor(const std::string& text, float min, float max, float& out) {
    const bool isNegative = !text.empty() && text[0] == '-';
    double value = 0.0;
    double place = 0.1; // of the next digit behind the point
    bool hasPoint = false;
    bool hasDigits = false;
    for (size_t i = isNegative ? 1 : 0; i < text.size(); i++) {
        const char c = text[i];
        if (c == '.' && !hasPoint) {
            hasPoint = true;
        } else if (c < '0' || c > '9') {
            return Applied::BadValue;
        } else {
            hasDigits = true;
            if (!hasPoint) {
                value = std::min(value * 10.0 + (c - '0'), 1.0e9);
            } else {
                value += (c - '0') * place;
                place *= 0.1;
            }
        }
    }
    if (!hasDigits) {
        return Applied::BadValue;
    }
    if (isNegative) {
        value = -value;
    }
    const double allowed = std::clamp<double>(value, min, max);
    out = static_cast<float>(std::round(allowed * FACTOR_STEPS) / FACTOR_STEPS);
    return allowed == value ? Applied::Yes : Applied::Clamped;
}

std::string formatFactor(float value) {
    const long hundredths = std::lround(static_cast<double>(value) * FACTOR_STEPS);
    std::string text = std::to_string(hundredths / 100) + '.' + std::to_string(hundredths / 10 % 10);
    if (hundredths % 10 != 0) {
        text += std::to_string(hundredths % 10);
    }
    return text;
}

// An IPv4 address or a name. Not whether it exists.
bool isHostName(const std::string& text) {
    return text.size() <= MAX_HOST_LENGTH && std::all_of(text.begin(), text.end(), [](char c) {
               return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' ||
                      c == '-' || c == '_';
           });
}

// Sets `out` to the value whose name is `text`.
template <typename Enum, size_t N>
Applied parseName(const std::string& text, const char* const (&names)[N], Enum& out) {
    const std::string name = toLower(text);
    for (size_t i = 0; i < N; i++) {
        if (name == names[i]) {
            out = static_cast<Enum>(i);
            return Applied::Yes;
        }
    }
    return Applied::BadValue;
}

// The game has the files of these open
bool isGamePath(const std::string& key) { return key == "disc" || key == "data_dir"; }

bool isPath(const std::string& key) { return isGamePath(key) || key == "texture_pack_dir" || key == "wfc_nand_dir"; }

bool startsComment(char c) { return c == ';' || c == '#'; }

// The value of a line of the INI file, without quotes and a comment behind it.
std::string parseValue(const std::string& key, const std::string& text) {
    if (!text.empty() && text[0] == '"') {
        // The end is the last quote with nothing but a comment behind it: a path may contain others. So
        // a comment behind a value in quotes must not have any.
        for (size_t quote = text.rfind('"'); quote > 0; quote = text.rfind('"', quote - 1)) {
            const std::string rest = trim(text.substr(quote + 1));
            if (rest.empty() || startsComment(rest[0])) {
                return text.substr(1, quote - 1);
            }
        }
        return text;
    }
    // Names of files may have a '#' or ';' behind a space
    if (!isPath(key)) {
        for (size_t i = 0; i < text.size(); i++) {
            if (startsComment(text[i]) && (i == 0 || isSpace(text[i - 1]))) {
                return trim(text.substr(0, i));
            }
        }
    }
    return text;
}

std::string quotePath(const std::string& path) { return path.empty() ? path : '"' + path + '"'; }

const char* getBoolName(bool value) { return value ? "true" : "false"; }

const char* getControllerName(Controller controller) {
    return controller == Controller::Nunchuk ? "nunchuk" : "classic";
}

// What a setting has now, to show what replaced a number that is out of range.
std::string getValue(const Config& config, const std::string& key) {
    for (const auto& setting : listSettings(config)) {
        if (setting.first == key) {
            return setting.second;
        }
    }
    return "";
}

// Applies a setting and tells of any problem. `source` is where it comes from.
void applyOrWarn(Config& config, const std::string& key, const std::string& value,
                 const std::string& source, Warnings& warnings) {
    switch (applySetting(config, key, value)) {
    case Applied::Yes:
        break;
    case Applied::Clamped:
        warnings.push_back(source + ": " + value + " is out of range, using " +
                           getValue(config, key));
        break;
    case Applied::BadValue:
        warnings.push_back(source + " ignored: " + key + " does not take '" + value + "'");
        break;
    case Applied::UnknownKey:
        warnings.push_back(source + " ignored: there is no setting '" + key + "'");
        break;
    }
}

HostString toHost(const std::string& text) { return HostString(text.data(), text.size()); }

bool readFile(const std::string& path, std::string& text) {
    const FilePtr file = openHostFile(toHost(path), "rb");
    if (file == nullptr) {
        return false;
    }
    char buffer[4096];
    size_t count;
    while ((count = std::fread(buffer, 1, sizeof(buffer), file.get())) > 0) {
        text.append(buffer, count);
    }
    return std::ferror(file.get()) == 0;
}

} // namespace

Applied applySetting(Config& config, const std::string& key, const std::string& value) {
    // A line break would add settings to the file
    if ((isPath(key) || key == "wfc_server") && value.find_first_of("\r\n") != std::string::npos) {
        return Applied::BadValue;
    }
    if (key == "disc") {
        config.discPath = value;
        return Applied::Yes;
    }
    if (key == "data_dir") {
        config.dataDir = value;
        return Applied::Yes;
    }
    if (key == "res_scale") {
        if (toLower(value) == "auto" || value == "0") {
            config.resScale = AUTO_RESOLUTION_SCALE;
            return Applied::Yes;
        }
        return parseInt(value, MIN_RES_SCALE, MAX_RES_SCALE, config.resScale);
    }
    if (key == "aspect") {
        // The ratios too, as in MonadoPC
        const std::string name = value == "21:9" ? "ultrawide" : value == "4:3" ? "standard" : value;
        return parseName(name, ASPECT_NAMES, config.aspect);
    }
    if (key == "vsync") {
        return parseBool(value, config.vsync);
    }
    if (key == "frame_rate") {
        const std::string name = toLower(value);
        return parseName(name == "30" ? "vanilla" : name == "sixty" ? "60" : name, FRAME_RATE_NAMES,
                         config.frameRate);
    }
    if (key == "window_width") {
        return parseInt(value, MIN_WINDOW_SIZE, MAX_WINDOW_SIZE, config.windowWidth);
    }
    if (key == "window_height") {
        return parseInt(value, MIN_WINDOW_SIZE, MAX_WINDOW_SIZE, config.windowHeight);
    }
    if (key == "fps_overlay") {
        return parseName(value, CORNER_NAMES, config.fpsOverlay);
    }
    if (key == "async_shaders") {
        return parseBool(value, config.asyncShaders);
    }
    if (key == "hud_scale") {
        return parseInt(value, MIN_HUD_SCALE, MAX_HUD_SCALE, config.hudScale);
    }
    if (key == GRAPHICS_PRESET_KEY) {
        const std::string name = toLower(value);
        if (name == CUSTOM_PRESET_NAME) {
            return Applied::Yes; // the settings themselves say what it is
        }
        const int preset = findGraphicsPreset(name);
        return preset >= 0 && applyGraphicsPreset(config, preset) ? Applied::Yes : Applied::BadValue;
    }
    if (key == "anti_aliasing") {
        return parseName(value, ANTI_ALIASING_NAMES, config.antiAliasing);
    }
    if (key == "anisotropic_filtering") {
        const std::string name = toLower(value);
        return parseName(name == "8" || name == "16" || name == "x8" || name == "x16"
                             ? (name.back() == '8' ? "8x" : "16x")
                             : name,
                         ANISOTROPIC_FILTERING_NAMES, config.anisotropicFiltering);
    }
    if (key == "ambient_occlusion") {
        return parseName(value, AMBIENT_OCCLUSION_NAMES, config.ambientOcclusion);
    }
    if (key == "per_pixel_lighting") {
        return parseBool(value, config.perPixelLighting);
    }
    if (key == "lod_distance") {
        return parseFactor(value, VANILLA_DISTANCE, MAX_LOD_DISTANCE, config.lodDistance);
    }
    if (key == "draw_distance") {
        return parseFactor(value, VANILLA_DISTANCE, MAX_DRAW_DISTANCE, config.drawDistance);
    }
    if (key == "glow") {
        return parseInt(value, 0, MAX_GLOW, config.pictureFinish.glow);
    }
    if (key == "sharpening") {
        return parseInt(value, 0, MAX_SHARPENING, config.pictureFinish.sharpening);
    }
    if (key == "picture_brightness") {
        return parseInt(value, MIN_PICTURE_COLOR, MAX_PICTURE_COLOR, config.pictureFinish.brightness);
    }
    if (key == "picture_contrast") {
        return parseInt(value, MIN_PICTURE_COLOR, MAX_PICTURE_COLOR, config.pictureFinish.contrast);
    }
    if (key == "picture_saturation") {
        return parseInt(value, MIN_PICTURE_COLOR, MAX_PICTURE_COLOR, config.pictureFinish.saturation);
    }
    if (key == "texture_packs") {
        return parseBool(value, config.texturePacks);
    }
    if (key == "texture_pack_dir") {
        config.texturePackDir = value;
        return Applied::Yes;
    }
    if (key == "fullscreen") {
        return parseBool(value, config.fullscreen);
    }
    if (key == "controller") {
        const std::string name = toLower(value);
        for (Controller controller : {Controller::Classic, Controller::Nunchuk}) {
            if (name == getControllerName(controller)) {
                config.controller = controller;
                return Applied::Yes;
            }
        }
        return Applied::BadValue;
    }
    if (key == "button_prompts") {
        return parseName(toLower(value) == "automatic" ? "auto" : value, PROMPT_NAMES,
                         config.buttonPrompts);
    }
    if (key == "coop") {
        const std::string name = toLower(value);
        return parseName(name == "horizontal" || name == "side_by_side" ? "left_right" : name == "vertical" ? "top_bottom" : name,
                         COOP_NAMES, config.coop);
    }
    if (key == "coop_player1") {
        return parseName(value, COOP_DEVICE_NAMES, config.coopPlayer1);
    }
    if (key == "coop_player2") {
        return parseName(value, COOP_DEVICE_NAMES, config.coopPlayer2);
    }
    if (key == "volume") {
        return parseInt(value, 0, MAX_VOLUME, config.volume);
    }
    if (key == "mute") {
        return parseBool(value, config.mute);
    }
    if (key == "recording_height") {
        int height;
        if (parseInt(value, 720, 1440, height) != Applied::Yes || (height != 720 && height != 1080 && height != 1440)) {
            return Applied::BadValue;
        }
        config.recordingHeight = height;
        return Applied::Yes;
    }
    if (key == "recording_quality") {
        return parseName(value, RECORDING_QUALITY_NAMES, config.recordingQuality);
    }
    if (key == "multiplayer_mode") {
        return parseName(value, MULTIPLAYER_MODE_NAMES, config.multiplayer.mode);
    }
    if (key == "multiplayer_host") {
        const std::string host = trim(value);
        if (!isHostName(host)) {
            return Applied::BadValue;
        }
        config.multiplayer.host = host;
        return Applied::Yes;
    }
    if (key == "multiplayer_port") {
        return parseInt(value, MIN_MULTIPLAYER_PORT, MAX_MULTIPLAYER_PORT, config.multiplayer.port);
    }
    if (key == "wfc_server") {
        const std::string server = trim(value);
        if (!isHostName(server)) {
            return Applied::BadValue;
        }
        config.multiplayer.wfcServer = server;
        return Applied::Yes;
    }
    if (key == "wfc_nand_dir") {
        config.multiplayer.wfcNandDir = value;
        return Applied::Yes;
    }
    if (key == "check_for_updates") {
        return parseBool(value, config.checkForUpdates);
    }
    return Applied::UnknownKey;
}

namespace {

// A preset sets many settings, so it comes before all others of the same source: those are for the exceptions.
void applyIniLines(Config& config, const std::string& text, bool presets, Warnings& warnings) {
    // Some Windows editors start a file with a byte order mark
    size_t pos = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;

    for (int number = 1; pos < text.size(); number++) {
        const size_t end = std::min(text.find('\n', pos), text.size());
        const std::string line = trim(text.substr(pos, end - pos));
        pos = end + 1;

        // The names of the settings are unique, so the sections are only for the reader
        if (line.empty() || startsComment(line[0]) || line[0] == '[') {
            continue;
        }
        const std::string source = "line " + std::to_string(number);
        const size_t equals = line.find('=');
        if (equals == std::string::npos) {
            if (!presets) {
                warnings.push_back(source + " ignored: " + line);
            }
            continue;
        }
        const std::string key = toLower(trim(line.substr(0, equals)));
        if ((key == GRAPHICS_PRESET_KEY) == presets) {
            applyOrWarn(config, key, parseValue(key, trim(line.substr(equals + 1))), source, warnings);
        }
    }
}

} // namespace

void applyIni(Config& config, const std::string& text, Warnings& warnings) {
    applyIniLines(config, text, true, warnings);
    applyIniLines(config, text, false, warnings);
}

void applyEnvironment(Config& config, EnvLookup lookup, Warnings& warnings) {
    // The DVD code prefers a disc image to a directory. But one that is only in the file must not
    // win over this directory.
    if (!lookup("TNS_DATA_DIR").empty()) {
        config.discPath.clear();
    }
    for (const auto& entry : ENVIRONMENT) {
        const std::string value = lookup(entry.variable);
        if (!value.empty()) {
            applyOrWarn(config, entry.key, value, entry.variable, warnings);
        }
    }
}

CommandLine parseCommandLine(int argc, const char* const* argv) {
    CommandLine result;
    Config scratch; // to check the values

    for (int i = 1; i < argc; i++) {
        const std::string argument = argv[i];
        if (argument == "--help" || argument == "-h") {
            result.help = true;
            continue;
        }
        if (argument == "--version") {
            result.version = true;
            continue;
        }
        if (argument.compare(0, 2, "--") != 0) {
            // Not an error: macOS and its debuggers pass some of their own, like -psn_...
            result.warnings.push_back("argument '" + argument + "' ignored");
            continue;
        }

        const auto* const found =
            std::find_if(std::begin(SWITCHES), std::end(SWITCHES),
                         [&](const auto& entry) { return argument == entry.option; });
        if (found != std::end(SWITCHES)) {
            result.settings.push_back({found->key, found->value});
            continue;
        }

        // Both "--option value" and "--option=value"
        const size_t equals = argument.find('=');
        const std::string option = argument.substr(0, equals);
        const char* key = nullptr;
        for (const auto& entry : VALUE_OPTIONS) {
            if (option == entry.option) {
                key = entry.key;
            }
        }
        if (key == nullptr && option != "--config") {
            result.error = "unknown option " + argument;
            return result;
        }

        // A value that starts with "--" needs the form with "="
        std::string value;
        if (equals != std::string::npos) {
            value = argument.substr(equals + 1);
        } else if (i + 1 < argc && std::strncmp(argv[i + 1], "--", 2) != 0) {
            value = argv[++i];
        }
        if (value.empty()) {
            result.error = option + " needs a value";
            return result;
        }
        if (key == nullptr) {
            result.configPath = value;
        } else if (applySetting(scratch, key, value) == Applied::BadValue) {
            result.error = option + " does not take '" + value + "'";
            return result;
        } else {
            result.settings.push_back({key, value});
        }
    }
    return result;
}

void applyCommandLine(Config& config, const CommandLine& commandLine, Warnings& warnings) {
    warnings.insert(warnings.end(), commandLine.warnings.begin(), commandLine.warnings.end());
    // As in applyEnvironment
    for (const CommandLine::Setting& setting : commandLine.settings) {
        if (setting.key == "data_dir") {
            config.discPath.clear();
        }
    }
    for (const bool presets : {true, false}) { // as in applyIniLines
        for (const CommandLine::Setting& setting : commandLine.settings) {
            if ((setting.key == GRAPHICS_PRESET_KEY) == presets) {
                applyOrWarn(config, setting.key, setting.value, "command line", warnings);
            }
        }
    }
}

const char* getHelpText() {
    return "Usage: TheNextStory [options]\n"
           "\n"
           "  --disc <path>                   disc image of the game: .rvz, .iso, .wbfs, ...\n"
           "  --data-dir <path>               directory with the files of the disc, used if there is\n"
           "                                  no disc image\n"
           "  --config <path>                 settings file to use instead of the default tns.ini;\n"
           "                                  created if it does not exist\n"
           "  --res-scale <auto|1..4>         internal resolution, in multiples of the window's\n"
           "                                  (default: 1); auto: up to about 4K\n"
           "  --aspect <vanilla|auto|ultrawide|standard>\n"
           "                                  shape of the picture (default: vanilla); auto: that of\n"
           "                                  the window; ultrawide: 21:9; standard: 4:3\n"
           "  --fullscreen, --windowed        how to start (default: in a window)\n"
           "  --window-width <pixels>         size of the window (default: 1280x720)\n"
           "  --window-height <pixels>\n"
           "  --vsync, --no-vsync             whether to wait for the screen (default: vsync)\n"
           "  --frame-rate <vanilla|60|uncapped>\n"
           "                                  pictures per second (default: vanilla, which is 30);\n"
           "                                  the game has the same speed with all of them\n"
           "  --fps-overlay <corner>          frames per second: top-left, top-right, bottom-left,\n"
           "                                  bottom-right or off (default)\n"
           "  --async-shaders, --no-async-shaders\n"
           "                                  whether objects may show up late while their shaders\n"
           "                                  compile (default), or the game waits for them\n"
           "  --hud-scale <50..125>           size of the displays over the field in percent\n"
           "                                  (default: 100)\n"
           "  --graphics-preset <vanilla|medium|high|ultra>\n"
           "                                  sets the resolution and the options from here to\n"
           "                                  --draw-distance; the options themselves override it\n"
           "  --anti-aliasing <off|fxaa|smaa> smooths the edges of the world (default: off)\n"
           "  --anisotropic-filtering <off|8x|16x>\n"
           "                                  sharper textures at low angles (default: off)\n"
           "  --ambient-occlusion <off|standard|gtao>\n"
           "                                  darker corners and creases (default: off)\n"
           "  --per-pixel-lighting, --no-per-pixel-lighting\n"
           "                                  whether light is smooth on large triangles (default:\n"
           "                                  not)\n"
           "  --lod-distance <1..8>           how much further away models stay detailed\n"
           "                                  (default: 1)\n"
           "  --draw-distance <1..4>          how much further the world and its people are drawn\n"
           "                                  (default: 1)\n"
           "  --glow <0..100>                 glow around lights in percent (default: 0)\n"
           "  --sharpening <0..100>           in percent (default: 0)\n"
           "  --picture-brightness <50..150>  colors of the world in percent (default: 100)\n"
           "  --picture-contrast <50..150>\n"
           "  --picture-saturation <50..150>\n"
           "  --texture-packs, --no-texture-packs\n"
           "                                  whether to replace textures with .png and .dds files\n"
           "                                  that are named as in Dolphin (default: not)\n"
           "  --texture-pack-dir <path>       directory of those files (default: texture_packs beside\n"
           "                                  the default tns.ini)\n"
           "  --controller <classic|nunchuk>  controller that the game sees (default: classic)\n"
           "  --button-prompts <original|auto|xbox|playstation|switch|keyboard>\n"
           "                                  buttons in menus and hints (default: original); auto:\n"
           "                                  those of the device used last\n"
           "  --coop <off|left_right|top_bottom>\n"
           "                                  two players in the story, each with a half of the screen\n"
           "                                  (default: off); the second one steers an ally\n"
           "  --coop-player1 <auto|keyboard|gamepad1|gamepad2>\n"
           "  --coop-player2 <auto|keyboard|gamepad1|gamepad2>\n"
           "                                  what they play with (default: auto)\n"
           "  --volume <0..100>               volume in percent (default: 100)\n"
           "  --mute                          no sound\n"
           "  --recording-height <720|1080|1440>\n"
           "                                  lines of the videos that F9 records (default: 1080)\n"
           "  --recording-quality <normal|high>\n"
           "                                  high makes files twice as large (default: normal)\n"
           "  --mp-mode <off|lan|direct|wfc|wiimmfi>\n"
           "                                  multiplayer without Nintendo's servers (default: off):\n"
           "                                  lan finds rooms in the local network, direct the one\n"
           "                                  at --mp-host; wfc uses the server --wfc-server, wiimmfi\n"
           "                                  that of Wiimmfi\n"
           "  --mp-host <address>             IPv4 address or name of the player with the room\n"
           "  --mp-port <1024..65535>         UDP port of the rooms (default: 45200)\n"
           "  --wfc-server <address>          IPv4 address or name of a server for Nintendo WFC\n"
           "  --wfc-nand-dir <path>           folder Wii of Dolphin, whose console the server is to\n"
           "                                  see (default: a console of its own)\n"
           "  --check-for-updates, --no-check-for-updates\n"
           "                                  whether to ask GitHub for a newer release at the start\n"
           "                                  (default: not); nothing is downloaded or installed\n"
           "  --version                       show the version\n"
           "  --help, -h                      show this text\n"
           "\n"
           "Environment variables: TNS_DISC_IMAGE, TNS_DATA_DIR, TNS_RES_SCALE, TNS_ASPECT,\n"
           "TNS_FULLSCREEN, TNS_WINDOW_WIDTH, TNS_WINDOW_HEIGHT, TNS_VSYNC, TNS_FPS_OVERLAY,\n"
           "TNS_FRAME_RATE, TNS_RECORDING_HEIGHT, TNS_RECORDING_QUALITY,\n"
           "TNS_ASYNC_SHADERS, TNS_HUD_SCALE, TNS_GRAPHICS_PRESET, TNS_ANTI_ALIASING,\n"
           "TNS_ANISOTROPIC_FILTERING, TNS_AMBIENT_OCCLUSION, TNS_PER_PIXEL_LIGHTING,\n"
           "TNS_LOD_DISTANCE, TNS_DRAW_DISTANCE, TNS_GLOW, TNS_SHARPENING,\n"
           "TNS_PICTURE_BRIGHTNESS, TNS_PICTURE_CONTRAST, TNS_PICTURE_SATURATION,\n"
           "TNS_TEXTURE_PACKS, TNS_TEXTURE_PACK_DIR, TNS_CONTROLLER, TNS_BUTTON_PROMPTS,\n"
           "TNS_COOP, TNS_COOP_PLAYER1, TNS_COOP_PLAYER2,\n"
           "TNS_VOLUME, TNS_MUTE, TNS_MULTIPLAYER_MODE, TNS_MULTIPLAYER_HOST,\n"
           "TNS_MULTIPLAYER_PORT, TNS_WFC_SERVER, TNS_WFC_NAND_DIR and\n"
           "TNS_CHECK_FOR_UPDATES.\n"
           "\n"
           "Options override environment variables, which override tns.ini.\n"
           "\n"
           "F1 opens the settings, F9 starts and stops a video, F11 switches between window and\n"
           "fullscreen, F12 saves a screenshot.\n";
}

namespace {

// With a `preset` its settings are only comments: a line of their own would override another preset.
std::string writeSettings(const Config& config, int preset) {
    std::string text;
    const auto writeGraphics = [&](const char* key, const std::string& value) {
        text += (preset >= 0 && isInGraphicsPresets(key) ? std::string("; ") : std::string()) + key + " = " + value + "\n";
    };
    text += "; Settings of The Next Story. The defaults play like the Wii version, but for async_shaders.\n"
            "; Delete this file to get the defaults back.\n"
            "\n"
            "[paths]\n"
            "; Disc image of the game: .rvz, .iso, .wbfs, ... Put it in quotes.\n";
    text += "disc = " + quotePath(config.discPath) + "\n";
    text += "; Directory with the files of the disc, used if there is no disc image.\n";
    text += "data_dir = " + quotePath(config.dataDir) + "\n";
    text += "\n"
            "[video]\n"
            "; Graphics settings to choose with one line: vanilla (default), medium, high or ultra. Its settings\n"
            "; are below as comments. To change one, remove the ';' before it: such a line overrides the preset.\n"
            "; custom: all of them have lines of their own.\n";
    text += std::string(GRAPHICS_PRESET_KEY) + " = " + getGraphicsPresetKey(preset) + "\n";
    text += "; Internal resolution, in multiples of the window's: 1 (default), 2, 3, 4, or auto for\n"
            "; as much as fits into about 4K.\n";
    writeGraphics("res_scale",
                  config.resScale == AUTO_RESOLUTION_SCALE ? "auto" : std::to_string(config.resScale));
    text += "; Shape of the picture: vanilla (16:9, default), auto for that of the window, ultrawide (21:9)\n"
            "; or standard (4:3, squeezed). auto and ultrawide show more of the world.\n";
    text += std::string("aspect = ") + ASPECT_NAMES[static_cast<size_t>(config.aspect)] + "\n";
    text += "; Start in fullscreen: true or false (default). F11 switches while the game runs.\n";
    text += std::string("fullscreen = ") + getBoolName(config.fullscreen) + "\n";
    text += "; Size of the window at the start (default: 1280 and 720).\n";
    text += "window_width = " + std::to_string(config.windowWidth) + "\n";
    text += "window_height = " + std::to_string(config.windowHeight) + "\n";
    text += "; Wait for the screen, so that the picture does not tear: true (default) or false.\n";
    text += std::string("vsync = ") + getBoolName(config.vsync) + "\n";
    text += "; Pictures per second: vanilla (30, default), 60, or uncapped for as many as the computer draws. The\n"
            "; game has the same speed with all of them; the additional pictures show what moves on its way.\n";
    text += std::string("frame_rate = ") + FRAME_RATE_NAMES[static_cast<size_t>(config.frameRate)] + "\n";
    text += "; Frames per second: off (default), top-left, top-right, bottom-left or bottom-right.\n";
    text += std::string("fps_overlay = ") + CORNER_NAMES[static_cast<size_t>(config.fpsOverlay)] +
            "\n";
    text += "; Compile new shaders in the background: true (default) leaves objects out until theirs are\n"
            "; ready. false always shows every object, as on the Wii, but can stutter the first time.\n";
    text += std::string("async_shaders = ") + getBoolName(config.asyncShaders) + "\n";
    text += "; Size of the displays over the field and the battle in percent: 50 to 125 (default: 100).\n";
    text += "hud_scale = " + std::to_string(config.hudScale) + "\n";
    text += "; Smooth the edges of the world, not of the menus: off (default), fxaa (fast) or smaa (sharper).\n";
    writeGraphics("anti_aliasing", ANTI_ALIASING_NAMES[static_cast<size_t>(config.antiAliasing)]);
    text += "; Sharper textures on floors and walls seen at a low angle: off (default), 8x or 16x.\n";
    writeGraphics("anisotropic_filtering",
                  ANISOTROPIC_FILTERING_NAMES[static_cast<size_t>(config.anisotropicFiltering)]);
    text += "; Darker corners and creases: off (default), standard, or gtao, which is more exact.\n";
    writeGraphics("ambient_occlusion", AMBIENT_OCCLUSION_NAMES[static_cast<size_t>(config.ambientOcclusion)]);
    text += "; Light each pixel of the world instead of each corner of its triangles: true or false (default).\n";
    writeGraphics("per_pixel_lighting", getBoolName(config.perPixelLighting));
    text += "; How much further away than on the Wii models stay detailed: 1.0 (default) to 8.0.\n";
    writeGraphics("lod_distance", formatFactor(config.lodDistance));
    text += "; How much further the world and the people in it are drawn: 1.0 (default) to 4.0.\n";
    writeGraphics("draw_distance", formatFactor(config.drawDistance));
    text += "; Soft glow around lights in dark places, and sharpening, in percent: 0 (default) to 100.\n";
    text += "glow = " + std::to_string(config.pictureFinish.glow) + "\n";
    text += "sharpening = " + std::to_string(config.pictureFinish.sharpening) + "\n";
    text += "; Colors of the world, not of the menus, in percent: 50 to 150 (default: 100).\n";
    text += "picture_brightness = " + std::to_string(config.pictureFinish.brightness) + "\n";
    text += "picture_contrast = " + std::to_string(config.pictureFinish.contrast) + "\n";
    text += "picture_saturation = " + std::to_string(config.pictureFinish.saturation) + "\n";
    text += "; Replace textures with .png and .dds files named as in Dolphin: true or false (default).\n";
    text += std::string("texture_packs = ") + getBoolName(config.texturePacks) + "\n";
    text += "; Directory of those files. Empty: texture_packs, beside the default tns.ini.\n";
    text += "texture_pack_dir = " + quotePath(config.texturePackDir) + "\n";
    text += "\n"
            "[input]\n"
            "; Controller that the game sees: classic (default) or nunchuk.\n";
    text += std::string("controller = ") + getControllerName(config.controller) + "\n";
    text += "; Buttons in menus and hints: original (default, those of the Wii), auto (of the device used\n"
            "; last), xbox, playstation, switch or keyboard.\n";
    text += std::string("button_prompts = ") + PROMPT_NAMES[static_cast<size_t>(config.buttonPrompts)] +
            "\n";
    text += "\n"
            "[coop]\n"
            "; Two players in the story: off (default), left_right or top_bottom for the halves of the screen. The\n"
            "; second one steers an ally. Menus, events and places without allies fill the screen, for player 1.\n";
    text += std::string("coop = ") + COOP_NAMES[static_cast<size_t>(config.coop)] + "\n";
    text += "; What they play with: auto (default), keyboard, gamepad1 or gamepad2. auto gives the keyboard to player 1\n"
            "; and the gamepad to player 2, or a gamepad to each.\n";
    text += std::string("coop_player1 = ") + COOP_DEVICE_NAMES[static_cast<size_t>(config.coopPlayer1)] + "\n";
    text += std::string("coop_player2 = ") + COOP_DEVICE_NAMES[static_cast<size_t>(config.coopPlayer2)] + "\n";
    text += "\n"
            "[audio]\n"
            "; In percent: 0 to 100 (default).\n";
    text += "volume = " + std::to_string(config.volume) + "\n";
    text += "; true or false (default).\n";
    text += std::string("mute = ") + getBoolName(config.mute) + "\n";
    text += "\n"
            "[recording]\n"
            "; Lines of the videos that F9 starts and stops: 720, 1080 (default) or 1440. Never more than the\n"
            "; picture of the game has.\n";
    text += "recording_height = " + std::to_string(config.recordingHeight) + "\n";
    text += "; normal (default) or high, with files twice as large.\n";
    text += std::string("recording_quality = ") +
            RECORDING_QUALITY_NAMES[static_cast<size_t>(config.recordingQuality)] + "\n";
    text += "\n"
            "[multiplayer]\n"
            "; Play the matches of the \"Network\" menu without Nintendo's servers, which are gone:\n"
            "; off (default) never uses the network, lan finds the rooms in the local network by itself,\n"
            "; direct looks for the one at multiplayer_host, wfc logs in to the server wfc_server, wiimmfi to\n"
            "; that of Wiimmfi. Used from the next login in that menu on.\n";
    text += std::string("multiplayer_mode = ") + MULTIPLAYER_MODE_NAMES[static_cast<size_t>(config.multiplayer.mode)] +
            "\n";
    text += "; IPv4 address or name of the player with the room, for direct. The one with the room leaves it empty.\n";
    text += "multiplayer_host = " + config.multiplayer.host + "\n";
    text += "; UDP port of the rooms: 1024 to 65535 (default: 45200). The same for all players.\n";
    text += "multiplayer_port = " + std::to_string(config.multiplayer.port) + "\n";
    text += "; IPv4 address or name of a server for Nintendo WFC, for wfc. For wiimmfi empty is wiimmfi.de.\n"
            "; The connection to it is not encrypted.\n";
    text += "wfc_server = " + config.multiplayer.wfcServer + "\n";
    text += "; The folder Wii of the user's data of Dolphin, to be the same console there. It is only read.\n"
            "; Empty (default): a console of its own, made at random.\n";
    text += "wfc_nand_dir = " + quotePath(config.multiplayer.wfcNandDir) + "\n";
    text += "\n"
            "[updates]\n"
            "; Ask GitHub for a newer release at every start: true or false (default). Nothing is downloaded\n"
            "; or installed.\n";
    text += std::string("check_for_updates = ") + getBoolName(config.checkForUpdates) + "\n";
    return text;
}

} // namespace

bool hasSameSettings(const Config& a, const Config& b) { return writeSettings(a, -1) == writeSettings(b, -1); }

std::string toIni(const Config& config) { return writeSettings(config, findGraphicsPreset(config)); }

bool saveIni(const std::string& path, const Config& config) {
    const HostString file = toHost(path);
#ifdef _WIN32
    const size_t slash = file.find_last_of("/\\");
#else
    const size_t slash = file.rfind('/');
#endif
    if (slash != HostString::npos && slash > 0) {
        createFolders(file.substr(0, slash)); // an error also keeps the file from being opened
    }
    FilePtr out = openHostFile(file, "wb");
    if (out == nullptr) {
        return false;
    }
    const std::string text = toIni(config);
    const bool isWritten = std::fwrite(text.data(), 1, text.size(), out.get()) == text.size();
    return std::fclose(out.release()) == 0 && isWritten;
}

Config load(const std::string& path, const CommandLine& commandLine, EnvLookup lookup,
            Warnings& warnings) {
    Config config;

    if (!path.empty()) {
        // Does not follow links: one that leads nowhere is not to be replaced
        if (getFileInfo(toHost(path), false).type == FileType::None) {
            if (!saveIni(path, config)) {
                warnings.push_back("cannot create " + path);
            }
        } else {
            std::string text;
            if (readFile(path, text)) {
                applyIni(config, text, warnings);
            } else {
                warnings.push_back("cannot read " + path);
            }
        }
    }

    applyEnvironment(config, lookup, warnings);
    applyCommandLine(config, commandLine, warnings);
    return config;
}

std::string getEnvironment(const char* name) {
    const HostString value = getRootDir(name, "");
    return std::string(value.data(), value.size());
}

const Config& get() { return state().config; }

void set(const Config& config) {
    state().config = config;
    publish();
}

void setFile(const std::string& path, const Config& contents) {
    state().filePath = path;
    state().fileConfig = contents;
    state().isUnsaved = false;
}

const std::string& getFilePath() { return state().filePath; }

bool change(const std::string& key, const std::string& value) {
    if (isGamePath(key)) {
        return false;
    }
    const Applied applied = applySetting(state().config, key, value);
    if (applied != Applied::Yes && applied != Applied::Clamped) {
        return false;
    }
    publish();
    applySetting(state().fileConfig, key, value);
    state().isUnsaved = true;
    return true;
}

void resetToVanilla() {
    state().config = makeVanilla(state().config);
    publish();
    state().fileConfig = makeVanilla(state().fileConfig);
    state().isUnsaved = true;
}

bool isVanilla() { return hasSameSettings(get(), makeVanilla(get())); }

std::vector<std::pair<std::string, std::string>> listSettings(const Config& config) {
    std::vector<std::pair<std::string, std::string>> settings;
    const std::string text = writeSettings(config, -1);
    for (size_t pos = 0; pos < text.size();) {
        const size_t end = std::min(text.find('\n', pos), text.size());
        const std::string line = text.substr(pos, end - pos);
        pos = end + 1;
        const size_t equals = line.find(" =");
        if (line.empty() || startsComment(line[0]) || line[0] == '[' || equals == std::string::npos) {
            continue;
        }
        const std::string key = line.substr(0, equals);
        settings.emplace_back(key, key == GRAPHICS_PRESET_KEY
                                       ? getGraphicsPresetKey(findGraphicsPreset(config))
                                       : parseValue(key, trim(line.substr(equals + 2))));
    }
    return settings;
}

bool hasUnsavedChanges() { return state().isUnsaved; }

bool save() {
    if (!state().isUnsaved) {
        return true;
    }
    if (state().filePath.empty() || !saveIni(state().filePath, state().fileConfig)) {
        return false;
    }
    state().isUnsaved = false;
    return true;
}

int getResolutionScale(int resScale, int windowWidth, int windowHeight) {
    if (resScale != AUTO_RESOLUTION_SCALE) {
        return resScale;
    }
    const double pixels = static_cast<double>(windowWidth) * windowHeight;
    int scale = MIN_RES_SCALE;
    if (pixels <= 0.0) {
        return scale; // minimized
    }
    while (scale < MAX_RES_SCALE && pixels * (scale + 1) * (scale + 1) <= MAX_AUTO_PIXELS) {
        scale++;
    }
    return scale;
}

FrameRate getFrameRate() { return gFrameRate.load(std::memory_order_relaxed); }

float getHudScale() { return static_cast<float>(gHudScale.load(std::memory_order_relaxed)) / 100.0f; }

AntiAliasing getAntiAliasing() { return gAntiAliasing.load(std::memory_order_relaxed); }

AmbientOcclusion getAmbientOcclusion() { return gAmbientOcclusion.load(std::memory_order_relaxed); }

bool getPerPixelLighting() { return gPerPixelLighting.load(std::memory_order_relaxed); }

PictureFinish getPictureFinish() {
    PictureFinish finish;
    finish.glow = gGlow.load(std::memory_order_relaxed);
    finish.sharpening = gSharpening.load(std::memory_order_relaxed);
    finish.brightness = gPictureBrightness.load(std::memory_order_relaxed);
    finish.contrast = gPictureContrast.load(std::memory_order_relaxed);
    finish.saturation = gPictureSaturation.load(std::memory_order_relaxed);
    return finish;
}

float getLodDistance() { return gLodDistance.load(std::memory_order_relaxed); }

float getDrawDistance() { return gDrawDistance.load(std::memory_order_relaxed); }

Multiplayer getMultiplayer() {
    const std::lock_guard<std::mutex> lock(gMultiplayerMutex);
    return multiplayer();
}

int getDrawBufferScale(const Config& config) {
    // A split screen draws the world twice.
    // With both settings at their maximum the towns and the ship need up to a tenth of this. But too little ends the
    // game, and Aurora only makes the buffers larger between frames
    return config.lodDistance > VANILLA_DISTANCE || config.drawDistance > VANILLA_DISTANCE ||
                   config.coop != Coop::Off
               ? 2
               : 1;
}

void setRuntimeAspect(float aspect) {
    if (std::isfinite(aspect) && aspect > 0.0f) {
        gRuntimeAspect.store(aspect, std::memory_order_relaxed);
    }
}

Coop getCoop() { return gCoop.load(std::memory_order_relaxed); }

CoopDevices getCoopDevices(const Config& config, int gamepads) {
    const auto choose = [](CoopDevice wanted, CoopDevice taken, std::initializer_list<CoopDevice> order) {
        if (wanted != CoopDevice::Auto && wanted != taken) {
            return wanted;
        }
        return *std::find_if(order.begin(), order.end(), [&](CoopDevice device) { return device != taken; });
    };
    using D = CoopDevice;
    const bool hasBoth = gamepads >= 2;
    const D first = config.coopPlayer1 != D::Auto ? config.coopPlayer1
                    : hasBoth ? choose(D::Auto, config.coopPlayer2, {D::Gamepad1, D::Gamepad2})
                              : choose(D::Auto, config.coopPlayer2, {D::Keyboard, D::Gamepad1});
    const D second = hasBoth ? choose(config.coopPlayer2, first, {D::Gamepad2, D::Gamepad1})
                             : choose(config.coopPlayer2, first, {D::Gamepad1, D::Keyboard});
    return {first, second};
}

void setSplit(Coop split) { gSplit.store(split, std::memory_order_relaxed); }

Coop getSplit() { return gSplit.load(std::memory_order_relaxed); }

float getHalfAspect(float aspect, Coop split) {
    return split == Coop::LeftRight ? aspect * 0.5f : split == Coop::TopBottom ? aspect * 2.0f : aspect;
}

ViewExtent getViewExtentOf(float aspect) {
    // Windows have whole pixels: 1366x768 is 16:9 as well
    if (std::abs(aspect / WII_ASPECT - 1.0f) < 0.005f) {
        return {};
    }
    if (aspect > WII_ASPECT) {
        return {aspect / WII_ASPECT, 1.0f};
    }
    return {1.0f, WII_ASPECT / aspect};
}

ViewExtent getViewExtent() {
    float aspect = WII_ASPECT;
    const AspectMode mode = gAspectMode.load(std::memory_order_relaxed);
    if (mode == AspectMode::Ultrawide) {
        aspect = ULTRAWIDE_ASPECT;
    } else if (mode == AspectMode::Auto) {
        aspect = gRuntimeAspect.load(std::memory_order_relaxed);
    }
    return getViewExtentOf(getHalfAspect(aspect, getSplit()));
}

} // namespace config
} // namespace tns
