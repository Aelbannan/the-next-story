// Entry point of TheNextStory: opens the window and runs the game in it. This file
// only sees Aurora's headers.
//
// --help lists the options. They are settings of tns/config.hpp.

#include "../../include/tns/config.hpp"
#include "audio/audio_output.hpp"
#include "fs/disc_nod.hpp"
#include "gfx_aurora/aurora_host.hpp"
#include "gfx_aurora/screenshot.hpp"
#include "gfx_aurora/vi_aurora.hpp"

#include <aurora/aurora.h>
#include <aurora/main.h>
#include <dolphin/gx.h>

#include <SDL3/SDL_filesystem.h>
#ifdef __ANDROID__
#include <SDL3/SDL_system.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <string>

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

void loadConfig(const tns::config::CommandLine& commandLine, const char* userPath) {
    std::string path = commandLine.configPath;
    if (path.empty() && userPath != nullptr) {
        path = std::string(userPath) + "tns.ini";
    }
    tns::config::Warnings warnings;
    const tns::config::Config config =
        tns::config::load(path, commandLine, &tns::config::getEnvironment, warnings);
    for (const std::string& warning : warnings) {
        std::fprintf(stderr, "[config] %s\n", warning.c_str());
    }
    tns::config::set(config);

    // These include the environment variables, which the DVD code would otherwise read itself
    tns::disc::setImagePath(config.discPath.c_str());
    tns::disc::setDataFolder(config.dataDir.c_str());
}

// The folder that "screenshots" goes in, with a separator at its end.
std::string getScreenshotParent(const char* userPath) {
#ifdef __ANDROID__
    // The user cannot reach the other one. This is where the activity keeps tns.ini and the saves.
    if (const char* external = SDL_GetAndroidExternalStoragePath()) {
        return std::string(external) + "/";
    }
#endif
    return userPath != nullptr ? userPath : "";
}

} // namespace

// aurora/main.h renames this: Aurora's own main() calls it
int main(int argc, char* argv[]) {
    const tns::config::CommandLine commandLine = tns::config::parseCommandLine(argc, argv);
    if (commandLine.help) {
        std::fputs(tns::config::getHelpText(), stdout);
        return EXIT_SUCCESS;
    }
    if (!commandLine.error.empty()) {
        std::fprintf(stderr, "TheNextStory: %s\n\n%s", commandLine.error.c_str(),
                     tns::config::getHelpText());
        return EXIT_FAILURE;
    }

    // Never freed: Aurora copies it, and the process ends with it
    const char* dataPath = SDL_GetPrefPath(nullptr, "TheNextStory");
    loadConfig(commandLine, dataPath);
    tns::screenshot::setUserDirectory(getScreenshotParent(dataPath));

    AuroraConfig config = {};
    config.appName = "The Next Story";
    config.userPath = dataPath;
    config.cachePath = dataPath;
    config.vsync = true;
    config.emulateXfb = true; // the game ends its frames with GXCopyDisp
    config.startFullscreen = tns::config::get().fullscreen;
    config.windowPosX = -1;
    config.windowPosY = -1;
    config.windowWidth = 1280;
    config.windowHeight = 720;
    config.logCallback = &log;
    config.logLevel = LOG_INFO;
    const AuroraInfo info = aurora_initialize(argc, argv, &config);
    tns::aurora_host::start(info.windowSize.native_fb_width, info.windowSize.native_fb_height);

    // SCGetAspectRatio says 16:9, so the game's 640x448 picture is anamorphic
    AuroraSetViewportPolicy(AURORA_VIEWPORT_STRETCH);

    tns::vi_aurora::start();
    const int result = tns_game_main();
    tns::vi_aurora::stop();

    tns::audio::shutdown(); // before SDL_Quit takes the device away
    aurora_shutdown();
    return result;
}
