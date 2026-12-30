// See screenshot.hpp. This file only sees Aurora's headers.

#include "screenshot.hpp"

#include "../../../include/tns/config.hpp"

#include <dolphin/gx.h>
#include <dolphin/gx/GXAurora.h>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_time.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tns {
namespace screenshot {
namespace {

struct Settings {
    std::string path;
    std::vector<uint32_t> frames; // ascending; empty for the default
    bool numbered = false;
};

struct Capture {
    AuroraReadbackStream stream = 0;
    std::string path;
    uint32_t frame = 0;
    uint32_t width = 0;
    uint32_t height = 0;
};

const Settings& settings() {
    static const Settings result = [] {
        Settings s;
        s.path = config::getEnvironment("TNS_SCREENSHOT_PATH");
        if (const char* list = std::getenv("TNS_SCREENSHOT_FRAME")) {
            while (*list != '\0') {
                char* end;
                const unsigned long frame = std::strtoul(list, &end, 10);
                if (end == list) {
                    std::fprintf(stderr, "[screenshot] bad TNS_SCREENSHOT_FRAME at '%s'\n", list);
                    break;
                }
                s.frames.push_back(static_cast<uint32_t>(frame));
                list = *end == ',' ? end + 1 : end;
            }
        }
        std::sort(s.frames.begin(), s.frames.end());
        s.numbered = s.frames.size() > 1;
        return s;
    }();
    return result;
}

std::string s_userDirectory;
bool s_requested = false;
size_t s_nextFrame = 0;
std::vector<Capture> s_captures;

// ---------------------------------------------------------------------------
// PNG, uncompressed
// ---------------------------------------------------------------------------

uint32_t crc32(const uint8_t* data, size_t size) {
    static const std::array<uint32_t, 256> table = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t value = i;
            for (int bit = 0; bit < 8; bit++) {
                value = (value & 1) != 0 ? 0xEDB88320u ^ value >> 1 : value >> 1;
            }
            t[i] = value;
        }
        return t;
    }();
    uint32_t crc = 0xFFFFFFFF;
    for (size_t i = 0; i < size; i++) {
        crc = table[(crc ^ data[i]) & 0xFF] ^ crc >> 8;
    }
    return ~crc;
}

void append32(std::vector<uint8_t>& out, uint32_t value) {
    for (int shift = 24; shift >= 0; shift -= 8) {
        out.push_back(static_cast<uint8_t>(value >> shift));
    }
}

void appendChunk(std::vector<uint8_t>& out, std::string_view type,
                 const std::vector<uint8_t>& data) {
    append32(out, static_cast<uint32_t>(data.size()));
    const size_t start = out.size();
    out.insert(out.end(), type.begin(), type.end());
    out.insert(out.end(), data.begin(), data.end());
    append32(out, crc32(out.data() + start, out.size() - start));
}

bool writePng(const std::string& path, uint32_t width, uint32_t height,
              const std::vector<uint8_t>& rgba) {
    // Rows of RGB, each after its filter type 0. The alpha of the frame buffer is not shown.
    std::vector<uint8_t> rows;
    rows.reserve((width * 3 + 1) * size_t{height});
    for (uint32_t y = 0; y < height; y++) {
        rows.push_back(0);
        for (uint32_t x = 0; x < width; x++) {
            const uint8_t* pixel = &rgba[(size_t{y} * width + x) * 4];
            rows.insert(rows.end(), pixel, pixel + 3);
        }
    }

    // A zlib stream of stored blocks
    std::vector<uint8_t> zlib = {0x78, 0x01};
    uint32_t a = 1, b = 0;
    for (size_t start = 0; start < rows.size(); start += 0xFFFF) {
        const size_t size = std::min<size_t>(rows.size() - start, 0xFFFF);
        const uint16_t length = static_cast<uint16_t>(size);
        const uint16_t inverse = static_cast<uint16_t>(~length);
        zlib.insert(zlib.end(), {static_cast<uint8_t>(start + size == rows.size()),
                                 static_cast<uint8_t>(length), static_cast<uint8_t>(length >> 8),
                                 static_cast<uint8_t>(inverse), static_cast<uint8_t>(inverse >> 8)});
        zlib.insert(zlib.end(), rows.begin() + start, rows.begin() + start + size);
    }
    for (uint8_t byte : rows) {
        a = (a + byte) % 65521;
        b = (b + a) % 65521;
    }
    append32(zlib, b << 16 | a);

    std::vector<uint8_t> header;
    append32(header, width);
    append32(header, height);
    header.insert(header.end(), {8, 2, 0, 0, 0}); // 8-bit RGB

    std::vector<uint8_t> file = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    appendChunk(file, "IHDR", header);
    appendChunk(file, "IDAT", zlib);
    appendChunk(file, "IEND", {});

    return SDL_SaveFile(path.c_str(), file.data(), file.size()); // unlike fopen, takes UTF-8 on Windows
}

