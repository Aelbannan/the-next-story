// See test_rpc.hpp. This file sees neither Aurora's headers nor the game's.

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif

#include "test_rpc.hpp"

#include "../gfx_aurora/aurora_host.hpp"
#include "../gfx_aurora/input_aurora.hpp"
#include "../../../include/tns/config.hpp"
#include "../../../include/tns/net_status.hpp"
#include "../recording/recorder.hpp"
#include "../ui/tns_ui.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string_view>
#include <utility>
#include <vector>

namespace tns {
namespace test_rpc {
namespace {

// ---------------------------------------------------------------------------
// JSON
// ---------------------------------------------------------------------------

struct Json {
    enum class Type { Null, Bool, Number, String, Array, Object };

    Type type = Type::Null;
    bool boolean = false;
    double number = 0.0;
    std::string string;
    std::vector<Json> items;                            // of an array
    std::vector<std::pair<std::string, Json>> members; // of an object

    Json() = default;
    explicit Json(bool value) : type(Type::Bool), boolean(value) {}
    explicit Json(double value) : type(Type::Number), number(value) {}
    explicit Json(uint32_t value) : type(Type::Number), number(value) {}
    explicit Json(std::string value) : type(Type::String), string(std::move(value)) {}

    static Json array() { return ofType(Type::Array); }
    static Json object() { return ofType(Type::Object); }

    const Json* find(std::string_view name) const {
        for (const auto& member : members) {
            if (member.first == name) {
                return &member.second;
            }
        }
        return nullptr;
    }
    void add(const char* name, Json value) { members.emplace_back(name, std::move(value)); }

private:
    static Json ofType(Type type) {
        Json result;
        result.type = type;
        return result;
    }
};

class JsonParser {
public:
    explicit JsonParser(const std::string& text) : mPos(text.c_str()), mEnd(mPos + text.size()) {}

    bool parse(Json& out) {
        if (!parseValue(out, 0)) {
            return false;
        }
        skipSpace();
        return mPos == mEnd;
    }

private:
    static constexpr int kMaxDepth = 16;

    void skipSpace() {
        while (mPos != mEnd && (*mPos == ' ' || *mPos == '\t' || *mPos == '\r' || *mPos == '\n')) {
            mPos++;
        }
    }

    bool accept(char c) {
        skipSpace();
        if (mPos == mEnd || *mPos != c) {
            return false;
        }
        mPos++;
        return true;
    }

    bool acceptWord(std::string_view word) {
        if (static_cast<size_t>(mEnd - mPos) < word.size() ||
            std::memcmp(mPos, word.data(), word.size()) != 0) {
            return false;
        }
        mPos += word.size();
        return true;
    }

    bool parseValue(Json& out, int depth) {
        skipSpace();
        if (mPos == mEnd || depth > kMaxDepth) {
            return false;
        }
        switch (*mPos) {
        case '{':
            mPos++;
            out = Json::object();
            if (accept('}')) {
                return true;
            }
            do {
                std::pair<std::string, Json> member;
                skipSpace();
                if (!parseString(member.first) || !accept(':') ||
                    !parseValue(member.second, depth + 1)) {
                    return false;
                }
                out.members.push_back(std::move(member));
            } while (accept(','));
            return accept('}');
        case '[':
            mPos++;
            out = Json::array();
            if (accept(']')) {
                return true;
            }
            do {
                out.items.emplace_back();
                if (!parseValue(out.items.back(), depth + 1)) {
                    return false;
                }
            } while (accept(','));
            return accept(']');
        case '"':
            out = Json(std::string());
            return parseString(out.string);
        case 't':
            out = Json(true);
            return acceptWord("true");
        case 'f':
            out = Json(false);
            return acceptWord("false");
        case 'n':
            out = Json();
            return acceptWord("null");
        default:
            return parseNumber(out);
        }
    }

    bool parseNumber(Json& out) {
        // strtod also takes hexadecimal numbers, "inf" and "nan"
        const char* end = mPos;
        while (end != mEnd && *end != '\0' && std::strchr("+-.0123456789eE", *end) != nullptr) {
            end++;
        }
        const std::string text(mPos, end);
        char* parsed = nullptr;
        const double value = std::strtod(text.c_str(), &parsed);
        if (text.empty() || *parsed != '\0' || !std::isfinite(value)) {
            return false;
        }
        mPos = end;
        out = Json(value);
        return true;
    }

    bool parseHex(uint32_t& out) {
        out = 0;
        for (int i = 0; i < 4; i++, mPos++) {
            if (mPos == mEnd) {
                return false;
            }
            const char c = *mPos;
            uint32_t digit;
            if (c >= '0' && c <= '9') {
                digit = c - '0';
            } else if (c >= 'a' && c <= 'f') {
                digit = c - 'a' + 10;
            } else if (c >= 'A' && c <= 'F') {
                digit = c - 'A' + 10;
            } else {
                return false;
            }
            out = out << 4 | digit;
        }
        return true;
    }

