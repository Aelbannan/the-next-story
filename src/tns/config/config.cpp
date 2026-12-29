// See tns/config.hpp.
//
// Nothing here touches the heaps of the game, so it works before OSInit: new without a tag is malloc
// (atn/MemoryManager.cpp), and there are no static constructors.

#include "../fs/host_files.hpp"

#include <tns/config.hpp>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace tns {
namespace config {
namespace {

// Environment variables, by the setting they override.
constexpr struct {
    const char* variable;
    const char* key;
} ENVIRONMENT[] = {
    {"TNS_DISC_IMAGE", "disc"},
    {"TNS_DATA_DIR", "data_dir"},
    {"TNS_RES_SCALE", "res_scale"},
    {"TNS_FULLSCREEN", "fullscreen"},
    {"TNS_CONTROLLER", "controller"},
    {"TNS_VOLUME", "volume"},
    {"TNS_MUTE", "mute"},
};

// Options with a value.
constexpr struct {
    const char* option;
    const char* key;
} VALUE_OPTIONS[] = {
    {"--disc", "disc"},
    {"--data-dir", "data_dir"},
    {"--res-scale", "res_scale"},
    {"--controller", "controller"},
    {"--volume", "volume"},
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
};

Config& current() {
    static NeverDestroyed<Config> sConfig;
    return sConfig.get();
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

bool isPath(const std::string& key) { return key == "disc" || key == "data_dir"; }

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

// The number that a setting has now, to show what replaced one that is out of range.
std::string getNumber(const Config& config, const std::string& key) {
    return std::to_string(key == "volume" ? config.volume : config.resScale);
}

// Applies a setting and tells of any problem. `source` is where it comes from.
void applyOrWarn(Config& config, const std::string& key, const std::string& value,
                 const std::string& source, Warnings& warnings) {
    switch (applySetting(config, key, value)) {
    case Applied::Yes:
        break;
    case Applied::Clamped:
        warnings.push_back(source + ": " + value + " is out of range, using " +
                           getNumber(config, key));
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
    if (key == "disc") {
        config.discPath = value;
        return Applied::Yes;
    }
    if (key == "data_dir") {
        config.dataDir = value;
        return Applied::Yes;
    }
    if (key == "res_scale") {
        return parseInt(value, MIN_RES_SCALE, MAX_RES_SCALE, config.resScale);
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
    if (key == "volume") {
        return parseInt(value, 0, MAX_VOLUME, config.volume);
    }
    if (key == "mute") {
        return parseBool(value, config.mute);
    }
    return Applied::UnknownKey;
}

void applyIni(Config& config, const std::string& text, Warnings& warnings) {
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
            warnings.push_back(source + " ignored: " + line);
            continue;
        }
        const std::string key = toLower(trim(line.substr(0, equals)));
        applyOrWarn(config, key, parseValue(key, trim(line.substr(equals + 1))), source, warnings);
    }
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
    for (const CommandLine::Setting& setting : commandLine.settings) {
        applyOrWarn(config, setting.key, setting.value, "command line", warnings);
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
           "  --res-scale <1..4>              internal resolution, in multiples of the window's\n"
           "                                  (default: 1)\n"
           "  --fullscreen, --windowed        how to start (default: in a window)\n"
           "  --controller <classic|nunchuk>  controller that the game sees (default: classic)\n"
           "  --volume <0..100>               volume in percent (default: 100)\n"
           "  --mute                          no sound\n"
           "  --help, -h                      show this text\n"
           "\n"
           "Environment variables: TNS_DISC_IMAGE, TNS_DATA_DIR, TNS_RES_SCALE, TNS_FULLSCREEN,\n"
           "TNS_CONTROLLER, TNS_VOLUME and TNS_MUTE.\n"
           "\n"
           "Options override environment variables, which override tns.ini.\n"
           "\n"
           "F11 switches between window and fullscreen, F12 saves a screenshot.\n";
}

std::string toIni(const Config& config) {
    std::string text;
    text += "; Settings of The Next Story. The defaults play like the Wii version.\n"
            "; Delete this file to get the defaults back.\n"
            "\n"
            "[paths]\n"
            "; Disc image of the game: .rvz, .iso, .wbfs, ... Put it in quotes.\n";
    text += "disc = " + quotePath(config.discPath) + "\n";
    text += "; Directory with the files of the disc, used if there is no disc image.\n";
    text += "data_dir = " + quotePath(config.dataDir) + "\n";
    text += "\n"
            "[video]\n"
            "; Internal resolution, in multiples of the window's: 1 (default), 2, 3 or 4.\n";
    text += "res_scale = " + std::to_string(config.resScale) + "\n";
    text += "; Start in fullscreen: true or false (default). F11 switches while the game runs.\n";
    text += std::string("fullscreen = ") + getBoolName(config.fullscreen) + "\n";
    text += "\n"
            "[input]\n"
            "; Controller that the game sees: classic (default) or nunchuk.\n";
    text += std::string("controller = ") + getControllerName(config.controller) + "\n";
    text += "\n"
            "[audio]\n"
            "; In percent: 0 to 100 (default).\n";
    text += "volume = " + std::to_string(config.volume) + "\n";
    text += "; true or false (default).\n";
    text += std::string("mute = ") + getBoolName(config.mute) + "\n";
    return text;
}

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

const Config& get() { return current(); }

void set(const Config& config) { current() = config; }

} // namespace config
} // namespace tns
