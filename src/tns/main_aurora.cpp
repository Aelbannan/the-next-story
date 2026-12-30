// Entry point of TheNextStory: opens the window and runs the game in it. This file
// only sees Aurora's headers.
//
// --help lists the options. They are settings of tns/config.hpp.

#include "../../include/tns/config.hpp"
#include "../../include/tns/net_status.hpp"
#include "fs/disc_nod.hpp"
#include "gfx_aurora/aurora_host.hpp"
#include "gfx_aurora/screenshot.hpp"
#include "gfx_aurora/vi_aurora.hpp"
#ifdef TNS_HAS_TEST_RPC
#include "test_rpc/test_rpc.hpp"
#endif
#include "ui/tns_ui.hpp"
#include "update/update_checker.hpp"

#include <tns_version.h>

#include <aurora/aurora.h>
#include <aurora/main.h>
#include <dolphin/gx.h>
#ifdef TNS_HAS_TEST_RPC
#include <dolphin/gx/GXAurora.h>
#endif

#include <SDL3/SDL_filesystem.h>
#ifdef __ANDROID__
#include <SDL3/SDL_system.h>
#endif
#ifdef TNS_HAS_TEST_RPC
#include <SDL3/SDL_surface.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <string>
#ifdef TNS_HAS_TEST_RPC
#include <vector>
#endif

// The game's main(), in src/main.cpp
extern "C" int tns_game_main();

namespace {

constexpr const char* kVersion = "The Next Story v" TNS_VERSION_STRING " (" TNS_GIT_HASH ")";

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

    // For the settings window: what the file says, without the command line and the environment
    tns::config::Warnings alreadyShown;
    tns::config::setFile(path, tns::config::load(
                                   path, {}, [](const char*) { return std::string(); },
                                   alreadyShown));

    // These include the environment variables, which the DVD code would otherwise read itself
    tns::disc::setImagePath(config.discPath.c_str());
    tns::disc::setDataFolder(config.dataDir.c_str());
}

// The folder that "screenshots" and "texture_packs" go in, with a separator at its end.
std::string getUserFolder(const char* userPath) {
#ifdef __ANDROID__
    // The user cannot reach the other one. This is where the activity keeps tns.ini and the saves.
    if (const char* external = SDL_GetAndroidExternalStoragePath()) {
        return std::string(external) + "/";
    }
#endif
    return userPath != nullptr ? userPath : "";
}

#ifdef TNS_HAS_TEST_RPC
// ---------------------------------------------------------------------------
// Test RPC: what test_rpc.cpp needs of Aurora
// ---------------------------------------------------------------------------

struct Capture {
    AuroraReadbackStream stream = 0;
    uint32_t width = 0;
    uint32_t height = 0;
} s_capture;

void getWindowSize(uint32_t& width, uint32_t& height) {
    const AuroraWindowSize size = aurora_get_window_size();
    width = size.native_fb_width;
    height = size.native_fb_height;
}

void cancelCapture() {
    AuroraReadbackDestroyStream(s_capture.stream);
    s_capture = {};
}

bool beginCapture() {
    s_capture.stream = AuroraReadbackCreateStream();
    if (AuroraReadbackCaptureColor(s_capture.stream, 0, &s_capture.width, &s_capture.height) !=
        GX_TRUE) {
        cancelCapture();
        return false;
    }
    return true;
}

tns::test_rpc::Host::Capture finishCapture(const std::string& path) {
    using Result = tns::test_rpc::Host::Capture;
    std::vector<uint8_t> rgba(size_t{s_capture.width} * s_capture.height * 4);
    AuroraReadbackDest dest = {0, rgba.data(), static_cast<u32>(rgba.size()), GX_FALSE};
    AuroraReadbackGet(s_capture.stream, &dest, 1);
    if (dest.found != GX_TRUE) {
        return Result::Pending;
    }
    // The alpha of the frame buffer is not shown
    SDL_Surface* source = SDL_CreateSurfaceFrom(
        static_cast<int>(s_capture.width), static_cast<int>(s_capture.height),
        SDL_PIXELFORMAT_RGBX32, rgba.data(), static_cast<int>(s_capture.width * 4));
    SDL_Surface* rgb =
        source != nullptr ? SDL_ConvertSurface(source, SDL_PIXELFORMAT_RGB24) : nullptr;
    const bool saved = rgb != nullptr && SDL_SavePNG(rgb, path.c_str());
    SDL_DestroySurface(rgb);
    SDL_DestroySurface(source);
    cancelCapture();
    return saved ? Result::Written : Result::Failed;
}

