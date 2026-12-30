#pragma once

// The settings of the PC version: tns.ini, environment variables and the command line.
// Every default is the behavior of the Wii version, but for asyncShaders.
//
// Usable from every part of the project: only needs the standard library. All texts are UTF-8.

#include <string>
#include <utility>
#include <vector>

namespace tns {
namespace config {

enum class Controller { Classic, Nunchuk };

// The shape of the picture. Except for Vanilla and Standard, a wider window shows more of the world.
enum class AspectMode {
    Vanilla,   // the 16:9 of the Wii version
    Auto,      // that of the window
    Ultrawide, // 21:9
    Standard,  // the 4:3 of an old television: the picture of the Wii version, squeezed
};

// Whose buttons the menus and hints of the game show.
enum class ButtonPrompts {
    Original,  // those of the Wii
    Automatic, // of the device that was used last
    Xbox,
    PlayStation,
    Switch,
    Keyboard,
};

// How sharp textures stay that are seen at a low angle, like floors.
enum class AnisotropicFiltering { Off, X8, X16 };

enum class AntiAliasing { Off, Fxaa, Smaa };

// Darker corners and creases in the world.
enum class AmbientOcclusion { Off, Standard, Gtao };

// How many pictures are shown. The game itself always counts 30 steps a second, so nothing runs faster with more.
enum class FrameRate {
    Vanilla,  // the 30 of the Wii version
    Sixty,    // one more between two steps of the game, with everything on its way: see tns/frame_rate.hpp
    Uncapped, // as many more as the computer draws
};

enum class RecordingQuality { Normal, High };

// Lan and Direct: the multiplayer of the game over the native network (src/tns/net/), see tns/net_dwc.hpp.
// Wfc and Wiimmfi: over a server for Nintendo WFC, see tns/wfc.h.
enum class MultiplayerMode {
    Off,    // as today on the Wii: its servers are gone, so the game cannot log in. Opens no sockets.
    Lan,    // finds the rooms in the local network
    Direct, // the room at the address `Multiplayer::host`
    Wfc,    // the server `Multiplayer::wfcServer`
    Wiimmfi, // that of Wiimmfi, or another one with `Multiplayer::wfcServer`
};

// How two players share the screen in the story, see tns/coop.hpp.
enum class Coop {
    Off,       // one player, as on the Wii
    LeftRight, // player 1 has the left half
    TopBottom, // player 1 has the upper half
};

// What a player of the co-op mode plays with. Without the mode the first player has the keyboard and any gamepad.
enum class CoopDevice {
    Auto,     // see getCoopDevices
    Keyboard,
    Gamepad1, // in the order in which they were connected
    Gamepad2,
};

enum class OverlayCorner { Off, TopLeft, TopRight, BottomLeft, BottomRight };

// The largest multiple that is no larger than about 4K
constexpr int AUTO_RESOLUTION_SCALE = 0;
constexpr int MIN_RES_SCALE = 1;
constexpr int MAX_RES_SCALE = 4;
constexpr int MAX_VOLUME = 100;
constexpr int MIN_HUD_SCALE = 50;
constexpr int MAX_HUD_SCALE = 125;
constexpr int VANILLA_HUD_SCALE = 100;
constexpr int MAX_GLOW = 100;
constexpr int MAX_SHARPENING = 100;
constexpr int MIN_PICTURE_COLOR = 50; // of brightness, contrast and saturation
constexpr int MAX_PICTURE_COLOR = 150;
constexpr int VANILLA_PICTURE_COLOR = 100;
// Factors. Less than the Wii version makes no sense.
constexpr float VANILLA_DISTANCE = 1.0f;
constexpr float MAX_LOD_DISTANCE = 8.0f;
constexpr float MAX_DRAW_DISTANCE = 4.0f;
constexpr int MIN_WINDOW_SIZE = 320;
constexpr int MAX_WINDOW_SIZE = 16384;
constexpr int MIN_MULTIPLAYER_PORT = 1024;
constexpr int MAX_MULTIPLAYER_PORT = 65535;
constexpr int DEFAULT_MULTIPLAYER_PORT = 45200;

// The last changes to the picture of the world, before the displays and menus are drawn over it. All in percent.
struct PictureFinish {
    int glow = 0;
    int sharpening = 0;
    int brightness = VANILLA_PICTURE_COLOR;
    int contrast = VANILLA_PICTURE_COLOR;
    int saturation = VANILLA_PICTURE_COLOR;

