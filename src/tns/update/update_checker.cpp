// See update_checker.hpp. Only needs the standard library and the system.
//
// Nothing here touches the heaps of the game or calls its OS, so a check may start before OSInit and runs on
// whatever the game does with its interrupts: new without a tag is malloc (atn/MemoryManager.cpp).
//
// The request is made by WinHTTP on Windows and by the curl program elsewhere: macOS always has it,
// and nearly every Linux. That needs no TLS library, and a child process can be stopped at any time.

#include "update_checker.hpp"

#include <tns_version.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#elif !defined(__ANDROID__)
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace tns {
namespace update {
namespace {

using Clock = std::chrono::steady_clock;

constexpr const char* kLatestRelease =
    "https://api.github.com/repos/Aelbannan/the-next-story/releases/latest";
constexpr const char* kUserAgent = "TheNextStory/" TNS_VERSION_STRING; // GitHub wants one

constexpr int kTimeoutSeconds = 5;
constexpr size_t kMaxResponseSize = 1024 * 1024;

// ---------------------------------------------------------------------------
// JSON: checks all of a text, but keeps only strings of the outermost object
// ---------------------------------------------------------------------------

class JsonReader {
public:
    explicit JsonReader(const std::string& text)
        : m_pos(text.data()), m_end(text.data() + text.size()) {}

    // Calls onString(key, value) for each member that is a string. False if the text is not one
    // valid object.
    template <typename OnString>
    bool readObject(const OnString& onString) {
        skipSpaces();
        if (!readMembers(0, onString)) {
            return false;
        }
        skipSpaces();
        return m_pos == m_end;
    }

private:
    static constexpr int kMaxDepth = 32;

    void skipSpaces() {
        while (m_pos != m_end &&
               (*m_pos == ' ' || *m_pos == '\t' || *m_pos == '\r' || *m_pos == '\n')) {
            m_pos++;
        }
    }

    bool take(char c) {
        if (m_pos == m_end || *m_pos != c) {
            return false;
        }
        m_pos++;
        return true;
    }

    bool takeWord(const char* word) {
        const size_t length = std::strlen(word);
        if (static_cast<size_t>(m_end - m_pos) < length || std::memcmp(m_pos, word, length) != 0) {
            return false;
        }
        m_pos += length;
        return true;
    }

    template <typename OnString>
    bool readMembers(int depth, const OnString& onString) {
        if (depth > kMaxDepth || !take('{')) {
            return false;
        }
        skipSpaces();
        if (take('}')) {
            return true;
        }
        do {
            std::string key;
            skipSpaces();
            if (!readString(key)) {
                return false;
            }
            skipSpaces();
            if (!take(':')) {
                return false;
            }
            skipSpaces();
            if (m_pos != m_end && *m_pos == '"') {
                std::string value;
                if (!readString(value)) {
                    return false;
                }
                onString(key, value);
            } else if (!skipValue(depth + 1)) {
                return false;
            }
            skipSpaces();
        } while (take(','));
        return take('}');
    }

    bool skipValue(int depth) {
        if (depth > kMaxDepth || m_pos == m_end) {
            return false;
        }
        switch (*m_pos) {
        case '{':
            return readMembers(depth, [](const std::string&, const std::string&) {});
        case '[':
            return skipArray(depth);
        case '"': {
            std::string ignored;
            return readString(ignored);
        }
        case 't':
            return takeWord("true");
        case 'f':
            return takeWord("false");
        case 'n':
            return takeWord("null");
        default:
            return skipNumber();
        }
    }

    bool skipArray(int depth) {
        take('[');
        skipSpaces();
        if (take(']')) {
            return true;
        }
        do {
            skipSpaces();
            if (!skipValue(depth + 1)) {
                return false;
            }
            skipSpaces();
        } while (take(','));
        return take(']');
    }

    bool skipDigits() {
        const char* const start = m_pos;
        while (m_pos != m_end && *m_pos >= '0' && *m_pos <= '9') {
            m_pos++;
        }
        return m_pos != start;
    }

    bool skipNumber() {
        take('-');
        if (!take('0') && !skipDigits()) {
            return false;
        }
        if (take('.') && !skipDigits()) {
            return false;
        }
        if (take('e') || take('E')) {
            if (!take('+')) {
                take('-');
            }
            return skipDigits();
        }
        return true;
    }

    bool readHex4(uint32_t& out) {
        if (m_end - m_pos < 4) {
            return false;
        }
        out = 0;
        for (int i = 0; i < 4; i++) {
            const char c = *m_pos++;
            out <<= 4;
            if (c >= '0' && c <= '9') {
                out |= static_cast<uint32_t>(c - '0');
            } else if (c >= 'a' && c <= 'f') {
                out |= static_cast<uint32_t>(c - 'a' + 10);
            } else if (c >= 'A' && c <= 'F') {
                out |= static_cast<uint32_t>(c - 'A' + 10);
            } else {
                return false;
            }
        }
        return true;
    }

    static void appendUtf8(std::string& out, uint32_t code) {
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
    }

    bool readEscape(std::string& out) {
        if (m_pos == m_end) {
            return false;
        }
        const char c = *m_pos++;
        switch (c) {
        case '"':
        case '\\':
        case '/':
            out += c;
            return true;
        case 'b':
            out += '\b';
            return true;
        case 'f':
            out += '\f';
            return true;
        case 'n':
            out += '\n';
            return true;
        case 'r':
            out += '\r';
            return true;
        case 't':
            out += '\t';
            return true;
        case 'u':
            break;
        default:
            return false;
        }

        uint32_t code;
        if (!readHex4(code)) {
            return false;
        }
        if (code >= 0xD800 && code < 0xDC00) { // the first half of a pair
            uint32_t low;
            if (!take('\\') || !take('u') || !readHex4(low) || low < 0xDC00 || low > 0xDFFF) {
                return false;
            }
            code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
        } else if (code >= 0xDC00 && code <= 0xDFFF) {
            return false;
        }
        appendUtf8(out, code);
        return true;
    }

    bool readString(std::string& out) {
        if (!take('"')) {
            return false;
        }
        while (m_pos != m_end) {
            const char c = *m_pos++;
            if (c == '"') {
                return true;
            }
            if (static_cast<unsigned char>(c) < 0x20) {
                return false;
            }
            if (c != '\\') {
                out += c;
            } else if (!readEscape(out)) {
                return false;
            }
        }
        return false;
    }

    const char* m_pos;
    const char* m_end;
};

// ---------------------------------------------------------------------------
// Versions
// ---------------------------------------------------------------------------

bool isDigits(const std::string& text) {
    return !text.empty() &&
           std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; });
}

std::vector<std::string> split(const std::string& text, char separator) {
    std::vector<std::string> parts;
    size_t start = 0;
    for (;;) {
        const size_t end = text.find(separator, start);
        parts.push_back(text.substr(start, end - start));
        if (end == std::string::npos) {
            return parts;
        }
        start = end + 1;
    }
}

// Only the numbers of a prerelease may not have one, not those of build metadata
bool hasLeadingZero(const std::string& number) { return number.size() > 1 && number[0] == '0'; }

// The identifiers between the dots of a prerelease or of build metadata
bool areIdentifiers(const std::string& text) {
    const std::vector<std::string> parts = split(text, '.');
    return std::all_of(parts.begin(), parts.end(), [](const std::string& part) {
        return !part.empty() && std::all_of(part.begin(), part.end(), [](char c) {
            return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                   c == '-';
        });
    });
}

template <typename T>
int compare(const T& a, const T& b) {
    return a < b ? -1 : b < a ? 1 : 0;
}

int compareIdentifiers(const std::string& a, const std::string& b) {
    const bool aIsNumber = isDigits(a);
    const bool bIsNumber = isDigits(b);
    if (aIsNumber != bIsNumber) {
        return aIsNumber ? -1 : 1;
    }
    if (!aIsNumber) {
        return compare(a, b);
    }
    // Of any length, so not as integers
    const std::string x = a.substr(std::min(a.find_first_not_of('0'), a.size()));
    const std::string y = b.substr(std::min(b.find_first_not_of('0'), b.size()));
    return x.size() != y.size() ? compare(x.size(), y.size()) : compare(x, y);
}

// ---------------------------------------------------------------------------
// The request
// ---------------------------------------------------------------------------

struct Response {
    int httpStatus = 0;
    std::string body;
    std::string error; // not empty if there is no answer
};

#if defined(_WIN32)

struct HandleCloser {
    HINTERNET handle;
    ~HandleCloser() {
        if (handle != nullptr) {
            WinHttpCloseHandle(handle);
        }
    }
};

std::string describeError() {
    const DWORD error = GetLastError();
    switch (error) {
    case ERROR_WINHTTP_TIMEOUT:
        return "no answer in time";
    case ERROR_WINHTTP_NAME_NOT_RESOLVED:
    case ERROR_WINHTTP_CANNOT_CONNECT:
        return "cannot reach GitHub";
    default:
        return "network error " + std::to_string(error);
    }
}

Response fetch(const std::string& url, bool isTest, const std::atomic<bool>& cancelled) {
    const Clock::time_point deadline = Clock::now() + std::chrono::seconds(kTimeoutSeconds);
    Response response;

    std::wstring wideUrl;
    for (const char c : url) {
        wideUrl += static_cast<wchar_t>(static_cast<unsigned char>(c));
    }
    // The version is ASCII
    const std::string userAgent = kUserAgent;
    const std::wstring wideUserAgent(userAgent.begin(), userAgent.end());

    URL_COMPONENTS parts = {};
    parts.dwStructSize = sizeof(parts);
    parts.dwHostNameLength = static_cast<DWORD>(-1);
    parts.dwUrlPathLength = static_cast<DWORD>(-1);
    parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(wideUrl.c_str(), 0, 0, &parts)) {
        response.error = "bad address";
        return response;
    }
    if (!isTest && parts.nScheme != INTERNET_SCHEME_HTTPS) {
        response.error = "not a secure address";
        return response;
    }
    const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    // With what follows a '?', but not a '#', which servers do not get
    std::wstring path(parts.lpszUrlPath, parts.dwUrlPathLength);
    path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
    path.resize(std::min(path.find(L'#'), path.size()));

    const HandleCloser session{WinHttpOpen(wideUserAgent.c_str(),
                                           WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                           WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
    if (session.handle == nullptr) {
        response.error = describeError();
        return response;
    }
    // For each step on its own; the loop below looks at the time of all of them
    constexpr int timeout = kTimeoutSeconds * 1000 / 2;
    WinHttpSetTimeouts(session.handle, timeout, timeout, timeout, timeout);
    DWORD redirects = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    if (!WinHttpSetOption(session.handle, WINHTTP_OPTION_REDIRECT_POLICY, &redirects, sizeof(redirects))) {
        response.error = describeError();
        return response;
    }

    const HandleCloser connection{WinHttpConnect(session.handle, host.c_str(), parts.nPort, 0)};
    const HandleCloser request{
        connection.handle == nullptr
            ? nullptr
            : WinHttpOpenRequest(connection.handle, L"GET", path.c_str(), nullptr,
                                 WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                 parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0)};
    if (request.handle == nullptr ||
        !WinHttpSendRequest(request.handle, L"Accept: application/vnd.github+json",
                            static_cast<DWORD>(-1), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.handle, nullptr)) {
        response.error = describeError();
        return response;
    }

    DWORD status = 0;
    DWORD statusSize = sizeof(status);
    if (!WinHttpQueryHeaders(request.handle,
                             WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize,
                             WINHTTP_NO_HEADER_INDEX)) {
        response.error = describeError();
        return response;
    }
    response.httpStatus = static_cast<int>(status);

    for (;;) {
        char buffer[4096];
        DWORD got = 0;
        if (!WinHttpReadData(request.handle, buffer, sizeof(buffer), &got)) {
            response.error = describeError();
            return response;
        }
        if (got == 0) {
            return response;
        }
        response.body.append(buffer, got);
        if (cancelled || Clock::now() >= deadline) {
            response.error = "no answer in time";
            return response;
        }
        if (response.body.size() > kMaxResponseSize) {
            response.error = "the answer is too long";
            return response;
        }
    }
}

#elif defined(__ANDROID__)

Response fetch(const std::string&, bool, const std::atomic<bool>&) {
    Response response;
    response.error = "not supported on Android";
    return response;
}

#else

std::string describeCurlError(int exitCode) {
    switch (exitCode) {
    case 5:
    case 6:
    case 7:
        return "cannot reach GitHub";
    case 28:
        return "no answer in time";
    case 63:
        return "the answer is too long";
    case 127:
        return "curl is not installed";
    default:
        return "curl error " + std::to_string(exitCode);
    }
}

// 0, or an error number
int spawnCurl(const std::string& url, bool isTest, int output, pid_t& pid) {
    const std::string timeout = std::to_string(kTimeoutSeconds);
    const std::string maxSize = std::to_string(kMaxResponseSize);
    const char* const protocols = isTest ? "=http,https" : "=https";
    const char* const arguments[] = {
        "curl", "-q", // first: without the user's .curlrc
        "--silent", "--location", "--proto", protocols, "--proto-redir", protocols,
        "--max-time", timeout.c_str(), "--max-filesize", maxSize.c_str(),
        "--user-agent", kUserAgent, "--header", "Accept: application/vnd.github+json",
        "--write-out", "\n%{http_code}", // after the answer
        "--", url.c_str(), nullptr};

    posix_spawn_file_actions_t actions;
    posix_spawnattr_t attributes;
    int error = posix_spawn_file_actions_init(&actions);
    if (error != 0) {
        return error;
    }
    error = posix_spawnattr_init(&attributes);
    if (error != 0) {
        posix_spawn_file_actions_destroy(&actions);
        return error;
    }

    posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_adddup2(&actions, output, STDOUT_FILENO);
    posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);

    // Not what this thread may have inherited from the game
    sigset_t noSignals;
    sigemptyset(&noSignals);
    posix_spawnattr_setsigmask(&attributes, &noSignals);
    short flags = POSIX_SPAWN_SETSIGMASK;
#ifdef POSIX_SPAWN_CLOEXEC_DEFAULT
    flags |= POSIX_SPAWN_CLOEXEC_DEFAULT; // macOS: only the three files above
#endif
    posix_spawnattr_setflags(&attributes, flags);

    error = posix_spawnp(&pid, "curl", &actions, &attributes,
                         const_cast<char* const*>(arguments), environ);
    posix_spawnattr_destroy(&attributes);
    posix_spawn_file_actions_destroy(&actions);
    return error;
}

Response fetch(const std::string& url, bool isTest, const std::atomic<bool>& cancelled) {
    Response response;
    int ends[2];
    if (pipe(ends) != 0) {
        response.error = std::strerror(errno);
        return response;
    }
    fcntl(ends[0], F_SETFD, FD_CLOEXEC);
    fcntl(ends[1], F_SETFD, FD_CLOEXEC);

    pid_t pid = -1;
    const int spawnError = spawnCurl(url, isTest, ends[1], pid);
    close(ends[1]);
    if (spawnError != 0) {
        close(ends[0]);
        response.error = spawnError == ENOENT ? describeCurlError(127) : std::strerror(spawnError);
        return response;
    }

    // curl keeps the time itself; this is for the case that it does not
    const Clock::time_point deadline = Clock::now() + std::chrono::seconds(kTimeoutSeconds + 1);
    std::string output;
    bool complete = false;
    while (!complete && !cancelled && Clock::now() < deadline &&
           output.size() <= kMaxResponseSize + 16) {
        pollfd waiting = {ends[0], POLLIN, 0};
        const int ready = poll(&waiting, 1, 50);
        if (ready == 0 || (ready < 0 && errno == EINTR)) {
            continue;
        }
        char buffer[4096];
        const ssize_t got = ready < 0 ? -1 : read(ends[0], buffer, sizeof(buffer));
        if (got > 0) {
            output.append(buffer, static_cast<size_t>(got));
        } else if (got == 0) {
            complete = true;
        } else if (errno != EINTR) {
            break;
        }
    }
    close(ends[0]);
    if (!complete) {
        kill(pid, SIGKILL);
    }
    int status = 0;
    pid_t waited;
    do {
        waited = waitpid(pid, &status, 0);
    } while (waited < 0 && errno == EINTR);

    if (!complete) {
        response.error = output.size() > kMaxResponseSize + 16 ? "the answer is too long"
                                                               : "no answer in time";
        return response;
    }
    // If the process ignores SIGCHLD there is no exit code, but then the output still tells
    if (waited == pid && !(WIFEXITED(status) && WEXITSTATUS(status) == 0)) {
        response.error = WIFEXITED(status) ? describeCurlError(WEXITSTATUS(status))
                                           : std::string("curl crashed");
        return response;
    }
    const size_t line = output.rfind('\n');
    if (line == std::string::npos) {
        response.error = "no answer";
        return response;
    }
    response.httpStatus = std::atoi(output.c_str() + line + 1);
    output.resize(line);
    if (output.size() > kMaxResponseSize) { // the loop leaves room for the status
        response.error = "the answer is too long";
        return response;
    }
    response.body = std::move(output);
    return response;
}

#endif


struct Shared {
    std::mutex mutex;
    Status status;
    std::atomic<bool> cancelled{false};
    bool isForbidden = false; // only for the thread that runs the window
};

// Never destroyed: the thread may outlive shutdown() on Windows
Shared& shared() {
    static Shared& instance = *new Shared;
    return instance;
}

std::thread& worker() {
    static std::thread& thread = *new std::thread;
    return thread;
}

void setStatus(Status status) {
    std::lock_guard<std::mutex> lock(shared().mutex);
    shared().status = std::move(status);
}

} // namespace

