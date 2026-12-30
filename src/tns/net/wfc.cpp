// See tns/wfc.h.

// First, as the SDK headers include it (and with it C++ headers) inside extern "C".
#include <types.h>

#include "host_socket.hpp"
#include "secure_random.hpp"
#include "udp_socket.hpp"

#include "../fs/host_files.hpp"

#include <tns/config.hpp>
#include <tns/endian.hpp>
#include <tns/wfc.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace tns {
namespace wfc {
namespace {

constexpr const char* NINTENDO_DOMAIN = "nintendowifi.net";
constexpr const char* WIIMMFI_DOMAIN = "wiimmfi.de";
constexpr const char* IDENTITY_FILE = "/shared2/tns_wfc_identity.txt";
constexpr size_t MAX_FILE_SIZE = 0x10000;

struct State {
    std::mutex mutex; // for all but the atomic
    std::atomic<bool> isActive{false};
    uint32_t generation = 0; // counts every start and stop
    std::string server;
    uint32_t serverIp = 0;
    // The server has names of its own for each of Nintendo's: naswii.<server>, gpcm.gs.<server>, ...
    bool hasSubdomains = false;
    Identity identity;
    std::string error;
};

// Never destroyed: threads of the game may still run when the process ends
State& getState() {
    static State* const state = new State;
    return *state;
}

using Lock = std::lock_guard<std::mutex>;

void setError(const std::string& text) {
    State& state = getState();
    const Lock lock(state.mutex);
    if (state.error != text) {
        state.error = text;
        if (!text.empty()) {
            std::fprintf(stderr, "wfc: %s\n", text.c_str());
        }
    }
}

bool readFile(const std::string& path, std::string& data) {
    const FilePtr file = openHostFile(HostString(path.data(), path.size()), "rb");
    if (file == nullptr) {
        return false;
    }
    data.clear();
    char buffer[4096];
    size_t count;
    while ((count = std::fread(buffer, 1, sizeof(buffer), file.get())) > 0) {
        data.append(buffer, count);
        if (data.size() > MAX_FILE_SIZE) {
            return false;
        }
    }
    return std::ferror(file.get()) == 0;
}

char toLower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

std::string trim(const std::string& text) {
    const size_t begin = text.find_first_not_of(" \t\r\n");
    return begin == std::string::npos ? "" : text.substr(begin, text.find_last_not_of(" \t\r\n") - begin + 1);
}

// Value of a line "key=value", also with spaces around the '='. A section is "[section]", or empty for any.
std::string findValue(const std::string& text, const std::string& section, const std::string& key) {
    std::string current;
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size());
        const std::string line = trim(text.substr(at, end - at));
        at = end + 1;
        const size_t equals = line.find('=');
        if (!line.empty() && line[0] == '[') {
            current = line;
        } else if (equals != std::string::npos && (section.empty() || current == section) &&
                   trim(line.substr(0, equals)) == key) {
            return trim(line.substr(equals + 1));
        }
    }
    return "";
}

bool parseMac(const std::string& text, u8 (&mac)[6]) {
    u8 bytes[6] = {};
    int digits = 0;
    for (const char character : text) {
        const char c = toLower(character);
        if (c == ':' || c == '-') {
            continue;
        }
        const int value = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (value < 0 || digits == 12) {
            return false;
        }
        bytes[digits / 2] = static_cast<u8>(bytes[digits / 2] << 4 | value);
        digits++;
    }
    // All zeros or the address for everybody are not those of a console
    static const u8 NONE[6] = {};
    if (digits != 12 || (bytes[0] & 1) != 0 || std::memcmp(bytes, NONE, sizeof(NONE)) == 0) {
        return false;
    }
    std::memcpy(mac, bytes, sizeof(mac));
    return true;
}

bool parseNumber(const std::string& text, u64& number) {
    if (text.empty() || text.size() > 19 || text.find_first_not_of("0123456789") != std::string::npos) {
        return false;
    }
    number = 0;
    for (const char c : text) {
        number = number * 10 + static_cast<u64>(c - '0');
    }
    return true;
}

bool parseSerial(const std::string& code, const std::string& number, Identity& identity) {
    u64 serial;
    if (code.empty() || code.size() > 3 || code.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") != std::string::npos ||
        !parseNumber(number, serial) || serial > 999999999) {
        return false;
    }
    identity.productCode = code;
    identity.serial = static_cast<u32>(serial);
    identity.hasSerial = true;
    return true;
}