    bool isVanilla() const {
        return glow == 0 && sharpening == 0 && brightness == VANILLA_PICTURE_COLOR &&
               contrast == VANILLA_PICTURE_COLOR && saturation == VANILLA_PICTURE_COLOR;
    }
};

struct Multiplayer {
    MultiplayerMode mode = MultiplayerMode::Off;
    // IPv4 address or name of the computer with the room, for MultiplayerMode::Direct. Empty: only to have a room for
    // others.
    std::string host;
    int port = DEFAULT_MULTIPLAYER_PORT; // of the rooms (UDP)
    // IPv4 address or name of a server for Nintendo WFC. Empty: none for Wfc, "wiimmfi.de" for Wiimmfi.
    std::string wfcServer;
    // The folder "Wii" of the user's data of Dolphin: whose console the server sees. Only read. Empty: one of its own.
    std::string wfcNandDir;
};

struct Config {
    // Where the game's files are: a disc image, and a directory that is used if there is no image.
    // Empty: the places that the DVD code looks in (src/tns/fs/dvd.cpp).
    std::string discPath;
    std::string dataDir;

    // Size of the internal picture, in multiples of the window's size in pixels, or
    // AUTO_RESOLUTION_SCALE.
    int resScale = MIN_RES_SCALE;
    AspectMode aspect = AspectMode::Vanilla;
    bool fullscreen = false;
    bool vsync = true;
    FrameRate frameRate = FrameRate::Vanilla;
    // Of the window when the game starts
    int windowWidth = 1280;
    int windowHeight = 720;
    OverlayCorner fpsOverlay = OverlayCorner::Off;
    // True: shaders that are not ready yet are compiled in the background, and what needs them is not drawn until
    // then. False: the picture waits for them, so nothing is ever missing from it, as on the Wii.
    bool asyncShaders = true;
    // Size of the displays over the field and the battle, in percent
    int hudScale = VANILLA_HUD_SCALE;

    // Sets of these are in tns/graphics_presets.hpp
    AntiAliasing antiAliasing = AntiAliasing::Off;
    AnisotropicFiltering anisotropicFiltering = AnisotropicFiltering::Off;
    AmbientOcclusion ambientOcclusion = AmbientOcclusion::Off;
    // Lights models and scenery for each pixel instead of each corner of their triangles
    bool perPixelLighting = false;
    // How much further away than on the Wii models change to simpler ones,
    float lodDistance = VANILLA_DISTANCE;
    // and how much further the world and the people in it are drawn. Neither changes how anything moves.
    float drawDistance = VANILLA_DISTANCE;
    PictureFinish pictureFinish;

    // Whether textures are replaced by .png and .dds files with the names that Dolphin gives them, and the
    // folder of those. Empty: "texture_packs" in the folder of the user's data.
    bool texturePacks = false;
    std::string texturePackDir;

    Controller controller = Controller::Classic;
    ButtonPrompts buttonPrompts = ButtonPrompts::Original;

    int volume = MAX_VOLUME; // in percent
    bool mute = false;

    // Of videos, which F9 starts and stops. No larger than the game's picture.
    int recordingHeight = 1080; // 720, 1080 or 1440
    RecordingQuality recordingQuality = RecordingQuality::Normal;

    Coop coop = Coop::Off;
    CoopDevice coopPlayer1 = CoopDevice::Auto;
    CoopDevice coopPlayer2 = CoopDevice::Auto;

    // Used from the next login in the "Network" menu of the game on
    Multiplayer multiplayer;

    // Asks GitHub for a newer release when the game starts. Without it and `multiplayer` the game never uses the
    // network by itself.
    bool checkForUpdates = false;
};

using Warnings = std::vector<std::string>;

struct CommandLine {
    struct Setting {
        std::string key; // as in tns.ini
        std::string value;
    };

