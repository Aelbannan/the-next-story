// The settings (tns/config.hpp): the INI file, the environment, the command line and what wins.

#include "test.hpp"

#include <tns/config.hpp>

#include <chrono>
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
           a.mute == b.mute;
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
    CHECK(isEqual(get(), config)); // the tests never call set()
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
    CHECK(readIni("res_scale = 0", 1).resScale == 1);
    CHECK(readIni("res_scale = -3", 1).resScale == 1);
    CHECK(readIni("res_scale = 1").resScale == 1);
    CHECK(readIni("res_scale = 4").resScale == 4);
    CHECK(readIni("res_scale = 5", 1).resScale == 4);
    CHECK(readIni("res_scale = 99999999999999999999", 1).resScale == 4);
    CHECK(readIni("volume = -1", 1).volume == 0);
    CHECK(readIni("volume = 0").volume == 0);
    CHECK(readIni("volume = 101", 1).volume == 100);

    Config config;
    CHECK(applySetting(config, "volume", "200") == Applied::Clamped);
    CHECK(applySetting(config, "volume", "20") == Applied::Yes);
    CHECK(applySetting(config, "volume", "2.5") == Applied::BadValue);
    CHECK(applySetting(config, "loudness", "20") == Applied::UnknownKey);
    CHECK(config.volume == 20);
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
                               "--windowed", "--controller", "--volume", "--mute", "--help", "-h"}) {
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

} // namespace

void tns_tests::testConfig() {
    testDefaults();
    testIniSyntax();
    testIniErrors();
    testClamping();
    testCommandLine();
    testPrecedence();
    testFile();
}
