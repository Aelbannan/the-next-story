// The settings (tns/config.hpp): the INI file, the environment, the command line and what wins.

#include "test.hpp"

#include <tns/config.hpp>

#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace stdfs = std::filesystem;

using namespace tns::config;

namespace {

struct Variable {
    const char* name;
    const char* value;
};

// What lookUp finds
std::vector<Variable> gVariables;

std::string lookUp(const char* name) {
    for (const Variable& variable : gVariables) {
        if (std::strcmp(variable.name, name) == 0) {
            return variable.value;
        }
    }
    return "";
}

template <typename... Args>
CommandLine parse(Args... arguments) {
    const char* const argv[] = {"TheNextStory", arguments...};
    return parseCommandLine(static_cast<int>(std::size(argv)), argv);
}

Config readIni(const std::string& text, size_t warningCount = 0) {
    Config config;
    Warnings warnings;
    applyIni(config, text, warnings);
    CHECK(warnings.size() == warningCount);
    return config;
}

bool isEqual(const Config& a, const Config& b) {
    return a.discPath == b.discPath && a.dataDir == b.dataDir && a.resScale == b.resScale &&
           a.fullscreen == b.fullscreen && a.controller == b.controller && a.volume == b.volume &&
           a.mute == b.mute && a.aspect == b.aspect && a.vsync == b.vsync &&
           a.frameRate == b.frameRate && a.recordingHeight == b.recordingHeight &&
           a.recordingQuality == b.recordingQuality && a.checkForUpdates == b.checkForUpdates &&
           a.windowWidth == b.windowWidth && a.windowHeight == b.windowHeight &&
           a.coop == b.coop && a.coopPlayer1 == b.coopPlayer1 && a.coopPlayer2 == b.coopPlayer2 &&
           a.fpsOverlay == b.fpsOverlay && a.asyncShaders == b.asyncShaders &&
           a.hudScale == b.hudScale && a.texturePacks == b.texturePacks &&
           a.texturePackDir == b.texturePackDir && a.buttonPrompts == b.buttonPrompts &&
           a.antiAliasing == b.antiAliasing && a.anisotropicFiltering == b.anisotropicFiltering &&
           a.ambientOcclusion == b.ambientOcclusion && a.perPixelLighting == b.perPixelLighting &&
           a.lodDistance == b.lodDistance && a.drawDistance == b.drawDistance &&
           a.pictureFinish.glow == b.pictureFinish.glow &&
           a.pictureFinish.sharpening == b.pictureFinish.sharpening &&
           a.pictureFinish.brightness == b.pictureFinish.brightness &&
           a.pictureFinish.contrast == b.pictureFinish.contrast &&
           a.pictureFinish.saturation == b.pictureFinish.saturation &&
           a.multiplayer.mode == b.multiplayer.mode && a.multiplayer.host == b.multiplayer.host &&
           a.multiplayer.port == b.multiplayer.port && a.multiplayer.wfcServer == b.multiplayer.wfcServer &&
           a.multiplayer.wfcNandDir == b.multiplayer.wfcNandDir;
}

Config makeUnusual() {
    Config config;
    config.discPath = "C:\\My Games\\Story #1 ; copy.rvz";
    config.dataDir = " /games/\xE3\x83\xA9\xE3\x82\xB9\xE3\x83\x88 \"quoted\" ; # ";
    config.resScale = 3;
    config.fullscreen = true;
    config.controller = Controller::Nunchuk;
    config.volume = 42;
    config.mute = true;
    config.aspect = AspectMode::Ultrawide;
    config.vsync = false;
    config.frameRate = tns::config::FrameRate::Uncapped;
    config.coop = Coop::TopBottom;
    config.coopPlayer1 = CoopDevice::Gamepad2;
    config.coopPlayer2 = CoopDevice::Keyboard;
    config.recordingHeight = 1440;
    config.recordingQuality = RecordingQuality::High;
    config.checkForUpdates = true;
    config.windowWidth = 2560;
    config.windowHeight = 1080;
    config.fpsOverlay = OverlayCorner::BottomLeft;
    config.asyncShaders = false;
    config.hudScale = 75;
    config.texturePacks = true;
    config.texturePackDir = "D:\\Packs #2 ; \xE3\x83\xA9";
    config.buttonPrompts = ButtonPrompts::PlayStation;
    config.antiAliasing = AntiAliasing::Smaa;
    config.anisotropicFiltering = AnisotropicFiltering::X8;
    config.ambientOcclusion = AmbientOcclusion::Gtao;
    config.perPixelLighting = true;
    config.lodDistance = 2.25f;
    config.drawDistance = 1.1f;
    config.pictureFinish = {35, 40, 90, 110, 125};
    config.multiplayer = {MultiplayerMode::Wiimmfi, "story.example-2.org", 5000, "wfc.example.org",
                          "D:\\Dolphin #1 ; \xC3\xA9\\Wii"};
    return config;
}

// A new folder for the files of a test, which is deleted with it. Several builds may test at once.
class TempFolder {
public:
    TempFolder() {
        const auto time = std::chrono::steady_clock::now().time_since_epoch().count();
        mPath = stdfs::temp_directory_path() / ("tns_config_test_" + std::to_string(time));
        CHECK(stdfs::create_directory(mPath));
    }
    ~TempFolder() {
        std::error_code error;
        stdfs::remove_all(mPath, error);
        CHECK(!error);
    }
    TempFolder(const TempFolder&) = delete;
    TempFolder& operator=(const TempFolder&) = delete;