    bool parseEscapedCharacter(std::string& out) {
        uint32_t code;
        if (!parseHex(code)) {
            return false;
        }
        if (code >= 0xD800 && code < 0xDC00) {
            uint32_t low;
            if (!acceptWord("\\u") || !parseHex(low) || low < 0xDC00 || low > 0xDFFF) {
                return false;
            }
            code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
        } else if (code == 0 || (code >= 0xDC00 && code <= 0xDFFF)) {
            return false; // no path or name has a 0
        }
        if (code < 0x80) {
            out += static_cast<char>(code);
        } else if (code < 0x800) {
            out += static_cast<char>(0xC0 | code >> 6);
            out += static_cast<char>(0x80 | (code & 0x3F));
        } else if (code < 0x10000) {
            out += static_cast<char>(0xE0 | code >> 12);
            out += static_cast<char>(0x80 | (code >> 6 & 0x3F));
            out += static_cast<char>(0x80 | (code & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | code >> 18);
            out += static_cast<char>(0x80 | (code >> 12 & 0x3F));
            out += static_cast<char>(0x80 | (code >> 6 & 0x3F));
            out += static_cast<char>(0x80 | (code & 0x3F));
        }
        return true;
    }

    bool parseString(std::string& out) {
        if (mPos == mEnd || *mPos != '"') {
            return false;
        }
        mPos++;
        while (mPos != mEnd) {
            const char c = *mPos++;
            if (c == '"') {
                return true;
            }
            if (static_cast<unsigned char>(c) < 0x20) {
                return false;
            }
            if (c != '\\') {
                out += c;
                continue;
            }
            if (mPos == mEnd) {
                return false;
            }
            switch (*mPos++) {
            case '"': out += '"'; break;
            case '\\': out += '\\'; break;
            case '/': out += '/'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'u':
                if (!parseEscapedCharacter(out)) {
                    return false;
                }
                break;
            default:
                return false;
            }
        }
        return false;
    }

    const char* mPos;
    const char* mEnd;
};

void writeString(std::string& out, const std::string& value) {
    out += '"';
    for (const char c : value) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (static_cast<unsigned char>(c) < 0x20) {
            char escaped[8];
            std::snprintf(escaped, sizeof(escaped), "\\u%04x", c);
            out += escaped;
        } else {
            out += c;
        }
    }
    out += '"';
}

void writeJson(std::string& out, const Json& value) {
    switch (value.type) {
    case Json::Type::Null:
        out += "null";
        break;
    case Json::Type::Bool:
        out += value.boolean ? "true" : "false";
        break;
    case Json::Type::Number: {
        if (!std::isfinite(value.number)) {
            out += "null"; // JSON has neither NaN nor infinity
            break;
        }
        char text[32];
        std::snprintf(text, sizeof(text), "%.15g", value.number);
        out += text;
        break;
    }
    case Json::Type::String:
        writeString(out, value.string);
        break;
    case Json::Type::Array:
        out += '[';
        for (size_t i = 0; i < value.items.size(); i++) {
            out += i != 0 ? ", " : "";
            writeJson(out, value.items[i]);
        }
        out += ']';
        break;
    case Json::Type::Object:
        out += '{';
        for (size_t i = 0; i < value.members.size(); i++) {
            out += i != 0 ? ", " : "";
            writeString(out, value.members[i].first);
            out += ": ";
            writeJson(out, value.members[i].second);
        }
        out += '}';
        break;
    }
}

// ---------------------------------------------------------------------------
// Sockets
// ---------------------------------------------------------------------------

#ifdef _WIN32
using Socket = SOCKET;
constexpr Socket kNoSocket = INVALID_SOCKET;

void closeSocket(Socket socket) { closesocket(socket); }
int pollSocket(WSAPOLLFD& entry, int milliseconds) { return WSAPoll(&entry, 1, milliseconds); }
using PollEntry = WSAPOLLFD;

bool setBlocking(Socket socket, bool blocking) {
    u_long nonBlocking = blocking ? 0 : 1;
    return ioctlsocket(socket, FIONBIO, &nonBlocking) == 0;
}

std::string getSocketError() { return "Winsock error " + std::to_string(WSAGetLastError()); }
bool wasInterrupted() { return false; }
#else
using Socket = int;
constexpr Socket kNoSocket = -1;

void closeSocket(Socket socket) { close(socket); }
int pollSocket(pollfd& entry, int milliseconds) { return poll(&entry, 1, milliseconds); }
using PollEntry = pollfd;

bool setBlocking(Socket socket, bool blocking) {
    const int flags = fcntl(socket, F_GETFL, 0);
    return flags >= 0 &&
           fcntl(socket, F_SETFL, blocking ? flags & ~O_NONBLOCK : flags | O_NONBLOCK) == 0;
}

std::string getSocketError() { return std::strerror(errno); }
bool wasInterrupted() { return errno == EINTR; }
#endif

template <typename T>
void setOption(Socket socket, int level, int name, const T& value) {
    setsockopt(socket, level, name, reinterpret_cast<const char*>(&value),
               static_cast<socklen_t>(sizeof(value)));
}

// More than any request needs
constexpr size_t kMaxRequest = 64 * 1024;

Socket s_listener = kNoSocket;
Socket s_client = kNoSocket;
std::string s_received;
// The client sends no more, but may still read, like `echo ... | nc`
bool s_receivedAll = false;

void acceptClient() {
    const Socket client = accept(s_listener, nullptr, nullptr);
    if (client == kNoSocket) {
        return;
    }
    // It may have the listener's mode
    setBlocking(client, true);
    setOption(client, IPPROTO_TCP, TCP_NODELAY, int{1});
#ifdef SO_NOSIGPIPE
    setOption(client, SOL_SOCKET, SO_NOSIGPIPE, int{1});
#endif
    // A client that does not read its replies must not stop the window for good
#ifdef _WIN32
    setOption(client, SOL_SOCKET, SO_SNDTIMEO, DWORD{5000});
#else
    setOption(client, SOL_SOCKET, SO_SNDTIMEO, timeval{5, 0});
#endif
    s_client = client;
    s_received.clear();
    s_receivedAll = false;
}

// Waits up to that long for more from the client. False if the connection failed.
bool receive(int milliseconds) {
    PollEntry entry = {};
    entry.fd = s_client;
    entry.events = POLLIN;
    const int ready = pollSocket(entry, milliseconds);
    if (ready <= 0) {
        return ready == 0 || wasInterrupted();
    }
    char data[4096];
    const auto size = recv(s_client, data, sizeof(data), 0);
    if (size < 0) {
        return wasInterrupted();
    }
    s_receivedAll = size == 0;
    s_received.append(data, static_cast<size_t>(size));
    return true;
}

bool sendAll(const std::string& text) {
#ifdef MSG_NOSIGNAL
    constexpr int flags = MSG_NOSIGNAL;
#else
    constexpr int flags = 0;
#endif
    for (size_t sent = 0; sent < text.size();) {
        const auto size = send(s_client, text.data() + sent, static_cast<int>(text.size() - sent), flags);
        if (size < 0 && wasInterrupted()) {
            continue;
        }
        if (size <= 0) {
            return false;
        }
        sent += static_cast<size_t>(size);
    }
    return true;
}

bool takeLine(std::string& line) {
    const size_t end = s_received.find('\n');
    if (end == std::string::npos) {
        if (!s_receivedAll || s_received.empty()) {
            return false;
        }
        line = std::move(s_received); // the last one may lack its newline
        s_received.clear();
        return true;
    }
    line = s_received.substr(0, end);
    s_received.erase(0, end + 1);
    return true;
}

// ---------------------------------------------------------------------------
// Commands
// ---------------------------------------------------------------------------

constexpr uint32_t kMaxFrames = 1000000;
constexpr uint32_t kDefaultWaitFrames = 3600;
constexpr uint32_t kDefaultScreenshotFrames = 600;
constexpr int kMaxChapter = 999999; // GameTask::SetChapterNo warns about more
constexpr int kMaxEvent = 99999;
constexpr double kMaxCoordinate = 100000.0;

enum class Activity { None, Step, WaitUntil, Screenshot, Command, RecordStop };
enum class CaptureStep { Wanted, Started, Failed };

Host s_hostCalls = {}; // Winsock has a macro s_host
Game s_game = {}; // empty until the game has started
uint32_t s_frame = 0;
uint32_t s_copyCount = 0;

// The command that needs frames to pass
Activity s_activity = Activity::None;
uint32_t s_startFrame = 0;
uint32_t s_frames = 0; // of a step, or the most that the command may take
Json s_id;
bool s_hasId = false;
Json s_until;
std::string s_path;
CaptureStep s_capture = CaptureStep::Wanted;

// Of the client. It ends with the connection.
bool s_isRecording = false;

// How long the GPU may take for the last pictures of a video
constexpr uint32_t kMaxDrainFrames = 120;

bool s_quit = false;

constexpr const char* kNotStarted = "the game has not started";

Json getState() {
    uint32_t width = 0, height = 0;
    s_hostCalls.getWindowSize(width, height);
    Json window = Json::array();
    window.items = {Json(width), Json(height)};

    const GameState state = s_game.getState != nullptr ? s_game.getState() : GameState();
    Json game = Json::object();
    game.add("running", Json(state.running));
    game.add("boot_frames", Json(state.bootFrames));
    game.add("sequence", Json(state.sequence));
    game.add("title_screen", Json(state.titleScreen));
    game.add("title_state", Json(state.titleState));
    game.add("title_menu", Json(state.titleMenu));
    game.add("title_choice", Json(static_cast<double>(state.titleChoice)));
    game.add("menu", Json(state.menu));
    game.add("save_slot", Json(static_cast<double>(state.saveSlot)));
    game.add("save_slot_used", Json(state.saveSlotUsed));
    game.add("busy", Json(state.busy));
    game.add("task", Json(state.task));
    game.add("loading", Json(state.loading));
    game.add("map", Json(state.map));
    game.add("chapter", Json(state.chapter));
    game.add("event", Json(state.event));
    game.add("event_name", Json(state.eventName));
    game.add("movie", Json(state.movie));
    game.add("in_battle", Json(state.inBattle));
    const auto toArray = [](const std::vector<float>& values) {
        Json array = Json::array();
        for (const float value : values) {
            array.items.emplace_back(static_cast<double>(value));
        }
        return array;
    };
    Json members = Json::array();
    for (const MemberState& memberState : state.members) {
        Json member = Json::object();
        member.add("id", Json(static_cast<double>(memberState.id)));
        member.add("active", Json(memberState.active));
        member.add("position", toArray({std::begin(memberState.position), std::end(memberState.position)}));
        member.add("yaw", Json(static_cast<double>(memberState.yaw)));
        member.add("hp", Json(static_cast<double>(memberState.hp)));
        member.add("hp_ratio", Json(static_cast<double>(memberState.hpRatio)));
        members.items.push_back(std::move(member));
    }
    game.add("members", std::move(members));
    game.add("cameras", toArray(state.cameras));
    Json coop = Json::object();
    coop.add("active", Json(state.coopActive));
    coop.add("members", toArray({static_cast<float>(state.coopMembers[0]), static_cast<float>(state.coopMembers[1])}));
    coop.add("skills", toArray({static_cast<float>(state.coopSkills[0]), static_cast<float>(state.coopSkills[1])}));
    coop.add("cameras", toArray(state.coopCameras));
    game.add("coop", std::move(coop));
    game.add("enemies", Json(state.enemies));
    game.add("nearest_enemy", toArray(state.nearestEnemy));
    Json freeMemory = Json::array();
    for (const uint32_t size : state.freeMemory) {
        freeMemory.items.push_back(Json(size));
    }
    game.add("free_memory", std::move(freeMemory));

    Json result = Json::object();
    result.add("frame", Json(s_frame));
    result.add("copy_count", Json(s_copyCount));
    result.add("ui_open", Json(ui::isOpen()));
    result.add("window", std::move(window));
    result.add("game", std::move(game));
    const recording::Status status = recording::getStatus();
    Json video = Json::object();
    video.add("state", Json(std::string(status.state == recording::State::Recording ? "recording"
                                        : status.state == recording::State::Saving  ? "saving"
                                                                                    : "idle")));
    video.add("path", Json(status.path));
    video.add("error", Json(status.error));
    video.add("width", Json(status.width));
    video.add("height", Json(status.height));
    video.add("seconds", Json(status.seconds));
    video.add("pictures", Json(status.pictures));
    video.add("lost", Json(status.dropped));
    video.add("bytes", Json(static_cast<double>(status.fileSize)));
    result.add("recording", std::move(video));
    return result;
}

bool s_usesSecondPlayer = false; // a client has pressed something on that controller, which connects it

void releaseInput() {
    input_aurora::setOverride(0, {});
    if (s_usesSecondPlayer) {
        input_aurora::setOverride(1, {});
    }
}

void disconnect() {
    if (s_activity == Activity::Screenshot && s_capture == CaptureStep::Started) {
        s_hostCalls.cancelCapture();
    }
    if (s_activity == Activity::Command) {
        s_game.cancel();
    }
    if (s_isRecording) {
        aurora_host::endRecording();
        s_isRecording = false;
    }
    s_activity = Activity::None;
    releaseInput();
    if (s_client != kNoSocket) {
        closeSocket(s_client);
        s_client = kNoSocket;
    }
    s_received.clear();
}

// With the state, unless the request made no sense. An empty `error` stands for success.
// `extra` is an object whose members the reply gets as well.
void reply(const std::string& error, bool withState = true, Json extra = Json::object()) {
    Json result = Json::object();
    result.add("ok", Json(error.empty()));
    if (!error.empty()) {
        result.add("error", Json(error));
    }
    if (s_hasId) {
        result.add("id", s_id);
    }
    for (auto& member : extra.members) {
        result.members.push_back(std::move(member));
    }
    if (withState) {
        Json state = getState();
        for (auto& member : state.members) {
            result.members.push_back(std::move(member));
        }
    }
    std::string text;
    writeJson(text, result);
    text += '\n';
    if (!sendAll(text)) {
        disconnect();
    }
}

void finish(const std::string& error) {
    s_activity = Activity::None;
    // Lets go with the next frame, unless another step comes before it. So a button can stay down over
    // several steps.
    releaseInput();
    reply(error);
}

bool isEqual(const Json& a, const Json& b) {
    if (a.type != b.type) {
        return false;
    }
    switch (a.type) {
    case Json::Type::Null:
        return true;
    case Json::Type::Bool:
        return a.boolean == b.boolean;
    case Json::Type::Number:
        return a.number == b.number;
    case Json::Type::String:
        return a.string == b.string;
    case Json::Type::Array:
        if (a.items.size() != b.items.size()) {
            return false;
        }
        for (size_t i = 0; i < a.items.size(); i++) {
            if (!isEqual(a.items[i], b.items[i])) {
                return false;
            }
        }
        return true;
    case Json::Type::Object:
        return false; // conditions have none
    }
    return false;
}

// `path` is like "game.title_menu"
const Json* findValue(const Json& state, std::string_view path) {
    const Json* value = &state;
    while (value != nullptr && !path.empty()) {
        const size_t end = std::min(path.find('.'), path.size());
        value = value->find(path.substr(0, end));
        path.remove_prefix(std::min(end + 1, path.size()));
    }
    return value;
}

// Whether `value` meets a condition, which is a value or an object like {"ge": 1, "lt": 5}.
bool isMet(const Json& value, const Json& condition, std::string& error) {
    if (condition.type != Json::Type::Object) {
        return isEqual(value, condition);
    }
    if (condition.members.empty()) {
        error = "empty condition";
        return false;
    }
    bool met = true;
    for (const auto& [name, operand] : condition.members) {
        if (name == "eq" || name == "ne") {
            met = met && isEqual(value, operand) == (name == "eq");
            continue;
        }
        const bool isOrder = name == "lt" || name == "le" || name == "gt" || name == "ge";
        if (!isOrder || value.type != Json::Type::Number || operand.type != Json::Type::Number) {
            error = "cannot compare with '" + name + "'";
            return false;
        }
        const double a = value.number, b = operand.number;
        met = met && (name == "lt" ? a < b : name == "le" ? a <= b : name == "gt" ? a > b : a >= b);
    }
    return met;
}

bool areAllMet(const Json& until, std::string& error) {
    const Json state = getState();
    bool met = true;
    for (const auto& [path, condition] : until.members) {
        const Json* value = findValue(state, path);
        if (value == nullptr) {
            error = "the state has no '" + path + "'";
            return false;
        }
        met = isMet(*value, condition, error) && met;
        if (!error.empty()) {
            return false;
        }
    }
    return met;
}

bool readFrames(const Json& request, const char* name, uint32_t preset, uint32_t& out,
                std::string& error) {
    const Json* value = request.find(name);
    if (value == nullptr) {
        out = preset;
        return true;
    }
    if (value->type != Json::Type::Number || value->number != std::floor(value->number) ||
        value->number < 1 || value->number > kMaxFrames) {
        error = std::string(name) + " has to be a whole number from 1 to " + std::to_string(kMaxFrames);
        return false;
    }
    out = static_cast<uint32_t>(value->number);
    return true;
}

bool readStick(const Json& request, const char* name, float (&out)[2], std::string& error) {
    const Json* value = request.find(name);
    if (value == nullptr) {
        return true;
    }
    bool valid = value->type == Json::Type::Array && value->items.size() == 2;
    for (size_t i = 0; valid && i < 2; i++) {
        const Json& axis = value->items[i];
        valid = axis.type == Json::Type::Number && std::abs(axis.number) <= 1.0;
        out[i] = static_cast<float>(axis.number);
    }
    if (!valid) {
        error = std::string(name) + " has to be [x, y], each from -1 to 1";
    }
    return valid;
}

bool readInput(const Json& request, input_aurora::Override& out, std::string& error) {
    if (const Json* buttons = request.find("buttons")) {
        if (buttons->type != Json::Type::Array) {
            error = "buttons has to be an array";
            return false;
        }
        for (const Json& button : buttons->items) {
            if (button.type != Json::Type::String || !input_aurora::isButton(button.string)) {
                error = "unknown button '" + button.string + "'";
                return false;
            }
            out.buttons.push_back(button.string);
        }
    }
    return readStick(request, "lstick", out.leftStick, error) &&
           readStick(request, "rstick", out.rightStick, error);
}

bool readNumber(const Json& value, double limit, float& out) {
    out = static_cast<float>(value.number);
    return value.type == Json::Type::Number && std::abs(value.number) <= limit;
}

// `out` stays as it is without the value.
bool readWhole(const Json& request, const char* name, int least, int most, int& out, std::string& error) {
    const Json* value = request.find(name);
    if (value == nullptr) {
        return true;
    }
    if (value->type != Json::Type::Number || value->number != std::floor(value->number) || value->number < least ||
        value->number > most) {
        error = std::string(name) + " has to be a whole number from " + std::to_string(least) + " to " +
                std::to_string(most);
        return false;
    }
    out = static_cast<int>(value->number);
    return true;
}

bool readJump(const Json& request, Jump& out, std::string& error) {
    if (const Json* map = request.find("map")) {
        if (map->type != Json::Type::String || map->string.empty()) {
            error = "map has to be a name like dg004_01";
            return false;
        }
        out.map = map->string;
    }
    if (const Json* position = request.find("position")) {
        out.hasPosition = position->type == Json::Type::Array && position->items.size() == 3;
        for (size_t i = 0; out.hasPosition && i < 3; i++) {
            out.hasPosition = readNumber(position->items[i], kMaxCoordinate, out.position[i]);
        }
        if (!out.hasPosition) {
            error = "position has to be [x, y, z]";
            return false;
        }
    }
    if (const Json* yaw = request.find("yaw")) {
        out.hasYaw = readNumber(*yaw, 360.0, out.yaw);
        if (!out.hasYaw) {
            error = "yaw has to be a number of degrees";
            return false;
        }
    }
    if (out.map.empty() && !out.hasPosition && !out.hasYaw) {
        error = "a jump needs a map, a position or a yaw";
        return false;
    }
    return readWhole(request, "chapter", 1, kMaxChapter, out.chapter, error);
}

// Its number, or the name of its file
bool readEvent(const Json& request, int& id, std::string& name, std::string& error) {
    const Json* event = request.find("event");
    if (event != nullptr && event->type == Json::Type::String && !event->string.empty()) {
        name = event->string;
        return true;
    }
    if (event == nullptr || event->type != Json::Type::Number) {
        error = "event has to be a number or a name";
        return false;
    }
    return readWhole(request, "event", 1, kMaxEvent, id, error);
}

void startActivity(Activity activity, uint32_t frames) {
    s_activity = activity;
    s_startFrame = s_frame;
    s_frames = frames;
}

void startRecording(const Json& request, std::string& error) {
    const Json* path = request.find("path");
    const Json* quality = request.find("quality");
    const Json* sound = request.find("sound");
    const std::string extension = ".mp4";
    // A file there is replaced, so not just any
    if (path == nullptr || path->type != Json::Type::String || path->string.size() <= extension.size() ||
        path->string.compare(path->string.size() - extension.size(), extension.size(), extension) != 0) {
        error = "path has to be a string that ends with .mp4";
        return;
    }
    int lines = 0;
    if (!readWhole(request, "height", 64, 2304, lines, error)) {
        return;
    }
    if (quality != nullptr && (quality->type != Json::Type::String ||
                               (quality->string != "normal" && quality->string != "high"))) {
        error = "quality has to be normal or high";
        return;
    }
    if (sound != nullptr && sound->type != Json::Type::Bool) {
        error = "sound has to be true or false";
        return;
    }
    const bool high = quality != nullptr && quality->string == "high";
    error = aurora_host::startRecording(path->string, lines, quality != nullptr ? &high : nullptr,
                                        sound != nullptr && sound->boolean);
    if (error.empty()) {
        recording::awaitStart();
        error = recording::getStatus().error;
    }
}

void handle(const std::string& line) {
    s_hasId = false;
    Json request;
    if (!JsonParser(line).parse(request) || request.type != Json::Type::Object) {
        reply("not a JSON object", false);
        // A web page can make a browser send a request here, but not one that starts with JSON
        if (line.find_first_not_of(" \t") == std::string::npos ||
            line[line.find_first_not_of(" \t")] != '{') {
            disconnect();
        }
        return;
    }
    if (const Json* id = request.find("id")) {
        s_id = *id;
        s_hasId = true;
    }
    const Json* cmd = request.find("cmd");
    const std::string command = cmd != nullptr ? cmd->string : "";
    std::string error;
    uint32_t frames = 0;

    if (command == "state") {
        reply("");
    } else if (command == "step") {
        input_aurora::Override input, second;
        const Json* player2 = request.find("player2");
        if (player2 != nullptr && player2->type != Json::Type::Object) {
            error = "player2 has to be an object with buttons, lstick and rstick";
        } else if (readFrames(request, "frames", 1, frames, error) && readInput(request, input, error) &&
                   (player2 == nullptr || readInput(*player2, second, error))) {
            input_aurora::setOverride(0, input);
            s_usesSecondPlayer = s_usesSecondPlayer || player2 != nullptr;
            if (s_usesSecondPlayer) {
                input_aurora::setOverride(1, second);
            }
            startActivity(Activity::Step, frames);
        }
    } else if (command == "wait_until") {
        const Json* until = request.find("until");
        if (until == nullptr || until->type != Json::Type::Object || until->members.empty()) {
            error = "until has to be an object with conditions";
        } else if (readFrames(request, "timeout_frames", kDefaultWaitFrames, frames, error)) {
            if (areAllMet(*until, error)) {
                reply("");
            } else if (error.empty()) {
                s_until = *until;
                startActivity(Activity::WaitUntil, frames);
            }
        }
    } else if (command == "screenshot") {
        const Json* path = request.find("path");
        if (path == nullptr || path->type != Json::Type::String || path->string.empty()) {
            error = "path has to be a string";
        } else if (readFrames(request, "timeout_frames", kDefaultScreenshotFrames, frames, error)) {
            s_path = path->string;
            s_capture = CaptureStep::Wanted;
            startActivity(Activity::Screenshot, frames);
        }
    } else if (command == "get_config") {
        Json settings = Json::object();
        for (auto& [key, value] : config::listSettings(config::get())) {
            settings.add(key.c_str(), Json(std::move(value)));
        }
        Json extra = Json::object();
        extra.add("config", std::move(settings));
        extra.add("texture_pack_size", Json(static_cast<uint32_t>(aurora_host::getTexturePackSize())));
        reply("", true, std::move(extra));
    } else if (command == "set_config") {
        const Json* key = request.find("key");
        const Json* value = request.find("value");
        if (key == nullptr || key->type != Json::Type::String || value == nullptr ||
            value->type != Json::Type::String) {
            error = "key and value have to be strings";
        } else if (!config::change(key->string, value->string)) {
            error = "cannot set '" + key->string + "' to '" + value->string + "' while the game runs";
        } else {
            if (key->string == "fullscreen") {
                aurora_host::requestFullscreen(config::get().fullscreen);
            }
            reply("");
        }
    } else if (command == "net_status") {
        const net::NetStatus status = net::getStatus();
        Json values = Json::object();
        values.add("state", Json(std::string(net::getStateName(status.state))));
        values.add("members", Json(static_cast<uint32_t>(status.members)));
        values.add("rooms", Json(static_cast<uint32_t>(status.rooms)));
        values.add("round_trip", Json(static_cast<uint32_t>(status.roundTrip)));
        values.add("sent", Json(static_cast<double>(status.sent)));
        values.add("received", Json(static_cast<double>(status.received)));
        values.add("rejected", Json(static_cast<double>(status.rejected)));
        values.add("resent", Json(static_cast<double>(status.resent)));
        values.add("sockets", Json(static_cast<uint32_t>(status.sockets)));
        values.add("error", Json(std::string(status.error)));
        Json extra = Json::object();
        extra.add("net", std::move(values));
        reply("", true, std::move(extra));
    } else if (command == "jump") {
        Jump jump;
        if (readJump(request, jump, error) &&
            readFrames(request, "timeout_frames", kDefaultWaitFrames, frames, error)) {
            error = s_game.startJump != nullptr ? s_game.startJump(jump) : kNotStarted;
            if (error.empty()) {
                startActivity(Activity::Command, frames);
            }
        }
    } else if (command == "set_chapter") {
        int chapter = 0;
        if (request.find("value") == nullptr) {
            error = "value is missing";
        } else if (readWhole(request, "value", 1, kMaxChapter, chapter, error)) {
            error = s_game.setChapter != nullptr ? s_game.setChapter(chapter) : kNotStarted;
            if (error.empty()) {
                reply("");
            }
        }
    } else if (command == "play_event") {
        int id = 0, point = 0;
        std::string name;
        if (readEvent(request, id, name, error) && readWhole(request, "point", 0, kMaxChapter, point, error) &&
            readFrames(request, "timeout_frames", kDefaultWaitFrames, frames, error)) {
            error = s_game.startEvent != nullptr ? s_game.startEvent(id, name, point) : kNotStarted;
            if (error.empty()) {
                startActivity(Activity::Command, frames);
            }
        }
    } else if (command == "record_start") {
        startRecording(request, error);
        if (error.empty()) {
            s_isRecording = true;
            reply("");
        }
    } else if (command == "record_stop") {
        if (recording::getStatus().state == recording::State::Recording) {
            aurora_host::holdRecording();
            startActivity(Activity::RecordStop, kMaxDrainFrames);
        } else if (!s_isRecording) {
            error = "nothing is recorded now";
        } else {
            // It has failed, or the player has ended it
            recording::awaitEnd();
            s_isRecording = false;
            const std::string failure = recording::getStatus().error;
            if (failure.empty()) {
                reply("");
            } else {
                error = "the recording failed: " + failure;
            }
        }
    } else if (command == "quit") {
        reply("");
        s_quit = true;
    } else {
        error = "unknown cmd '" + command + "'";
    }
    if (!error.empty()) {
        reply(error, false);
    }
}

// A frame has passed.
void updateActivity() {
    const bool isLate = s_frame - s_startFrame >= s_frames;
    switch (s_activity) {
    case Activity::None:
        break;
    case Activity::Step:
        if (isLate) {
            finish("");
        }
        break;
    case Activity::WaitUntil: {
        std::string error;
        if (areAllMet(s_until, error) || !error.empty()) {
            finish(error);
        } else if (isLate) {
            finish("timeout after " + std::to_string(s_frames) + " frames");
        }
        break;
    }
    case Activity::Command: {
        std::string reason;
        const Progress progress = s_game.getProgress(reason);
        if (progress != Progress::Waiting) {
            finish(progress == Progress::Done ? "" : reason);
        } else if (isLate) {
            s_game.cancel();
            finish("timeout after " + std::to_string(s_frames) + " frames, waiting for: " + reason);
        }
        break;
    }
    case Activity::RecordStop:
        if (!aurora_host::finishRecording()) {
            if (!isLate) {
                break;
            }
            aurora_host::stopRecording(); // without the last pictures
            recording::awaitEnd();
        }
        s_isRecording = false;
        finish(recording::getStatus().error);
        break;
    case Activity::Screenshot:
        if (s_capture == CaptureStep::Failed) {
            finish("cannot capture the picture");
            break;
        }
        if (s_capture == CaptureStep::Started) {
            const Host::Capture result = s_hostCalls.finishCapture(s_path);
            if (result != Host::Capture::Pending) {
                finish(result == Host::Capture::Written ? "" : "cannot write " + s_path);
                break;
            }
        }
        if (isLate) {
            if (s_capture == CaptureStep::Started) {
                s_hostCalls.cancelCapture();
            }
            finish("timeout: no picture within " + std::to_string(s_frames) + " frames");
        }
        break;
    }
}

// Accepts "<port>" and "<host>:<port>".
bool parseEndpoint(const std::string& endpoint, uint16_t& port) {
    const size_t colon = endpoint.rfind(':');
    if (colon != std::string::npos) {
        const std::string host = endpoint.substr(0, colon);
        if (host != "127.0.0.1" && host != "localhost") {
            return false;
        }
    }
    const std::string text = colon == std::string::npos ? endpoint : endpoint.substr(colon + 1);
    if (text.empty() || text.size() > 5 || text.find_first_not_of("0123456789") != std::string::npos) {
        return false;
    }
    const unsigned long value = std::strtoul(text.c_str(), nullptr, 10);
    port = static_cast<uint16_t>(value);
    return value <= 0xFFFF;
}

} // namespace

bool start(const std::string& endpoint, const Host& host, std::string& error) {
    uint16_t port;
    if (!parseEndpoint(endpoint, port)) {
        error = "'" + endpoint + "' is not <port> or 127.0.0.1:<port>";
        return false;
    }
#ifdef _WIN32
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        error = "Winsock is not available";
        return false;
    }
#endif
    s_listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s_listener == kNoSocket) {
        error = getSocketError();
#ifdef _WIN32
        WSACleanup();
#endif
        return false;
    }
#ifdef _WIN32
    // There SO_REUSEADDR would let another program take the port over
    setOption(s_listener, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, BOOL{TRUE});
#else
    setOption(s_listener, SOL_SOCKET, SO_REUSEADDR, int{1});
#endif

    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t size = sizeof(address);
    if (bind(s_listener, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0 ||
        listen(s_listener, 4) != 0 ||
        getsockname(s_listener, reinterpret_cast<sockaddr*>(&address), &size) != 0 ||
        !setBlocking(s_listener, false)) {
        error = "port " + std::to_string(port) + ": " + getSocketError();
        shutdown();
        return false;
    }

    s_hostCalls = host;
    std::printf("[test_rpc] listening on 127.0.0.1:%u\n", static_cast<unsigned>(ntohs(address.sin_port)));
    std::fflush(stdout);
    return true;
}

void setGame(const Game& game) { s_game = game; }

bool onFrame(uint32_t frame, uint32_t copyCount) {
    if (s_listener == kNoSocket) {
        return true;
    }
    s_frame = frame;
    s_copyCount = copyCount;
    if (s_game.update != nullptr) {
        s_game.update();
    }
    updateActivity();

    if (s_client == kNoSocket) {
        acceptClient();
    }
    while (s_client != kNoSocket) {
        std::string line;
        while (s_client != kNoSocket && s_activity == Activity::None && !s_quit && takeLine(line)) {
            if (line.find_first_not_of(" \t\r") != std::string::npos) {
                handle(line);
            }
        }
        if (s_quit) {
            return false;
        }
        if (s_client == kNoSocket) {
            break;
        }
        const bool busy = s_activity != Activity::None;
        if (s_receivedAll) {
            if (busy) {
                return true;
            }
            disconnect();
            break;
        }
        if (s_received.size() > kMaxRequest || !receive(busy ? 0 : 10)) {
            disconnect();
            break;
        }
        if (busy) {
            return true;
        }
        // The window stays alive while the game waits
        if (!aurora_host::pollEvents()) {
            return false;
        }
    }
    return true;
}

void beforeDisplayCopy() {
    if (s_activity == Activity::Screenshot && s_capture == CaptureStep::Wanted) {
        s_capture = s_hostCalls.beginCapture() ? CaptureStep::Started : CaptureStep::Failed;
    }
}

void shutdown() {
    if (s_listener == kNoSocket) {
        return;
    }
    disconnect();
    closeSocket(s_listener);
    s_listener = kNoSocket;
#ifdef _WIN32
    WSACleanup();
#endif
}

} // namespace test_rpc
} // namespace tns
