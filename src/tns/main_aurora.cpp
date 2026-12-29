// Entry point of TheNextStory: opens the window and runs the game in it. This file
// only sees Aurora's headers.

#include "gfx_aurora/vi_aurora.hpp"

#include <aurora/aurora.h>
#include <aurora/main.h>
#include <dolphin/gx.h>

#include <SDL3/SDL_filesystem.h>

#include <cstdio>
#include <cstdlib>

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

} // namespace

// aurora/main.h renames this: Aurora's own main() calls it
int main(int argc, char* argv[]) {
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

    aurora_shutdown();
    return result;
}