// Removes "--test-rpc <endpoint>" and "--test-rpc=<endpoint>", which the other parsers do not know.
// The result is empty without the option or TNS_TEST_RPC. False if the option has no value.
bool takeTestRpcOption(int& argc, char* argv[], std::string& endpoint) {
    const std::string option = "--test-rpc";
    if (const char* env = std::getenv("TNS_TEST_RPC")) {
        endpoint = env;
    }
    bool valid = true;
    int kept = 0;
    for (int i = 0; i < argc; i++) {
        const std::string argument = argv[i];
        if (i > 0 && argument == option) {
            endpoint = i + 1 < argc ? argv[++i] : "";
            valid = !endpoint.empty();
        } else if (i > 0 && argument.compare(0, option.size() + 1, option + "=") == 0) {
            endpoint = argument.substr(option.size() + 1);
            valid = !endpoint.empty();
        } else {
            argv[kept++] = argv[i];
        }
    }
    argc = kept;
    argv[argc] = nullptr;
    return valid;
}
#endif

} // namespace

// aurora/main.h renames this: Aurora's own main() calls it
int main(int argc, char* argv[]) {
#ifdef TNS_HAS_TEST_RPC
    std::string testRpcEndpoint;
    if (!takeTestRpcOption(argc, argv, testRpcEndpoint)) {
        std::fputs("TheNextStory: --test-rpc needs a value\n", stderr);
        return EXIT_FAILURE;
    }
#endif
    const tns::config::CommandLine commandLine = tns::config::parseCommandLine(argc, argv);
    if (commandLine.help) {
        std::printf("%s\n\n", kVersion);
        std::fputs(tns::config::getHelpText(), stdout);
#ifdef TNS_HAS_TEST_RPC
        std::fputs("\nFor tests: --test-rpc <port> lets a program on this computer control the game.\n",
                   stdout);
#endif
        return EXIT_SUCCESS;
    }
    if (commandLine.version) {
        std::printf("%s\n", kVersion);
        return EXIT_SUCCESS;
    }
    if (!commandLine.error.empty()) {
        std::fprintf(stderr, "TheNextStory: %s\n\n%s", commandLine.error.c_str(),
                     tns::config::getHelpText());
        return EXIT_FAILURE;
    }
    std::printf("[tns] %s\n", kVersion);

#ifdef TNS_HAS_TEST_RPC
    // Before the window opens, so that a client can be there from the first frame on
    if (!testRpcEndpoint.empty()) {
        tns::update::forbid(); // whatever the settings are
        std::string error;
        if (!tns::test_rpc::start(testRpcEndpoint,
                                  {&getWindowSize, &beginCapture, &finishCapture, &cancelCapture},
                                  error)) {
            std::fprintf(stderr, "TheNextStory: --test-rpc: %s\n", error.c_str());
            return EXIT_FAILURE;
        }
    }
#endif

    // Never freed: Aurora copies it, and the process ends with it
    const char* dataPath = SDL_GetPrefPath(nullptr, "TheNextStory");
    loadConfig(commandLine, dataPath);
    const std::string userFolder = getUserFolder(dataPath);
    tns::screenshot::setUserDirectory(userFolder);
    if (!userFolder.empty()) {
        tns::aurora_host::setDefaultTexturePackDir(userFolder + "texture_packs");
    }

    AuroraConfig config = {};
    config.appName = "The Next Story";
    config.userPath = dataPath;
    config.cachePath = dataPath;
    config.vsync = tns::config::get().vsync;
    config.emulateXfb = true; // the game ends its frames with GXCopyDisp
    config.startFullscreen = tns::config::get().fullscreen;
    config.windowPosX = -1;
    config.windowPosY = -1;
    config.windowWidth = static_cast<uint32_t>(tns::config::get().windowWidth);
    config.windowHeight = static_cast<uint32_t>(tns::config::get().windowHeight);
    config.logCallback = &log;
    config.logLevel = LOG_INFO;
    config.imGuiInitCallback = [](const AuroraWindowSize* size) {
        tns::ui::initStyle(size->width > 0 && size->native_fb_width > 0
                               ? static_cast<float>(size->native_fb_width) /
                                     static_cast<float>(size->width)
                               : 1.0f);
    };
#ifdef TNS_HAS_TEST_RPC
    config.allowCpuAdapter = !testRpcEndpoint.empty(); // CI machines have no other
#endif
    tns::aurora_host::requestShaders();
    const AuroraInfo info = aurora_initialize(argc, argv, &config);
    tns::aurora_host::start(info.windowSize.native_fb_width, info.windowSize.native_fb_height);
    tns::ui::start();
    if (tns::config::get().checkForUpdates) {
        tns::update::checkNow();
    }

    // SCGetAspectRatio says 16:9, so the game's 640x448 picture is anamorphic. It is drawn as large as
    // the window; aurora_host::copyDisplay gives it its shape.
    AuroraSetViewportPolicy(AURORA_VIEWPORT_STRETCH);

    tns::vi_aurora::start();
    const int result = tns_game_main();
#ifdef TNS_HAS_TEST_RPC
    tns::test_rpc::shutdown();
#endif
    tns::vi_aurora::stop();
    tns::net::shutdown();

    tns::aurora_host::shutdown();
    return result;
}