std::optional<Version> parseVersion(const std::string& text) {
    std::string rest = text;
    if (!rest.empty() && rest[0] == 'v') {
        rest.erase(0, 1);
    }
    const size_t build = rest.find('+');
    if (build != std::string::npos) {
        if (!areIdentifiers(rest.substr(build + 1))) {
            return std::nullopt;
        }
        rest.resize(build); // has no meaning for the order
    }
    Version version;
    const size_t dash = rest.find('-');
    if (dash != std::string::npos) {
        version.prerelease = rest.substr(dash + 1);
        if (!areIdentifiers(version.prerelease)) {
            return std::nullopt;
        }
        for (const std::string& part : split(version.prerelease, '.')) {
            if (isDigits(part) && hasLeadingZero(part)) {
                return std::nullopt;
            }
        }
        rest.resize(dash);
    }

    const std::vector<std::string> numbers = split(rest, '.');
    uint32_t* const fields[] = {&version.major, &version.minor, &version.patch};
    if (numbers.size() != 3) {
        return std::nullopt;
    }
    for (size_t i = 0; i < 3; i++) {
        if (!isDigits(numbers[i]) || hasLeadingZero(numbers[i]) || numbers[i].size() > 9) { // more might not fit
            return std::nullopt;
        }
        *fields[i] = static_cast<uint32_t>(std::strtoul(numbers[i].c_str(), nullptr, 10));
    }
    return version;
}