// The inverse of NWC24iCheckUserIdCRC (src/revoex/NWC24UserId.c), as documented for the console: a code from the number
// of the chip, with a checksum, and then mixed.
u64 makeFriendCode(u32 chip, u32 model, u32 area) {
    static const u8 TABLE[16] = {4, 11, 7, 9, 15, 1, 13, 3, 12, 2, 6, 14, 8, 0, 10, 5};
    static const u8 PLACES[8] = {1, 5, 0, 4, 2, 3, 6, 7};
    const u64 plain = static_cast<u64>(area & 7) << 50 | static_cast<u64>(model & 7) << 47 | static_cast<u64>(chip) << 15;
    u64 rest = plain;
    for (int i = 0; i <= 42; i++) {
        if ((rest >> (52 - i) & 1) != 0) {
            rest ^= 0x635ull << (42 - i);
        }
    }
    u64 code = (plain | (rest & 0xFFFFFFFF)) ^ 0x0000B3B3B3B3B3B3ull;
    code = code >> 10 | (code & 0x3FF) << 43;
    const auto getByte = [](u64 value, int index) { return static_cast<u8>(value >> (index * 8)); };
    const auto setByte = [](u64 value, int index, u8 byte) {
        return (value & ~(0xFFull << (index * 8))) | static_cast<u64>(byte) << (index * 8);
    };
    for (int i = 0; i < 6; i++) {
        const u8 byte = getByte(code, i);
        code = setByte(code, i, static_cast<u8>(TABLE[byte >> 4] << 4 | TABLE[byte & 15]));
    }
    const u64 unmixed = code;
    for (int i = 0; i < 6; i++) {
        code = setByte(code, PLACES[i], getByte(unmixed, i));
    }
    code &= 0x001FFFFFFFFFFFFFull;
    code = code << 1 | (code >> 52 & 1);
    return (code ^ 0x00005E5E5E5E5E5Eull) & 0x001FFFFFFFFFFFFFull;
}

// The identity lies beside the saves, so that it stays the same as long as they do.
bool loadOwnIdentity(Identity& identity) {
    const HostString root = getRootDir("TNS_SAVE_DIR", "./saves/nand");
    const HostString path = root + IDENTITY_FILE;
    std::string text;
    if (readFile(std::string(path.data(), path.size()), text) && parseIdentity(text, identity)) {
        return true;
    }
    identity = makeIdentity(net::makeRandom(), net::makeRandom());
    text = writeIdentity(identity);
    createFolders(root + "/shared2");
    const FilePtr file = openHostFile(path, "wb");
    return file != nullptr && std::fwrite(text.data(), 1, text.size(), file.get()) == text.size() &&
           std::fflush(file.get()) == 0;
}

bool loadIdentity(const std::string& nandDir, Identity& identity) {
    if (nandDir.empty()) {
        if (!loadOwnIdentity(identity)) {
            std::fprintf(stderr, "wfc: the identity of this console cannot be saved, the next start makes another one\n");
        }
        return true;
    }
    if (!readNand(nandDir, identity)) {
        setError("wfc_nand_dir is not the folder \"Wii\" of Dolphin or another NAND.");
        return false;
    }
    Identity own;
    if (!identity.hasMac || identity.friendCode == 0) {
        loadOwnIdentity(own);
    }
    if (!identity.hasMac) {
        std::fprintf(stderr, "wfc: there is no MAC address for wfc_nand_dir, using one made at random\n");
        std::memcpy(identity.mac, own.mac, sizeof(identity.mac));
        identity.hasMac = true;
    }
    if (identity.friendCode == 0) {
        identity.friendCode = own.friendCode;
    }
    return true;
}

// Ends what runs, or what another thread is about to start. The number is that of a start that follows. With the lock on
// the state nothing can come between the number and the sockets.
uint32_t shutDown() {
    State& state = getState();
    const Lock lock(state.mutex);
    state.isActive = false;
    net::host_socket::stop();
    return ++state.generation;
}

// With a dot behind it, so that the system does not add the domain of the own network.
int resolveExactly(const std::string& name, uint32_t* ips, int max) {
    if (net::parseIp(name, ips[0])) {
        return 1;
    }
    const bool needsDot = name.find('.') != std::string::npos && name.back() != '.';
    return net::host_socket::resolve((needsDot ? name + "." : name).c_str(), ips, max);
}

} // namespace

std::string replaceDomain(const std::string& name, const std::string& domain) {
    const size_t size = std::strlen(NINTENDO_DOMAIN);
    if (name.size() < size) {
        return "";
    }
    const size_t begin = name.size() - size;
    for (size_t i = 0; i < size; i++) {
        if (toLower(name[begin + i]) != NINTENDO_DOMAIN[i]) {
            return "";
        }
    }
    if (begin > 0 && name[begin - 1] != '.') {
        return "";
    }
    return name.substr(0, begin) + domain;
}

