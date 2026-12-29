// Entry point of TheNextStory: opens the window and runs the game in it. This file
// only sees Aurora's headers.
//
// --disc <path>      the disc image to play: .rvz, .iso, .wbfs, ...
// --data-dir <path>  the directory with the files of the disc, used if there is no disc image
//
// Without them the environment variables TNS_DISC_IMAGE and TNS_DATA_DIR say where the game is, see
// fs/dvd.cpp.

#include "audio/audio_output.hpp"
#include "fs/disc_nod.hpp"
#include "gfx_aurora/vi_aurora.hpp"

#include <aurora/aurora.h>
#include <aurora/main.h>
#include <dolphin/gx.h>

#include <SDL3/SDL_filesystem.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

// The game's main(), in src/main.cpp
extern "C" int tns_game_main();

namespace {

const char* getLevelName(AuroraLogLevel level) {
    switch (level) {
    case LOG_DEBUG:
        return "debug";
    case LOG_INFO:
        return "info";
    case LOG_WARNING:
        return "warning";
    case LOG_ERROR:
        return "error";
    case LOG_FATAL:
        return "fatal";
    }
    return "?";
}

void log(AuroraLogLevel level, const char* module, const char* message, unsigned int len) {
    std::FILE* out = level >= LOG_ERROR ? stderr : stdout;
    std::fprintf(out, "[%s] %s: %.*s\n", module, getLevelName(level), static_cast<int>(len),
                 message);
    if (level == LOG_FATAL) {
        std::fflush(nullptr);
        std::abort();
    }
}

struct PathOption {
    const char* name;
    void (*set)(const char* path);
};

const PathOption PATH_OPTIONS[] = {
    {"--disc", &tns::disc::setImagePath},
    {"--data-dir", &tns::disc::setDataFolder},
};

// Takes both "--disc path" and "--disc=path". The arguments are UTF-8 on every host: on Windows SDL
// makes them from the wide command line. False if a path is missing. Another option is not taken for
// the path: one that starts with "--" needs the form with "=".
bool parseArguments(int argc, char* argv[]) {
    for (int i = 1; i < argc; i++) {
        const PathOption* found = nullptr;
        const char* path = nullptr;
        for (const PathOption& option : PATH_OPTIONS) {
            const size_t length = std::strlen(option.name);
            if (std::strncmp(argv[i], option.name, length) != 0) {
                continue;
            }
            if (argv[i][length] == '=') {
                found = &option;
                path = argv[i] + length + 1;
            } else if (argv[i][length] == '\0') {
                found = &option;
                const bool hasPath = i + 1 < argc && std::strncmp(argv[i + 1], "--", 2) != 0;
                path = hasPath ? argv[++i] : "";
            }
            if (found != nullptr) {
                break;
            }
        }

        if (found == nullptr) {
            std::fprintf(stderr, "Unknown argument '%s' ignored\n", argv[i]);
        } else if (path[0] == '\0') {
            std::fprintf(stderr, "%s needs a path\n", found->name);
            return false;
        } else {
            found->set(path);
        }
    }
    return true;
}

} // namespace

// aurora/main.h renames this: Aurora's own main() calls it
int main(int argc, char* argv[]) {
    if (!parseArguments(argc, argv)) {
        return EXIT_FAILURE;
    }

    // Never freed: Aurora copies it, and the process ends with it
    const char* dataPath = SDL_GetPrefPath(nullptr, "TheNextStory");

    AuroraConfig config = {};
    config.appName = "The Next Story";
    config.userPath = dataPath;
    config.cachePath = dataPath;
    config.vsync = true;
    config.emulateXfb = true; // the game ends its frames with GXCopyDisp
    config.windowPosX = -1;
    config.windowPosY = -1;
    config.windowWidth = 1280;
    config.windowHeight = 720;
    config.logCallback = &log;
    config.logLevel = LOG_INFO;
    aurora_initialize(argc, argv, &config);

    // SCGetAspectRatio says 16:9, so the game's 640x448 picture is anamorphic
    AuroraSetViewportPolicy(AURORA_VIEWPORT_STRETCH);

    tns::vi_aurora::start();
    const int result = tns_game_main();
    tns::vi_aurora::stop();

    tns::audio::shutdown(); // before SDL_Quit takes the device away
    aurora_shutdown();
    return result;
}