int compareVersions(const Version& a, const Version& b) {
    if (a.major != b.major) {
        return compare(a.major, b.major);
    }
    if (a.minor != b.minor) {
        return compare(a.minor, b.minor);
    }
    if (a.patch != b.patch) {
        return compare(a.patch, b.patch);
    }
    if (a.prerelease.empty() || b.prerelease.empty()) {
        // The final version comes after its prereleases
        return compare(a.prerelease.empty(), b.prerelease.empty());
    }
    const std::vector<std::string> x = split(a.prerelease, '.');
    const std::vector<std::string> y = split(b.prerelease, '.');
    for (size_t i = 0; i < std::min(x.size(), y.size()); i++) {
        if (const int order = compareIdentifiers(x[i], y[i])) {
            return order;
        }
    }
    return compare(x.size(), y.size());
}

bool isNewerVersion(const Version& candidate, const Version& current) {
    return compareVersions(candidate, current) > 0;
}

bool isReleasePage(const std::string& url) {
    const std::string prefix = std::string(kReleasesPage) + "/tag/";
    if (url.compare(0, prefix.size(), prefix) != 0) {
        return false;
    }
    std::string tag = url.substr(prefix.size());
    const size_t plus = tag.find("%2B"); // as GitHub writes the + of build metadata
    if (plus != std::string::npos) {
        tag.replace(plus, 3, "+");
    }
    // Has no characters that could lead to another page, like the / of "/../"
    return parseVersion(tag).has_value();
}