std::string getPath(uint32_t frame) {
    std::string path = settings().path;
    if (settings().numbered) {
        const size_t slash = path.find_last_of("/\\");
        size_t dot = path.rfind('.');
        if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) {
            dot = path.size();
        }
        path.insert(dot, "_" + std::to_string(frame));
    }
    return path;
}

void startCapture(const std::string& path, uint32_t frame) {
    Capture c;
    c.path = path;
    c.frame = frame;
    c.stream = AuroraReadbackCreateStream();
    if (AuroraReadbackCaptureColor(c.stream, 0, &c.width, &c.height) != GX_TRUE) {
        std::fprintf(stderr, "[screenshot] cannot capture frame %u\n", c.frame);
        AuroraReadbackDestroyStream(c.stream);
        return;
    }
    s_captures.push_back(std::move(c));
}

} // namespace

bool willCapture(uint32_t frame) {
    const Settings& s = settings();
    if (s.path.empty()) {
        return false;
    }
    if (s.frames.empty()) {
        return s_nextFrame == 0 && frame >= 300;
    }
    return s_nextFrame < s.frames.size() && frame >= s.frames[s_nextFrame];
}

void setUserDirectory(const std::string& directory) { s_userDirectory = directory; }

const std::string& getUserDirectory() { return s_userDirectory; }

std::string makePath(const char* folder, const char* extension) {
    const std::string directory = s_userDirectory + folder;
    SDL_Time now;
    SDL_DateTime date;
    if (s_userDirectory.empty() || !SDL_CreateDirectory(directory.c_str()) ||
        !SDL_GetCurrentTime(&now) || !SDL_TimeToDateTime(now, &date, true)) {
        return "";
    }
    char name[96];
    std::snprintf(name, sizeof(name), "/tns_%04d-%02d-%02d_%02d-%02d-%02d-%03d.", date.year,
                  date.month, date.day, date.hour, date.minute, date.second,
                  date.nanosecond / 1000000);
    return directory + name + extension;
}

void request() { s_requested = true; }

void captureRequested(uint32_t frame) {
    if (s_requested) {
        s_requested = false;
        const std::string path = makePath("screenshots", "png");
        if (path.empty()) {
            std::fprintf(stderr, "[screenshot] no directory to save to: %s\n", SDL_GetError());
        } else {
            startCapture(path, frame);
        }
    }
}

void capture(uint32_t frame) {
    if (willCapture(frame)) {
        const Settings& s = settings();
        const uint32_t wanted = s.frames.empty() ? frame : s.frames[s_nextFrame];
        s_nextFrame++;
        startCapture(getPath(wanted), wanted);
    }
}

void update() {
    for (size_t i = 0; i < s_captures.size();) {
        const Capture& c = s_captures[i];
        std::vector<uint8_t> rgba(size_t{c.width} * c.height * 4);
        AuroraReadbackDest dest = {0, rgba.data(), static_cast<u32>(rgba.size()), GX_FALSE};
        AuroraReadbackGet(c.stream, &dest, 1);
        if (dest.found != GX_TRUE) {
            i++;
            continue;
        }

        if (writePng(c.path, c.width, c.height, rgba)) {
            std::printf("[screenshot] frame %u: %s, %ux%u\n", c.frame, c.path.c_str(), c.width,
                        c.height);
        } else {
            std::fprintf(stderr, "[screenshot] cannot write %s: %s\n", c.path.c_str(), SDL_GetError());
        }
        AuroraReadbackDestroyStream(c.stream);
        s_captures.erase(s_captures.begin() + i);
    }
}

} // namespace screenshot
} // namespace tns