    // `name` and the result are UTF-8
    std::string getPath(const char* name) const { return (mPath / stdfs::u8path(name)).u8string(); }

private:
    stdfs::path mPath;
};

std::string readAll(const std::string& path) {
    std::ifstream file(stdfs::u8path(path), std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

void testDefaults() {
    const Config config;
    CHECK(config.discPath.empty());
    CHECK(config.dataDir.empty());
    CHECK(config.resScale == 1);
    CHECK(!config.fullscreen);
    CHECK(config.controller == Controller::Classic);
    CHECK(config.volume == 100);
    CHECK(!config.mute);
    CHECK(config.aspect == AspectMode::Vanilla);
    CHECK(config.vsync);
    CHECK(config.frameRate == tns::config::FrameRate::Vanilla);
    CHECK(config.recordingHeight == 1080);
    CHECK(config.recordingQuality == RecordingQuality::Normal);
    CHECK(!config.checkForUpdates); // nobody is asked without the player's consent
    CHECK(config.multiplayer.mode == MultiplayerMode::Off);
    CHECK(config.multiplayer.host.empty());
    CHECK(config.multiplayer.port == 45200);
    CHECK(config.multiplayer.wfcServer.empty() && config.multiplayer.wfcNandDir.empty());
    CHECK(config.windowWidth == 1280);
    CHECK(config.windowHeight == 720);
    CHECK(config.fpsOverlay == OverlayCorner::Off);
    CHECK(config.asyncShaders); // the only one that is not as on the Wii
    CHECK(config.hudScale == 100);
    CHECK(getHudScale() == 1.0f);
    CHECK(!config.texturePacks);
    CHECK(config.texturePackDir.empty());
    CHECK(config.buttonPrompts == ButtonPrompts::Original);
    CHECK(isEqual(get(), config)); // nobody has called set() yet
    CHECK(isVanilla());
    CHECK(!hasUnsavedChanges());
}

void testIniSyntax() {
    const Config all = readIni("\xEF\xBB\xBF; a comment\r\n"
                               "# another one\r\n"
                               "[paths]\r\n"
                               "  disc =  \"D:\\a b.rvz\"  ; behind the value\r\n"
                               "data_dir=/games/story\r\n"
                               "\r\n"
                               "[video]\r\n"
                               "RES_SCALE\t=\t2\t# twice\r\n"
                               "fullscreen = Yes\r\n"
                               "controller = NunChuk\r\n"
                               "volume = 50;\r\n" // no space before the ';', so not a comment
                               "mute = on", // no line break
                               1);
    CHECK(all.discPath == "D:\\a b.rvz");
    CHECK(all.dataDir == "/games/story");
    CHECK(all.resScale == 2);
    CHECK(all.fullscreen);
    CHECK(all.controller == Controller::Nunchuk);
    CHECK(all.volume == 100);
    CHECK(all.mute);

    // Quotes keep spaces; without them a path still may have the signs of comments
    CHECK(readIni("disc = \" a \"").discPath == " a ");
    CHECK(readIni("disc = \"a ; b\" ; c").discPath == "a ; b");
    CHECK(readIni("disc = \"a \" ; b\"").discPath == "a \" ; b");
    CHECK(readIni("disc = \"a \" #1.rvz\" # c").discPath == "a \" #1.rvz");
    CHECK(readIni("disc = \"").discPath == "\"");
    CHECK(readIni("disc = a #1 ; b.rvz").discPath == "a #1 ; b.rvz");
    CHECK(readIni("disc = \"a").discPath == "\"a");
    CHECK(readIni("disc = a=b.iso").discPath == "a=b.iso");
    CHECK(readIni("disc =").discPath.empty());
    CHECK(readIni("disc = \"\"").discPath.empty());
    CHECK(readIni("volume = \"70\"").volume == 70);

    // The last one counts
    CHECK(readIni("volume = 10\nvolume = 20").volume == 20);
    CHECK(isEqual(readIni(""), Config()));
    CHECK(isEqual(readIni("\n\n  \n[x]\n"), Config()));
}

void testIniErrors() {
    CHECK(isEqual(readIni("nonsense\n= 3\nunknown = 1\n", 3), Config()));

    Config config;
    Warnings warnings;
    applyIni(config, "volume = 30\n\nres_scale = big\nvolume = 4x\nmute = maybe\ncontroller = wheel\n"
                     "volume =\nfullscreen = 2\n", warnings);
    CHECK(warnings.size() == 6);
    CHECK(!warnings.empty() && warnings[0].compare(0, 7, "line 3 ") == 0);
    CHECK(config.volume == 30);
    config.volume = 100;
    CHECK(isEqual(config, Config()));
}

void testClamping() {
    CHECK(readIni("res_scale = 0").resScale == AUTO_RESOLUTION_SCALE);
    CHECK(readIni("res_scale = Auto").resScale == AUTO_RESOLUTION_SCALE);
    CHECK(readIni("res_scale = -3", 1).resScale == 1);
    CHECK(readIni("res_scale = 1").resScale == 1);
    CHECK(readIni("res_scale = 4").resScale == 4);
    CHECK(readIni("res_scale = 5", 1).resScale == 4);
    CHECK(readIni("res_scale = 99999999999999999999", 1).resScale == 4);
    CHECK(readIni("volume = -1", 1).volume == 0);
    CHECK(readIni("volume = 0").volume == 0);
    CHECK(readIni("volume = 101", 1).volume == 100);
    CHECK(readIni("window_width = 10", 1).windowWidth == MIN_WINDOW_SIZE);
    CHECK(readIni("window_height = 100000", 1).windowHeight == MAX_WINDOW_SIZE);
    CHECK(readIni("window_width = 1920").windowWidth == 1920);

    Config config;
    CHECK(applySetting(config, "volume", "200") == Applied::Clamped);
    CHECK(applySetting(config, "volume", "20") == Applied::Yes);
    CHECK(applySetting(config, "volume", "2.5") == Applied::BadValue);
    CHECK(applySetting(config, "loudness", "20") == Applied::UnknownKey);
    CHECK(config.volume == 20);
}

void testPictureSettings() {
    const Config all = readIni("aspect = Auto\nvsync = off\nwindow_width = 3440\nwindow_height = 1440\n"
                               "fps_overlay = top-right\n");
    CHECK(all.aspect == AspectMode::Auto);
    CHECK(!all.vsync);
    CHECK(all.windowWidth == 3440);
    CHECK(all.windowHeight == 1440);
    CHECK(all.fpsOverlay == OverlayCorner::TopRight);
    CHECK(readIni("aspect = vanilla").aspect == AspectMode::Vanilla);
    CHECK(readIni("aspect = ultrawide").aspect == AspectMode::Ultrawide);
    CHECK(readIni("aspect = standard").aspect == AspectMode::Standard);
    CHECK(readIni("aspect = round", 1).aspect == AspectMode::Vanilla);
    CHECK(readIni("fps_overlay = middle", 1).fpsOverlay == OverlayCorner::Off);

    Config config;
    Warnings warnings;
    applyCommandLine(config, parse("--aspect", "ultrawide", "--no-vsync", "--window-width=800", "--window-height",
                                   "600", "--fps-overlay=bottom-right", "--res-scale=auto"),
                     warnings);
    CHECK(warnings.empty());
    CHECK(config.aspect == AspectMode::Ultrawide);
    CHECK(!config.vsync);
    CHECK(config.windowWidth == 800);
    CHECK(config.windowHeight == 600);
    CHECK(config.fpsOverlay == OverlayCorner::BottomRight);
    CHECK(config.resScale == AUTO_RESOLUTION_SCALE);
    CHECK(!parse("--aspect", "round").error.empty());

    gVariables = {{"TNS_ASPECT", "auto"}, {"TNS_VSYNC", "0"}, {"TNS_FPS_OVERLAY", "top-left"}};
    config = load("", {}, lookUp, warnings);
    gVariables.clear();
    CHECK(config.aspect == AspectMode::Auto);
    CHECK(!config.vsync);
    CHECK(config.fpsOverlay == OverlayCorner::TopLeft);
}

void testPresentationSettings() {
    const Config all = readIni("async_shaders = no\nhud_scale = 80 ; smaller\ntexture_packs = on\n"
                               "texture_pack_dir = D:\\my #1 ; pack\nbutton_prompts = Xbox\n");
    CHECK(!all.asyncShaders);
    CHECK(all.hudScale == 80);
    CHECK(all.texturePacks);
    CHECK(all.texturePackDir == "D:\\my #1 ; pack");
    CHECK(all.buttonPrompts == ButtonPrompts::Xbox);
    CHECK(readIni("async_shaders = maybe", 1).asyncShaders);
    CHECK(!readIni("texture_packs = maybe", 1).texturePacks);

    constexpr struct {
        const char* name;
        ButtonPrompts value;
    } prompts[] = {
        {"original", ButtonPrompts::Original}, {"auto", ButtonPrompts::Automatic},
        {"automatic", ButtonPrompts::Automatic}, {"xbox", ButtonPrompts::Xbox},
        {"playstation", ButtonPrompts::PlayStation}, {"switch", ButtonPrompts::Switch},
        {"keyboard", ButtonPrompts::Keyboard},
    };
    for (const auto& prompt : prompts) {
        Config config;
        CHECK(applySetting(config, "button_prompts", prompt.name) == Applied::Yes);
        CHECK(config.buttonPrompts == prompt.value);
        CHECK(readIni(toIni(config)).buttonPrompts == prompt.value);
    }
    CHECK(readIni("button_prompts = wheel", 1).buttonPrompts == ButtonPrompts::Original);

    CHECK(readIni("hud_scale = 50").hudScale == 50);
    CHECK(readIni("hud_scale = 125").hudScale == 125);
    CHECK(readIni("hud_scale = 49", 1).hudScale == 50);
    CHECK(readIni("hud_scale = 126", 1).hudScale == 125);
    CHECK(readIni("hud_scale = big", 1).hudScale == 100);
    Config config;
    Warnings warnings;
    applyIni(config, "hud_scale = 900", warnings);
    CHECK(warnings.size() == 1 && warnings[0].find("using 125") != std::string::npos);
    warnings.clear();

    // The command line wins over the environment, and that over the file
    const TempFolder folder;
    const std::string path = folder.getPath("tns.ini");
    CHECK(saveIni(path, all));
    gVariables = {{"TNS_ASYNC_SHADERS", "1"}, {"TNS_HUD_SCALE", "60"}, {"TNS_TEXTURE_PACKS", "0"},
                  {"TNS_TEXTURE_PACK_DIR", "env"}, {"TNS_BUTTON_PROMPTS", "switch"}};
    config = load(path, {}, lookUp, warnings);
    CHECK(config.asyncShaders);
    CHECK(config.hudScale == 60);
    CHECK(!config.texturePacks);
    CHECK(config.texturePackDir == "env");
    CHECK(config.buttonPrompts == ButtonPrompts::Switch);
    config = load(path, parse("--no-async-shaders", "--hud-scale", "110", "--texture-packs",
                              "--texture-pack-dir=cli", "--button-prompts", "keyboard"),
                  lookUp, warnings);
    CHECK(!config.asyncShaders);
    CHECK(config.hudScale == 110);
    CHECK(config.texturePacks);
    CHECK(config.texturePackDir == "cli");
    CHECK(config.buttonPrompts == ButtonPrompts::Keyboard);
    config = load(path, parse("--async-shaders", "--no-texture-packs"), lookUp, warnings);
    CHECK(config.asyncShaders);
    CHECK(!config.texturePacks);
    gVariables.clear();
    CHECK(isEqual(load(path, {}, lookUp, warnings), all));
    CHECK(warnings.empty());
    CHECK(!parse("--button-prompts", "wheel").error.empty());
    CHECK(!parse("--hud-scale", "big").error.empty());
    CHECK(!parse("--texture-pack-dir").error.empty());
    CHECK(parse("--hud-scale=300").error.empty()); // clamped, with a warning
}

void testGraphicsSettings() {
    // The defaults are the picture of the Wii version
    CHECK(Config().antiAliasing == AntiAliasing::Off);
    CHECK(Config().anisotropicFiltering == AnisotropicFiltering::Off);
    CHECK(Config().ambientOcclusion == AmbientOcclusion::Off);
    CHECK(!Config().perPixelLighting);
    CHECK(Config().lodDistance == 1.0f && Config().drawDistance == 1.0f);
    CHECK(Config().pictureFinish.isVanilla());

    CHECK(readIni("anti_aliasing = FXAA").antiAliasing == AntiAliasing::Fxaa);
    CHECK(readIni("anti_aliasing = smaa").antiAliasing == AntiAliasing::Smaa);
    CHECK(readIni("anti_aliasing = msaa", 1).antiAliasing == AntiAliasing::Off);
    for (const char* name : {"8x", "8X", "x8", "8"}) {
        Config config;
        CHECK(applySetting(config, "anisotropic_filtering", name) == Applied::Yes);
        CHECK(config.anisotropicFiltering == AnisotropicFiltering::X8);
    }
    CHECK(readIni("anisotropic_filtering = 16x").anisotropicFiltering == AnisotropicFiltering::X16);
    CHECK(readIni("anisotropic_filtering = 4x", 1).anisotropicFiltering == AnisotropicFiltering::Off);
    CHECK(readIni("ambient_occlusion = standard").ambientOcclusion == AmbientOcclusion::Standard);
    CHECK(readIni("ambient_occlusion = gtao").ambientOcclusion == AmbientOcclusion::Gtao);
    CHECK(readIni("ambient_occlusion = on", 1).ambientOcclusion == AmbientOcclusion::Off);
    CHECK(readIni("per_pixel_lighting = yes").perPixelLighting);

    // Factors
    const struct {
        const char* text;
        Applied applied;
        float value;
    } FACTORS[] = {
        {"1", Applied::Yes, 1.0f},       {"1.0", Applied::Yes, 1.0f},         {"2.5", Applied::Yes, 2.5f},
        {"3.", Applied::Yes, 3.0f},      {"1.333333", Applied::Yes, 1.33f},   {"4", Applied::Yes, 4.0f},
        {"0.5", Applied::Clamped, 1.0f}, {"0", Applied::Clamped, 1.0f},       {"-3", Applied::Clamped, 1.0f},
        {".5", Applied::Clamped, 1.0f},  {"99999999999999999999999", Applied::Clamped, 4.0f},
        {"4.01", Applied::Clamped, 4.0f}, {"", Applied::BadValue, 1.5f},      {".", Applied::BadValue, 1.5f},
        {"-", Applied::BadValue, 1.5f},  {"2x", Applied::BadValue, 1.5f},     {"1,5", Applied::BadValue, 1.5f},
        {"nan", Applied::BadValue, 1.5f}, {"inf", Applied::BadValue, 1.5f},   {"1.2.3", Applied::BadValue, 1.5f},
        {"1e1", Applied::BadValue, 1.5f},
    };
    for (const auto& factor : FACTORS) {
        Config config;
        config.drawDistance = 1.5f; // stays for a bad value
        CHECK(applySetting(config, "draw_distance", factor.text) == factor.applied);
        CHECK(config.drawDistance == factor.value);
    }
    CHECK(readIni("lod_distance = 100", 1).lodDistance == MAX_LOD_DISTANCE);
    for (const float value : {1.0f, 1.05f, 1.5f, 1.99f, 3.33f, 7.9f, 8.0f}) {
        Config config;
        config.lodDistance = value;
        CHECK(readIni(toIni(config)).lodDistance == value);
    }

    // Percentages
    const struct {
        const char* key;
        int PictureFinish::*member;
        int min, max, vanilla;
    } PERCENTAGES[] = {
        {"glow", &PictureFinish::glow, 0, 100, 0},
        {"sharpening", &PictureFinish::sharpening, 0, 100, 0},
        {"picture_brightness", &PictureFinish::brightness, 50, 150, 100},
        {"picture_contrast", &PictureFinish::contrast, 50, 150, 100},
        {"picture_saturation", &PictureFinish::saturation, 50, 150, 100},
    };
    for (const auto& setting : PERCENTAGES) {
        Config config;
        CHECK(config.pictureFinish.*setting.member == setting.vanilla);
        CHECK(applySetting(config, setting.key, "1000") == Applied::Clamped);
        CHECK(config.pictureFinish.*setting.member == setting.max);
        CHECK(!config.pictureFinish.isVanilla());
        CHECK(applySetting(config, setting.key, "-1000") == Applied::Clamped);
        CHECK(config.pictureFinish.*setting.member == setting.min);
        CHECK(applySetting(config, setting.key, "bright") == Applied::BadValue);
        CHECK(applySetting(config, setting.key, "60") == Applied::Yes);
        CHECK(config.pictureFinish.*setting.member == 60);
    }

    // The warnings say what replaced a number
    Config config;
    Warnings warnings;
    applyIni(config, "lod_distance = 50\nglow = 101\npicture_contrast = 1", warnings);
    CHECK(warnings.size() == 3);
    CHECK(warnings.size() == 3 && warnings[0].find("using 8.0") != std::string::npos &&
          warnings[1].find("using 100") != std::string::npos && warnings[2].find("using 50") != std::string::npos);

    gVariables = {{"TNS_ANTI_ALIASING", "fxaa"},       {"TNS_ANISOTROPIC_FILTERING", "16x"},
                  {"TNS_AMBIENT_OCCLUSION", "gtao"},   {"TNS_PER_PIXEL_LIGHTING", "1"},
                  {"TNS_LOD_DISTANCE", "3"},           {"TNS_DRAW_DISTANCE", "1.5"},
                  {"TNS_GLOW", "10"},                  {"TNS_SHARPENING", "20"},
                  {"TNS_PICTURE_BRIGHTNESS", "95"},    {"TNS_PICTURE_CONTRAST", "105"},
                  {"TNS_PICTURE_SATURATION", "115"}};
    warnings.clear();
    Config wanted;
    wanted.antiAliasing = AntiAliasing::Fxaa;
    wanted.anisotropicFiltering = AnisotropicFiltering::X16;
    wanted.ambientOcclusion = AmbientOcclusion::Gtao;
    wanted.perPixelLighting = true;
    wanted.lodDistance = 3.0f;
    wanted.drawDistance = 1.5f;
    wanted.pictureFinish = {10, 20, 95, 105, 115};
    CHECK(isEqual(load("", {}, lookUp, warnings), wanted));
    gVariables.clear();
    CHECK(isEqual(load("", parse("--anti-aliasing=fxaa", "--anisotropic-filtering=16x", "--ambient-occlusion=gtao",
                                 "--per-pixel-lighting", "--lod-distance=3", "--draw-distance=1.5", "--glow=10",
                                 "--sharpening=20", "--picture-brightness=95", "--picture-contrast=105",
                                 "--picture-saturation=115"),
                       lookUp, warnings),
                  wanted));
    CHECK(!load("", parse("--per-pixel-lighting", "--no-per-pixel-lighting"), lookUp, warnings).perPixelLighting);
    CHECK(warnings.empty());

    // What the game reads
    set(wanted);
    CHECK(getAntiAliasing() == AntiAliasing::Fxaa);
    CHECK(getAmbientOcclusion() == AmbientOcclusion::Gtao);
    CHECK(getPerPixelLighting());
    CHECK(getLodDistance() == 3.0f && getDrawDistance() == 1.5f);
    CHECK(getPictureFinish().glow == 10 && getPictureFinish().sharpening == 20 &&
          getPictureFinish().brightness == 95 && getPictureFinish().contrast == 105 &&
          getPictureFinish().saturation == 115);
    CHECK(!isVanilla());
    resetToVanilla();
    CHECK(isVanilla());
    CHECK(getAntiAliasing() == AntiAliasing::Off && getAmbientOcclusion() == AmbientOcclusion::Off);
    CHECK(!getPerPixelLighting() && getPictureFinish().isVanilla());
    CHECK(getLodDistance() == 1.0f && getDrawDistance() == 1.0f);

    CHECK(getDrawBufferScale(Config()) == 1);
    CHECK(getDrawBufferScale(wanted) > 1);
    Config split;
    split.coop = Coop::LeftRight;
    CHECK(getDrawBufferScale(split) == 2);
    split.coop = Coop::TopBottom;
    CHECK(getDrawBufferScale(split) == 2);
}

void testMultiplayerSettings() {
    CHECK(readIni("multiplayer_mode = lan").multiplayer.mode == MultiplayerMode::Lan);
    CHECK(readIni("multiplayer_mode = Direct").multiplayer.mode == MultiplayerMode::Direct);
    CHECK(readIni("multiplayer_mode = direct\nmultiplayer_mode = off").multiplayer.mode == MultiplayerMode::Off);
    CHECK(readIni("multiplayer_mode = wfc").multiplayer.mode == MultiplayerMode::Wfc);
    CHECK(readIni("multiplayer_mode = wiimmfi").multiplayer.mode == MultiplayerMode::Wiimmfi);
    CHECK(readIni("multiplayer_mode = online", 1).multiplayer.mode == MultiplayerMode::Off);
    CHECK(readIni("multiplayer_port = 1024").multiplayer.port == 1024);
    CHECK(readIni("multiplayer_port = 1023", 1).multiplayer.port == 1024);
    CHECK(readIni("multiplayer_port = -1", 1).multiplayer.port == 1024);
    CHECK(readIni("multiplayer_port = 65535").multiplayer.port == 65535);
    CHECK(readIni("multiplayer_port = 65536", 1).multiplayer.port == 65535);
    CHECK(readIni("multiplayer_port = many", 1).multiplayer.port == 45200);
    CHECK(readIni("multiplayer_host = 192.168.0.7 ; at home").multiplayer.host == "192.168.0.7");
    CHECK(readIni("multiplayer_host =").multiplayer.host.empty());

    Config config;
    config.multiplayer.host = "old";
    for (const std::string& host : {std::string("a b"), std::string("a\nmute = true"), std::string("http://a"),
                                    std::string("a:1"), std::string("\xC3\xA9"), std::string(254, 'a')}) {
        CHECK(applySetting(config, "multiplayer_host", host) == Applied::BadValue);
        CHECK(config.multiplayer.host == "old");
    }
    CHECK(applySetting(config, "multiplayer_host", std::string(253, 'a')) == Applied::Yes);

    config.multiplayer.wfcServer = "old";
    for (const char* server : {"a b", "http://a", "a:80", "a/b", "a\r", "\n", "a\nmute = true", "\xC3\xA9"}) {
        CHECK(applySetting(config, "wfc_server", server) == Applied::BadValue);
        CHECK(config.multiplayer.wfcServer == "old");
    }
    gVariables = {{"TNS_MULTIPLAYER_MODE", "wfc"}, {"TNS_WFC_SERVER", "10.0.0.2"}, {"TNS_WFC_NAND_DIR", "/a b/Wii"}};
    {
        Warnings warnings;
        config = load("", {}, lookUp, warnings);
        CHECK(config.multiplayer.mode == MultiplayerMode::Wfc && config.multiplayer.wfcServer == "10.0.0.2");
        CHECK(config.multiplayer.wfcNandDir == "/a b/Wii");
        config = load("", parse("--mp-mode=wiimmfi", "--wfc-server", "example.org", "--wfc-nand-dir=x"), lookUp, warnings);
        CHECK(config.multiplayer.mode == MultiplayerMode::Wiimmfi && config.multiplayer.wfcServer == "example.org");
        CHECK(config.multiplayer.wfcNandDir == "x");
        CHECK(warnings.empty());
    }

    // The command line wins over the environment
    gVariables = {{"TNS_MULTIPLAYER_MODE", "lan"}, {"TNS_MULTIPLAYER_HOST", "env"}, {"TNS_MULTIPLAYER_PORT", "2000"}};
    Warnings warnings;
    config = load("", parse("--mp-mode", "direct", "--mp-port=3000"), lookUp, warnings);
    CHECK(config.multiplayer.mode == MultiplayerMode::Direct && config.multiplayer.host == "env");
    CHECK(config.multiplayer.port == 3000);
    config = load("", parse("--mp-host", "127.0.0.1"), lookUp, warnings);
    CHECK(config.multiplayer.mode == MultiplayerMode::Lan && config.multiplayer.host == "127.0.0.1");
    CHECK(config.multiplayer.port == 2000);
    CHECK(warnings.empty());
    CHECK(!parse("--mp-mode", "online").error.empty());
    CHECK(!parse("--mp-host", "a b").error.empty());
    gVariables.clear();

    set(config);
    CHECK(getMultiplayer().mode == MultiplayerMode::Lan && getMultiplayer().port == 2000);
    set(Config());
    CHECK(getMultiplayer().mode == MultiplayerMode::Off);
}

void testCoopSettings() {
    CHECK(Config().coop == Coop::Off);
    CHECK(readIni("coop = left_right").coop == Coop::LeftRight);
    CHECK(readIni("coop = Horizontal").coop == Coop::LeftRight);
    CHECK(readIni("coop = top_bottom").coop == Coop::TopBottom);
    CHECK(readIni("coop = vertical").coop == Coop::TopBottom);
    CHECK(readIni("coop = vertical\ncoop = off").coop == Coop::Off);
    CHECK(readIni("coop = 3", 1).coop == Coop::Off);
    CHECK(readIni("coop_player1 = gamepad2").coopPlayer1 == CoopDevice::Gamepad2);
    CHECK(readIni("coop_player2 = keyboard").coopPlayer2 == CoopDevice::Keyboard);
    CHECK(readIni("coop_player2 = gamepad3", 1).coopPlayer2 == CoopDevice::Auto);

    Config wanted;
    wanted.coop = Coop::TopBottom;
    wanted.coopPlayer1 = CoopDevice::Gamepad1;
    wanted.coopPlayer2 = CoopDevice::Gamepad2;
    CHECK(isEqual(readIni(toIni(wanted)), wanted));

    // The command line wins over the environment
    Warnings warnings;
    gVariables = {{"TNS_COOP", "top_bottom"}, {"TNS_COOP_PLAYER1", "gamepad1"}, {"TNS_COOP_PLAYER2", "gamepad2"}};
    CHECK(isEqual(load("", {}, lookUp, warnings), wanted));
    wanted.coop = Coop::LeftRight;
    wanted.coopPlayer2 = CoopDevice::Keyboard;
    CHECK(isEqual(load("", parse("--coop", "left_right", "--coop-player2=keyboard"), lookUp, warnings), wanted));
    gVariables.clear();
    CHECK(warnings.empty());
    CHECK(!parse("--coop", "three").error.empty());

    set(wanted);
    CHECK(getCoop() == Coop::LeftRight);
    CHECK(getSplit() == Coop::Off); // not before the second player joins
    set(Config());
    CHECK(getCoop() == Coop::Off);
}

void testCommandLine() {
    const CommandLine all =
        parse("--disc", "a b.rvz", "--data-dir=files", "--res-scale", "2", "--fullscreen",
              "--controller=nunchuk", "--volume", "30", "--mute", "--config", "my.ini");
    CHECK(all.error.empty());
    CHECK(all.warnings.empty());
    CHECK(!all.help);
    CHECK(all.configPath == "my.ini");

    Config config;
    Warnings warnings;
    applyCommandLine(config, all, warnings);
    CHECK(warnings.empty());
    CHECK(config.discPath == "a b.rvz");
    CHECK(config.dataDir == "files");
    CHECK(config.resScale == 2);
    CHECK(config.fullscreen);
    CHECK(config.controller == Controller::Nunchuk);
    CHECK(config.volume == 30);
    CHECK(config.mute);

    applyCommandLine(config, parse("--windowed", "--volume=500"), warnings);
    CHECK(!config.fullscreen);
    CHECK(config.volume == 100);
    CHECK(warnings.size() == 1);

    CHECK(parse().error.empty());
    CHECK(parse("--help").help);
    CHECK(parse("-h").help);
    CHECK(!all.version);
    CHECK(parse("--version").version);
    CHECK(parse("--version").error.empty());

    applyCommandLine(config, parse("--check-for-updates"), warnings);
    CHECK(config.checkForUpdates);
    applyCommandLine(config, parse("--no-check-for-updates"), warnings);
    CHECK(!config.checkForUpdates);
    gVariables = {{"TNS_CHECK_FOR_UPDATES", "1"}};
    applyEnvironment(config, lookUp, warnings);
    CHECK(config.checkForUpdates);
    gVariables.clear();
    CHECK(parse("--disc=--odd.rvz").error.empty());
    CHECK(!parse("--disc").error.empty());
    CHECK(!parse("--disc=").error.empty());
    CHECK(!parse("--disc", "--mute").error.empty());
    CHECK(!parse("--config").error.empty());
    CHECK(!parse("--res-scale", "big").error.empty());
    CHECK(!parse("--controller", "wheel").error.empty());
    CHECK(!parse("--discs", "a").error.empty());
    CHECK(!parse("--mute=1").error.empty());

    // From the system, not from the user
    const CommandLine other = parse("-psn_0_1234", "--mute");
    CHECK(other.error.empty());
    CHECK(other.warnings.size() == 1);
    CHECK(other.settings.size() == 1);

    for (const char* option : {"--disc", "--data-dir", "--config", "--res-scale", "--fullscreen",
                               "--windowed", "--controller", "--volume", "--mute", "--aspect", "--vsync",
                               "--no-vsync", "--window-width", "--window-height", "--fps-overlay",
                               "--async-shaders", "--no-async-shaders", "--hud-scale",
                               "--texture-packs", "--no-texture-packs", "--texture-pack-dir",
                               "--button-prompts", "--graphics-preset", "--anti-aliasing",
                               "--anisotropic-filtering", "--ambient-occlusion", "--per-pixel-lighting",
                               "--no-per-pixel-lighting", "--lod-distance", "--draw-distance", "--glow",
                               "--sharpening", "--picture-brightness", "--picture-contrast",
                               "--picture-saturation", "--check-for-updates", "--no-check-for-updates",
                               "--mp-mode", "--mp-host", "--mp-port", "--coop", "--coop-player1", "--coop-player2",
                               "--version", "--help",
                               "-h"}) {
        CHECK(std::strstr(getHelpText(), option) != nullptr);
    }
}

void testPrecedence() {
    const TempFolder folder;
    const std::string path = folder.getPath("tns.ini");
    Config file;
    file.discPath = "file.rvz";
    file.resScale = 2;
    file.volume = 10;
    file.controller = Controller::Nunchuk;
    CHECK(saveIni(path, file));

    Warnings warnings;
    gVariables.clear();
    CHECK(isEqual(load(path, {}, lookUp, warnings), file));

    // The environment wins over the file, and the command line over both
    gVariables = {{"TNS_RES_SCALE", "3"}, {"TNS_VOLUME", "20"}, {"TNS_FULLSCREEN", "1"}};
    Config config = load(path, parse("--volume", "30"), lookUp, warnings);
    CHECK(config.controller == Controller::Nunchuk);
    CHECK(config.resScale == 3);
    CHECK(config.fullscreen);
    CHECK(config.volume == 30);
    CHECK(!load(path, parse("--windowed"), lookUp, warnings).fullscreen);
    CHECK(warnings.empty());

    // A bad value leaves the one below. An empty variable is as good as none.
    gVariables = {{"TNS_RES_SCALE", "big"}, {"TNS_VOLUME", ""}, {"TNS_CONTROLLER", "classic"}};
    config = load(path, {}, lookUp, warnings);
    CHECK(config.resScale == 2);
    CHECK(config.volume == 10);
    CHECK(config.controller == Controller::Classic);
    CHECK(warnings.size() == 1);
    warnings.clear();

    // A disc image wins over a directory, but not one that comes from further below
    gVariables = {{"TNS_DATA_DIR", "env"}};
    config = load(path, {}, lookUp, warnings);
    CHECK(config.discPath.empty());
    CHECK(config.dataDir == "env");
    config = load(path, parse("--disc", "cli.rvz"), lookUp, warnings);
    CHECK(config.discPath == "cli.rvz");
    CHECK(config.dataDir == "env");
    gVariables = {{"TNS_DISC_IMAGE", "env.rvz"}, {"TNS_DATA_DIR", "env"}};
    config = load(path, {}, lookUp, warnings);
    CHECK(config.discPath == "env.rvz");
    CHECK(config.dataDir == "env");
    config = load(path, parse("--data-dir", "cli"), lookUp, warnings);
    CHECK(config.discPath.empty());
    CHECK(config.dataDir == "cli");
    CHECK(warnings.empty());

    gVariables.clear();
}

void testFile() {
    CHECK(isEqual(readIni(toIni(Config())), Config()));
    const Config unusual = makeUnusual();
    CHECK(isEqual(readIni(toIni(unusual)), unusual));

    // Created with the defaults, then left alone. The folder is created too, and has a name that no
    // code page of Windows covers.
    const TempFolder folder;
    const std::string path =
        folder.getPath("\xE3\x83\xA9\xE3\x82\xB9\xE3\x83\x88 \xC3\xA9\xD0\x96/\xE2\x98\x85.ini");
    gVariables = {{"TNS_VOLUME", "20"}};
    Warnings warnings;
    CHECK(load(path, parse("--mute"), lookUp, warnings).volume == 20);
    CHECK(readAll(path) == toIni(Config()));
    CHECK(saveIni(path, unusual));
    gVariables.clear();
    CHECK(isEqual(load(path, {}, lookUp, warnings), unusual));
    CHECK(readAll(path) == toIni(unusual));
    CHECK(warnings.empty());
    CHECK(stdfs::is_regular_file(stdfs::u8path(path)));

    // No file at all, and a path that cannot be a file
    CHECK(isEqual(load("", {}, lookUp, warnings), Config()));
    CHECK(warnings.empty());
    CHECK(isEqual(load(".", {}, lookUp, warnings), Config()));
    CHECK(warnings.size() == 1);
}

void testList() {
    const Config unusual = makeUnusual();
    Config copy;
    const auto settings = listSettings(unusual);
    CHECK(settings.size() == 41);
    for (const auto& [key, value] : settings) {
        CHECK(applySetting(copy, key, value) == Applied::Yes);
    }
    CHECK(isEqual(copy, unusual));
}

// A line break in a path would add settings to the file.
void testLineBreaks() {
    for (const char* key : {"disc", "data_dir", "texture_pack_dir", "wfc_nand_dir"}) {
        Config config;
        for (const char* value : {"a\nvolume = 3", "a\r\nmute = true", "a\r", "\n"}) {
            CHECK(applySetting(config, key, value) == Applied::BadValue);
        }
        CHECK(isEqual(config, Config()));
        CHECK(applySetting(config, key, "C:\\new games\\r.rvz") == Applied::Yes);
    }
    CHECK(!parse("--texture-pack-dir=a\nmute = true").error.empty());

    gVariables = {{"TNS_TEXTURE_PACK_DIR", "a\nmute = true"}};
    Warnings warnings;
    CHECK(load("", {}, lookUp, warnings).texturePackDir.empty());
    CHECK(warnings.size() == 1);
    gVariables.clear();

    CHECK(!change("texture_pack_dir", "a\nmute = true"));
    CHECK(get().texturePackDir.empty());
}

// What the settings window does. Leaves the defaults behind, for the other tests.
void testChanges() {
    const TempFolder folder;
    const std::string path = folder.getPath("tns.ini");
    Config file;
    file.discPath = "file.rvz";
    file.volume = 10;
    CHECK(saveIni(path, file));
    Warnings warnings;
    const auto reload = [&] { return load(path, {}, lookUp, warnings); };

    // This run has other values from the command line and the environment
    gVariables = {{"TNS_RES_SCALE", "3"}};
    set(load(path, parse("--volume=70", "--mute", "--disc=cli.rvz"), lookUp, warnings));
    gVariables.clear();
    setFile(path, reload());
    CHECK(getFilePath() == path);
    CHECK(!hasUnsavedChanges());
    CHECK(!isVanilla());
    CHECK(get().volume == 70);

    // A change applies at once, and only it gets into the file
    CHECK(change("aspect", "auto"));
    CHECK(get().aspect == AspectMode::Auto);
    CHECK(hasUnsavedChanges());
    CHECK(save());
    CHECK(!hasUnsavedChanges());
    Config expected = file;
    expected.aspect = AspectMode::Auto;
    CHECK(isEqual(reload(), expected));
    CHECK(get().volume == 70);
    CHECK(get().resScale == 3);

    CHECK(!change("aspect", "round"));
    CHECK(!change("loudness", "3"));
    CHECK(!change("disc", "other.rvz")); // too late for these
    CHECK(!change("data_dir", "other"));
    CHECK(get().discPath == "cli.rvz");
    CHECK(!hasUnsavedChanges());

    // These may change at any time, the folder of the textures too
    CHECK(change("texture_pack_dir", "packs"));
    CHECK(get().texturePackDir == "packs");
    CHECK(change("async_shaders", "false"));
    CHECK(change("hud_scale", "75"));
    CHECK(getHudScale() == 0.75f);
    CHECK(change("hud_scale", "500")); // clamped
    CHECK(getHudScale() == 1.25f);
    CHECK(!change("hud_scale", "big"));
    CHECK(getHudScale() == 1.25f);
    CHECK(change("button_prompts", "auto"));
    CHECK(change("check_for_updates", "true"));
    CHECK(get().checkForUpdates);

    // Resetting keeps where the game is
    resetToVanilla();
    CHECK(isVanilla());
    CHECK(get().discPath == "cli.rvz");
    CHECK(get().volume == 100);
    CHECK(get().aspect == AspectMode::Vanilla);
    CHECK(get().asyncShaders);
    CHECK(!get().checkForUpdates);
    CHECK(getHudScale() == 1.0f);
    CHECK(get().buttonPrompts == ButtonPrompts::Original);
    CHECK(get().texturePackDir == "packs");
    CHECK(save());
    expected = Config();
    expected.discPath = "file.rvz";
    expected.texturePackDir = "packs";
    CHECK(isEqual(reload(), expected));
    CHECK(warnings.empty());

    // Without a file the changes only last for this run
    setFile("", Config());
    CHECK(change("volume", "50"));
    CHECK(get().volume == 50);

    setFile("", Config());
    set(Config());
    CHECK(isVanilla());
}

void testViewExtent() {
    const auto isNear = [](float a, float b) { return std::abs(a - b) < 0.001f; };
    const auto isVanillaExtent = [] {
        const ViewExtent extent = getViewExtent();
        return extent.x == 1.0f && extent.y == 1.0f; // exactly
    };
    Config config;

    setRuntimeAspect(32.0f / 9.0f);
    CHECK(isVanillaExtent());
    config.aspect = AspectMode::Standard;
    set(config);
    CHECK(isVanillaExtent());

    config.aspect = AspectMode::Auto;
    set(config);
    CHECK(isNear(getViewExtent().x, 2.0f) && getViewExtent().y == 1.0f);
    setRuntimeAspect(4.0f / 3.0f);
    CHECK(getViewExtent().x == 1.0f && isNear(getViewExtent().y, 4.0f / 3.0f));
    setRuntimeAspect(1366.0f / 768.0f);
    CHECK(isVanillaExtent());

    config.aspect = AspectMode::Ultrawide;
    set(config);
    CHECK(isNear(getViewExtent().x, (21.0f / 9.0f) / (16.0f / 9.0f)) && getViewExtent().y == 1.0f);

    setRuntimeAspect(16.0f / 9.0f);
    set(Config());
}

void testAutoResolution() {
    for (int scale = 1; scale <= MAX_RES_SCALE; scale++) {
        CHECK(getResolutionScale(scale, 1280, 720) == scale);
    }
    CHECK(getResolutionScale(AUTO_RESOLUTION_SCALE, 640, 360) == 4);
    CHECK(getResolutionScale(AUTO_RESOLUTION_SCALE, 1280, 720) == 3);
    CHECK(getResolutionScale(AUTO_RESOLUTION_SCALE, 1920, 1080) == 2);
    CHECK(getResolutionScale(AUTO_RESOLUTION_SCALE, 2560, 1440) == 1);
    CHECK(getResolutionScale(AUTO_RESOLUTION_SCALE, 3840, 2160) == 1);
    CHECK(getResolutionScale(AUTO_RESOLUTION_SCALE, 7680, 4320) == 1);
    CHECK(getResolutionScale(AUTO_RESOLUTION_SCALE, 0, 0) == 1); // minimized
}

} // namespace

void tns_tests::testConfig() {
    testDefaults();
    testIniSyntax();
    testIniErrors();
    testClamping();
    testPictureSettings();
    testPresentationSettings();
    testGraphicsSettings();
    testMultiplayerSettings();
    testCoopSettings();
    testCommandLine();
    testPrecedence();
    testFile();
    testList();
    testLineBreaks();
    testChanges();
    testViewExtent();
    testAutoResolution();
}