std::optional<Release> parseRelease(const std::string& json) {
    Release release;
    const bool valid =
        JsonReader(json).readObject([&](const std::string& key, const std::string& value) {
            if (key == "tag_name") {
                release.tag = value;
            } else if (key == "html_url") {
                release.url = value;
            }
        });
    if (!valid || !isReleasePage(release.url) || !parseVersion(release.tag)) {
        return std::nullopt;
    }
    return release;
}

Status evaluateAnswer(int httpStatus, const std::string& body, const std::string& currentVersion) {
    Status status;
    status.state = State::Failed;
    if (httpStatus == 404) {
        status.state = State::NoRelease;
        return status;
    }
    if (httpStatus == 403 || httpStatus == 429) {
        status.error = "GitHub allows no more requests for now";
        return status;
    }
    if (httpStatus != 200) {
        status.error = "GitHub answered " + std::to_string(httpStatus);
        return status;
    }
    const std::optional<Release> release = parseRelease(body);
    const std::optional<Version> current = parseVersion(currentVersion);
    if (!release || !current) {
        status.error = "cannot understand GitHub's answer";
        return status;
    }
    if (!isNewerVersion(*parseVersion(release->tag), *current)) {
        status.state = State::UpToDate;
        return status;
    }
    status.state = State::Available;
    status.version = release->tag[0] == 'v' ? release->tag.substr(1) : release->tag;
    status.url = release->url;
    return status;
}

