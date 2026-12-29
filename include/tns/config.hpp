#pragma once

// The settings of the PC version: tns.ini, environment variables and the command line.
// Every default is the behavior of the Wii version.
//
// Usable from every part of the project: only needs the standard library. All texts are UTF-8.

#include <string>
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

enum class OverlayCorner { Off, TopLeft, TopRight, BottomLeft, BottomRight };

// The largest multiple that is no larger than about 4K
constexpr int AUTO_RESOLUTION_SCALE = 0;
constexpr int MIN_RES_SCALE = 1;
constexpr int MAX_RES_SCALE = 4;
constexpr int MAX_VOLUME = 100;
constexpr int MIN_WINDOW_SIZE = 320;
constexpr int MAX_WINDOW_SIZE = 16384;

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
    // Of the window when the game starts
    int windowWidth = 1280;
    int windowHeight = 720;
    OverlayCorner fpsOverlay = OverlayCorner::Off;

    Controller controller = Controller::Classic;

    int volume = MAX_VOLUME; // in percent
    bool mute = false;
};

using Warnings = std::vector<std::string>;

struct CommandLine {
    struct Setting {
        std::string key; // as in tns.ini
        std::string value;
    };

    std::string configPath; // empty without --config
    bool help = false;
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

// A commented INI file with these values.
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
// game starts its threads. Only for the thread that runs the window, but for getViewExtent().
const Config& get();
void set(const Config& config);

// --- Changes while the game runs ---

// Where save() writes to, and what the file has now: the settings without those of the environment and
// of the command line, which must not get into it. An empty path stands for no file.
void setFile(const std::string& path, const Config& contents);
const std::string& getFilePath();

// Changes a setting now and in the file, at the next save(). False for a value that makes no sense, and
// for the paths: the game has its files open.
bool change(const std::string& key, const std::string& value);
// Everything but the paths.
void resetToVanilla();
bool isVanilla();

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

} // namespace config
} // namespace tns
