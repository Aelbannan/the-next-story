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

constexpr int MIN_RES_SCALE = 1;
constexpr int MAX_RES_SCALE = 4;
constexpr int MAX_VOLUME = 100;

struct Config {
    // Where the game's files are: a disc image, and a directory that is used if there is no image.
    // Empty: the places that the DVD code looks in (src/tns/fs/dvd.cpp).
    std::string discPath;
    std::string dataDir;

    // Size of the internal picture, in multiples of the window's size in pixels.
    int resScale = MIN_RES_SCALE;
    bool fullscreen = false;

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
// game starts its threads.
const Config& get();
void set(const Config& config);

} // namespace config
} // namespace tns