bool isSupported() {
#ifdef __ANDROID__
    return false;
#else
    return true;
#endif
}

void forbid() { shared().isForbidden = true; }

bool isAllowed() { return isSupported() && !shared().isForbidden; }

void checkNow() {
    if (!isAllowed() || getStatus().state == State::Checking) {
        return;
    }
    if (worker().joinable()) {
        worker().join(); // it has nothing left to do
    }
    const char* const testUrl = std::getenv("TNS_UPDATE_URL");
    const bool isTest = testUrl != nullptr && testUrl[0] != '\0';
    const std::string url = isTest ? testUrl : kLatestRelease;

    Status status;
    status.state = State::Checking;
    setStatus(status);
    shared().cancelled = false;
    try {
        worker() = std::thread([url, isTest] {
            const Response response = fetch(url, isTest, shared().cancelled);
            if (response.error.empty()) {
                setStatus(evaluateAnswer(response.httpStatus, response.body, TNS_VERSION_STRING));
                return;
            }
            Status failed;
            failed.state = State::Failed;
            failed.error = response.error;
            setStatus(failed);
        });
    } catch (const std::system_error&) {
        status.state = State::Failed;
        status.error = "cannot start a thread";
        setStatus(status);
    }
}

Status getStatus() {
    std::lock_guard<std::mutex> lock(shared().mutex);
    return shared().status;
}

void shutdown() {
    shared().cancelled = true;
    if (!worker().joinable()) {
        return;
    }
#ifdef _WIN32
    // Nothing can interrupt WinHTTP safely. The thread only uses what is never destroyed, and ends
    // with the process.
    if (getStatus().state == State::Checking) {
        worker().detach();
        return;
    }
#endif
    worker().join(); // sees `cancelled` within 50 ms
}

} // namespace update
} // namespace tns