int resolve(const char* name, uint32_t* ips, int max) {
    State& state = getState();
    if (!state.isActive || name == nullptr || max <= 0) {
        return 0;
    }
    std::string server;
    uint32_t serverIp;
    bool hasSubdomains;
    {
        const Lock lock(state.mutex);
        server = state.server;
        serverIp = state.serverIp;
        hasSubdomains = state.hasSubdomains;
    }
    const std::string own = replaceDomain(name, server);
    if (own.empty()) {
        return resolveExactly(name, ips, max);
    }
    if (hasSubdomains) {
        const int count = resolveExactly(own, ips, max);
        if (count > 0) {
            return count;
        }
    }
    ips[0] = serverIp;
    return 1;
}

uint32_t getLocalIp() {
    State& state = getState();
    uint32_t serverIp;
    {
        const Lock lock(state.mutex);
        serverIp = state.serverIp;
    }
    return state.isActive ? net::host_socket::getLocalIp(serverIp) : 0;
}

std::string getError() {
    State& state = getState();
    const Lock lock(state.mutex);
    return state.error;
}

// Layout of these files: wiibrew.org, and Common/SettingsHandler.cpp of Dolphin
bool readNand(const std::string& path, Identity& identity) {
    identity = Identity();
    bool isNand = false;
    std::string data;
    if (readFile(path + "/title/00000001/00000002/data/setting.txt", data) && data.size() == 0x100) {
        isNand = true;
        u32 key = 0x73B5DBFA;
        for (char& c : data) {
            c = static_cast<char>(c ^ static_cast<char>(key & 0xFF));
            key = key << 1 | key >> 31;
        }
        parseSerial(findValue(data, "", "CODE"), findValue(data, "", "SERNO"), identity);
    }
    if (readFile(path + "/shared2/wc24/nwc24msg.cfg", data) && data.size() >= 16 && data.compare(0, 4, "WcCf") == 0) {
        isNand = true;
        const u64 code = be_load<u64>(data.data() + 8);
        identity.friendCode = code <= 9999999999999999ull ? code : 0;
    }
    if (readFile(path + "/shared2/DWC_AUTHDATA", data) && data.size() == 32) {
        isNand = true;
        const u64 id = be_load<u64>(data.data());
        identity.userId = id < 0x80000000000ull ? id : 0; // of 43 bits
    }
    // The MAC address is not in the NAND of a console, but Dolphin has it in its settings
    if (readFile(path + "/../Config/Dolphin.ini", data)) {
        identity.hasMac = parseMac(findValue(data, "[General]", "WirelessMac"), identity.mac);
    }
    return isNand;
}

Identity makeIdentity(uint64_t random1, uint64_t random2) {
    Identity identity;
    // The first half stands for Nintendo, as with the address that Dolphin makes
    identity.mac[0] = 0x00;
    identity.mac[1] = 0x17;
    identity.mac[2] = 0xAB;
    identity.mac[3] = static_cast<u8>(random1);
    identity.mac[4] = static_cast<u8>(random1 >> 8);
    identity.mac[5] = static_cast<u8>(random1 >> 16);
    identity.hasMac = true;
    identity.productCode = "LU";
    identity.serial = static_cast<u32>((random1 >> 24) % 1000000000);
    identity.hasSerial = true;
    identity.friendCode = makeFriendCode(static_cast<u32>(random2), 1, 1);
    return identity;
}

std::string writeIdentity(const Identity& identity) {
    char text[512];
    std::snprintf(text, sizeof(text),
                  "# What servers for Nintendo WFC know this console by. The Next Story made it at random.\n"
                  "mac = %02x:%02x:%02x:%02x:%02x:%02x\n"
                  "product_code = %s\n"
                  "serial = %09u\n"
                  "friend_code = %016llu\n",
                  identity.mac[0], identity.mac[1], identity.mac[2], identity.mac[3], identity.mac[4], identity.mac[5],
                  identity.productCode.c_str(), static_cast<unsigned>(identity.serial),
                  static_cast<unsigned long long>(identity.friendCode));
    return text;
}

bool parseIdentity(const std::string& text, Identity& identity) {
    Identity result;
    result.hasMac = parseMac(findValue(text, "", "mac"), result.mac);
    if (!result.hasMac || !parseSerial(findValue(text, "", "product_code"), findValue(text, "", "serial"), result) ||
        !parseNumber(findValue(text, "", "friend_code"), result.friendCode) || result.friendCode == 0 ||
        result.friendCode > 9999999999999999ull) {
        return false;
    }
    identity = result;
    return true;
}

} // namespace wfc
} // namespace tns

using namespace tns;