    std::string configPath; // empty without --config
    bool help = false;
    bool version = false;
    std::vector<Setting> settings;
    Warnings warnings;
    std::string error; // not empty if the command line is wrong
};

// Gives an empty text for a variable that is not set.
using EnvLookup = std::string (*)(const char* name);

enum class Applied {
    Yes,
    Clamped,  // the number is out of range, so the closest one that is allowed was set
    BadValue, // `config` stays as it was, also for UnknownKey
    UnknownKey,
};

// Sets one setting by its name in tns.ini.
Applied applySetting(Config& config, const std::string& key, const std::string& value);

// Applies the text of an INI file. Lines that make no sense are skipped with a warning.
void applyIni(Config& config, const std::string& text, Warnings& warnings);
void applyEnvironment(Config& config, EnvLookup lookup, Warnings& warnings);
CommandLine parseCommandLine(int argc, const char* const* argv);
void applyCommandLine(Config& config, const CommandLine& commandLine, Warnings& warnings);
const char* getHelpText();

// A commented INI file with these values. With the values of a graphics preset it has the name of the preset, and those
// settings only as comments: so whoever edits the file can change either.
std::string toIni(const Config& config);
// Replaces the file by that of toIni. Creates its directory.
bool saveIni(const std::string& path, const Config& config);

// Command line > environment > INI file > defaults. Creates the INI file with the defaults if it
// does not exist, and never changes one that does. An empty `path` stands for no file.
Config load(const std::string& path, const CommandLine& commandLine, EnvLookup lookup,
            Warnings& warnings);

// An environment variable of this process, an EnvLookup.
std::string getEnvironment(const char* name);

// The settings of this process: the defaults until set() is called, which has to happen before the
// game starts its threads. Only for the thread that runs the window: the game has the functions at the
// end of this file, which say so.
const Config& get();
void set(const Config& config);

// --- Changes while the game runs ---

// Where save() writes to, and what the file has now: the settings without those of the environment and
// of the command line, which must not get into it. An empty path stands for no file.
void setFile(const std::string& path, const Config& contents);
const std::string& getFilePath();

// Changes a setting now and in the file, at the next save(). False for a value that makes no sense, and
// for the paths of the game: it has its files open.
bool change(const std::string& key, const std::string& value);
// The defaults for everything but the paths.
void resetToVanilla();
bool isVanilla();

// Whether all settings have the same values.
bool hasSameSettings(const Config& a, const Config& b);

// Every setting by its name in tns.ini, with its value as change() takes it.
// `graphics_preset` too, which is "custom" for the values of no preset.
std::vector<std::pair<std::string, std::string>> listSettings(const Config& config);

bool hasUnsavedChanges();
// True if there was nothing to save.
bool save();

// --- The picture ---

// The multiple that stands behind `resScale` for a window of this size in pixels.
int getResolutionScale(int resScale, int windowWidth, int windowHeight);

// Width by height of the window, for AspectMode::Auto.
void setRuntimeAspect(float aspect);

// How much more of the world the picture shows than that of the Wii version, as factors that are at least
// 1. At most one is larger. Both are exactly 1 for the picture of the Wii version. For any thread.
struct ViewExtent {
    float x = 1.0f;
    float y = 1.0f;
};
ViewExtent getViewExtent();
// While the screen is split (tns/coop.hpp) that is the extent of one half: each is drawn like a window of its own.
// Off for the whole picture. For any thread.
void setSplit(Coop split);
Coop getSplit();
// Of a picture with this shape, width by height. Vanilla is that of the Wii version.
ViewExtent getViewExtentOf(float aspect);
// The shape of one half of such a picture.
float getHalfAspect(float aspect, Coop split);

// The setting `hudScale` as a factor: exactly 1 for the size of the Wii version. For any thread.
float getHudScale();

// The settings of these names. For any thread.
FrameRate getFrameRate();
AntiAliasing getAntiAliasing();
AmbientOcclusion getAmbientOcclusion();
bool getPerPixelLighting();
PictureFinish getPictureFinish();
// Both are exactly 1 for the distances of the Wii version, and never less.
float getLodDistance();
float getDrawDistance();

Multiplayer getMultiplayer();

Coop getCoop();
// Who has what with this number of gamepads, never Auto and never both the same. Auto: the first player takes the
// keyboard and the second one the gamepad; with two gamepads each has one, and the keyboard is the first player's too.
struct CoopDevices {
    CoopDevice first;
    CoopDevice second;
};
CoopDevices getCoopDevices(const Config& config, int gamepads);

// How much room the graphics settings need for what is drawn, in multiples of Aurora's own size.
int getDrawBufferScale(const Config& config);

} // namespace config
} // namespace tns