extern "C" {

BOOL tnsWfcStart(void) {
    wfc::State& state = wfc::getState();
    const uint32_t generation = wfc::shutDown();
    const config::Multiplayer setting = config::getMultiplayer();
    if (setting.mode != config::MultiplayerMode::Wfc && setting.mode != config::MultiplayerMode::Wiimmfi) {
        return FALSE;
    }
    // "example.org." is a complete name, too, but the names of the subdomains and the Host header go without the dot
    std::string server = setting.wfcServer;
    server.erase(server.find_last_not_of('.') + 1);
    if (server.empty()) {
        if (setting.mode == config::MultiplayerMode::Wfc) {
            wfc::setError("wfc_server has to be the name or address of a server.");
            return FALSE;
        }
        server = wfc::WIIMMFI_DOMAIN;
    }
    wfc::setError("");
    wfc::Identity identity;
    if (!wfc::loadIdentity(setting.wfcNandDir, identity)) {
        return FALSE;
    }
    bool hasNetwork;
    {
        const wfc::Lock lock(state.mutex);
        if (state.generation != generation) {
            return FALSE; // stopped meanwhile
        }
        hasNetwork = net::host_socket::start();
    }
    if (!hasNetwork) {
        wfc::setError("There is no network.");
        return FALSE;
    }
    uint32_t ip = 0;
    bool hasSubdomains = false;
    if (!net::parseIp(server, ip)) {
        // A name without dots is a computer of the own network
        uint32_t found[1];
        if (server.find('.') != std::string::npos &&
            wfc::resolveExactly(wfc::replaceDomain("naswii.nintendowifi.net", server), found, 1) > 0) {
            hasSubdomains = true;
            ip = found[0];
        } else if (wfc::resolveExactly(server, found, 1) > 0) {
            ip = found[0];
        }
    }
    {
        const wfc::Lock lock(state.mutex);
        if (state.generation != generation) {
            return FALSE; // stopped while it looked for the server, and so are the sockets
        }
        if (ip != 0) {
            state.server = server;
            state.serverIp = ip;
            state.hasSubdomains = hasSubdomains;
            state.identity = identity;
            state.isActive = true;
            return TRUE;
        }
        net::host_socket::stop();
    }
    wfc::setError("The server " + server + " cannot be found.");
    return FALSE;
}

void tnsWfcStop(void) { wfc::shutDown(); }

BOOL tnsWfcIsActive(void) { return wfc::getState().isActive ? TRUE : FALSE; }

const char* tnsWfcGetUrl(const char* url, char* buffer, u32 size) {
    wfc::State& state = wfc::getState();
    if (!state.isActive || url == nullptr || buffer == nullptr || size == 0) {
        return url;
    }
    const std::string text = url;
    const size_t scheme = text.find("://");
    if (scheme == std::string::npos) {
        return url;
    }
    const size_t begin = scheme + 3;
    const size_t end = std::min(text.find_first_of(":/", begin), text.size());
    std::string name = text.substr(begin, end - begin);
    {
        const wfc::Lock lock(state.mutex);
        const std::string own = wfc::replaceDomain(name, state.server);
        if (own.empty()) {
            return url;
        }
        // A server with only one name sees that of Nintendo, as one that is asked through a DNS server does.
        if (state.hasSubdomains) {
            name = own;
        }
    }
    const std::string result = "http://" + name + text.substr(end);
    if (result.size() >= size) {
        return url;
    }
    std::memcpy(buffer, result.c_str(), result.size() + 1);
    return buffer;
}

void tnsWfcGetMacAddress(u8* address) {
    wfc::State& state = wfc::getState();
    const wfc::Lock lock(state.mutex);
    std::memcpy(address, state.identity.mac, sizeof(state.identity.mac));
}

u64 tnsWfcGetFriendCode(void) {
    wfc::State& state = wfc::getState();
    const wfc::Lock lock(state.mutex);
    return state.identity.friendCode;
}

u64 tnsWfcGetUserId(void) {
    wfc::State& state = wfc::getState();
    const wfc::Lock lock(state.mutex);
    return state.identity.userId;
}

BOOL tnsWfcGetSerial(char* productCode, u32 size, u32* serial) {
    wfc::State& state = wfc::getState();
    const wfc::Lock lock(state.mutex);
    if (productCode == nullptr || serial == nullptr || !state.isActive || !state.identity.hasSerial || size <= state.identity.productCode.size()) {
        return FALSE;
    }
    std::memcpy(productCode, state.identity.productCode.c_str(), state.identity.productCode.size() + 1);
    *serial = state.identity.serial;
    return TRUE;
}

void tnsWfcSetError(const char* text) { wfc::setError(text != nullptr ? text : ""); }

} // extern "C"
