// The movie decoder: a small picture and sound made here, and movies of the disc.

#include "test.hpp"

#include <types.h>

#include <THP.h>

#include "tns/endian.hpp"

#include <revolution/DVD.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

namespace {

void putBits(std::vector<u8>& out, int& used, u32 value, int count) {
    for (int i = count - 1; i >= 0; i--) {
        if (used % 8 == 0) {
            out.push_back(0);
        }
        out.back() |= (value >> i & 1) << (7 - used % 8);
        used++;
    }
}

// 32x16 pixels: the left half has one brightness, the right one a cosine from left to right in each block
std::vector<u8> makePicture() {
    std::vector<u8> file = {0xFF, 0xD8, 0xFF, 0xDB, 0, 67, 0};
    file.insert(file.end(), 64, 1); // all steps are 1
    const u8 frame[] = {0xFF, 0xC0, 0, 17, 8, 0, 16, 0, 32, 3, 1, 0x22, 0, 2, 0x11, 0, 3, 0x11, 0};
    file.insert(file.end(), std::begin(frame), std::end(frame));
    // DC: sizes 0 and 9 with the codes 0 and 10; AC: end 0, size 8 without a gap 10
    const u8 dc[] = {0xFF, 0xC4, 0, 21, 0x00, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 9};
    const u8 ac[] = {0xFF, 0xC4, 0, 21, 0x10, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8};
    file.insert(file.end(), std::begin(dc), std::end(dc));
    file.insert(file.end(), std::begin(ac), std::end(ac));
    const u8 scan[] = {0xFF, 0xDA, 0, 12, 3, 1, 0, 2, 0, 3, 0, 0, 63, 0};
    file.insert(file.end(), std::begin(scan), std::end(scan));

    int used = 0;
    const auto flat = [&](int dcStep) {
        if (dcStep == 0) {
            putBits(file, used, 0, 1);
        } else {
            putBits(file, used, 2, 2);
            putBits(file, used, dcStep > 0 ? dcStep : dcStep + 511, 9);
        }
    };
    flat(400); // 128 + 400 / 8
    putBits(file, used, 0, 1);
    for (int i = 0; i < 3; i++) {
        flat(0);
        putBits(file, used, 0, 1);
    }
    flat(-256); // U: 96
    putBits(file, used, 0, 1);
    flat(256); // V: 160
    putBits(file, used, 0, 1);
    for (int i = 0; i < 4; i++) {
        flat(i == 0 ? -400 : 0);
        putBits(file, used, 2, 2);
        putBits(file, used, 200, 8); // the first wave in x: 200
        putBits(file, used, 0, 1);
    }
    for (int i = 0; i < 2; i++) {
        flat(0);
        putBits(file, used, 0, 1);
    }
    file.insert(file.end(), 16, 0);
    return file;
}

void testPicture() {
    std::vector<u8> file = makePicture();
    std::vector<u8> y(32 * 16 + 1, 0xEE), u(16 * 8 + 1, 0xEE), v(16 * 8 + 1, 0xEE), work(THP_WORK_SIZE);
    CHECK(THPVideoDecode(file.data(), y.data(), u.data(), v.data(), work.data()) == 0);
    bool isRight = true;
    for (int line = 0; line < 16; line++) {
        for (int x = 0; x < 32; x++) {
            const int value = y[(line / 4 * 4 + x / 8) * 32 + line % 4 * 8 + x % 8];
            const double wave = 200 / 8.0 * std::sqrt(2.0) * std::cos((2 * (x % 8) + 1) * 3.14159265358979 / 16);
            const double expected = x < 16 ? 178.0 : 128.0 + wave;
            isRight = isRight && std::fabs(value + 0.5 - expected) <= 0.51 + (x < 16 ? 0.0 : 0.01);
        }
    }
    CHECK(isRight);
    CHECK(std::all_of(u.begin(), u.end() - 1, [](u8 value) { return value == 96; }));
    CHECK(std::all_of(v.begin(), v.end() - 1, [](u8 value) { return value == 160; }));
    CHECK(y.back() == 0xEE && u.back() == 0xEE && v.back() == 0xEE);

    file[2] = 0;
    CHECK(THPVideoDecode(file.data(), y.data(), u.data(), v.data(), work.data()) == 3);
    CHECK(THPVideoDecode(nullptr, y.data(), u.data(), v.data(), work.data()) == 25);
}

// Files that would make the decoder write or read outside of its buffers
void testBadPictures() {
    const std::vector<u8> right = makePicture();
    const u8 frameMarker[] = {0xFF, 0xC0};
    const u8 scanMarker[] = {0xFF, 0xDA};
    const size_t frame =
        std::search(right.begin(), right.end(), std::begin(frameMarker), std::end(frameMarker)) - right.begin();
    const size_t scan =
        std::search(right.begin(), right.end(), std::begin(scanMarker), std::end(scanMarker)) - right.begin();

    const auto isRejected = [](std::vector<u8> file) {
        std::vector<u8> y(32 * 16, 0xEE), u(16 * 8, 0xEE), v(16 * 8, 0xEE), work(THP_WORK_SIZE);
        const auto isUntouched = [](const std::vector<u8>& tiles) {
            return std::all_of(tiles.begin(), tiles.end(), [](u8 value) { return value == 0xEE; });
        };
        return THPVideoDecode(file.data(), y.data(), u.data(), v.data(), work.data()) == 3 && isUntouched(y) &&
               isUntouched(u) && isUntouched(v);
    };
    const auto withByte = [&](size_t at, u8 value) {
        std::vector<u8> file = right;
        file[at] = value;
        return file;
    };
    const size_t height = frame + 6;
    const size_t width = frame + 8;
    CHECK(isRejected(withByte(height, 0)));
    CHECK(isRejected(withByte(width, 0)));
    for (u8 value : {1, 4, 14, 15}) {
        CHECK(isRejected(withByte(height, value)));
    }
    CHECK(isRejected(withByte(width, 24)));

    std::vector<u8> noFrame = right;
    noFrame.erase(noFrame.begin() + frame, noFrame.begin() + frame + 19);
    CHECK(isRejected(noFrame));

    // Not a baseline picture
    CHECK(isRejected(withByte(scan + 11, 1)));
    CHECK(isRejected(withByte(scan + 12, 62)));
    CHECK(isRejected(withByte(scan + 13, 1)));
    std::vector<u8> shortScan = withByte(scan + 3, 9);
    shortScan.erase(shortScan.begin() + scan + 11, shortScan.begin() + scan + 14);
    CHECK(isRejected(shortScan));

    // A coefficient of 11 bits: the symbol of the AC table is the last byte before the scan.
    std::vector<u8> tooLarge = withByte(scan - 1, 11);
    std::vector<u8> y(32 * 16), u(16 * 8), v(16 * 8), work(THP_WORK_SIZE);
    CHECK(THPVideoDecode(tooLarge.data(), y.data(), u.data(), v.data(), work.data()) == 3);

    // A height of 8 is in the format: the lower half of the blocks is left out.
    std::vector<u8> low = withByte(height, 8);
    std::fill(y.begin(), y.end(), 0xEE);
    std::fill(u.begin(), u.end(), 0xEE);
    CHECK(THPVideoDecode(low.data(), y.data(), u.data(), v.data(), work.data()) == 0);
    CHECK(y[32 * 8 - 1] != 0xEE && std::all_of(y.begin() + 32 * 8, y.end(), [](u8 value) { return value == 0xEE; }));
    CHECK(u[16 * 4 - 1] == 96 && std::all_of(u.begin() + 16 * 4, u.end(), [](u8 value) { return value == 0xEE; }));
}

void testSound() {
    std::vector<u8> frame(0x50 + 2 * 16);
    frame[3] = 16; // distance of the right channel
    frame[7] = 15; // samples
    // Left: filter 1 repeats the last sample and adds; right: no filter
    frame[0x08 + 4] = 0x08;       // 1.0
    frame[0x48] = 0x01;           // 256
    frame[0x50] = 0x14;           // filter 1, times 16
    frame[0x51] = 0x1F;           // +1, -1
    frame[0x58] = 0x00;           // the next group: filter 0
    frame[0x59] = 0x70;
    frame[0x60] = 0x0C;           // times 4096
    frame[0x61] = 0x78;           // 7, -8
    s16 out[30];
    CHECK(THPAudioDecode(out, frame.data(), 0) == 15);
    CHECK(out[1] == 272 && out[3] == 256 && out[27] == 256 && out[29] == 7);
    CHECK(out[0] == 28672 && out[2] == -32768 && out[4] == 0);
    CHECK(THPAudioDecode(out, frame.data(), 1) == 15);
    CHECK(out[0] == 28672 && out[1] == -32768 && out[15] == 272 && out[29] == 7);

    std::fill(std::begin(out), std::end(out), static_cast<s16>(1234));
    frame[0] = 0x80; // the right channel before the frame
    CHECK(THPAudioDecode(out, frame.data(), 0) == 0);
    frame[0] = 0;
    frame[7] = 0; // no samples
    CHECK(THPAudioDecode(out, frame.data(), 0) == 0);
    CHECK(std::all_of(std::begin(out), std::end(out), [](s16 value) { return value == 1234; }));
}

} // namespace

void tns_tests::testThp() {
    testPicture();
    testBadPictures();
    testSound();
}

void tns_tests::testMovie(const char* path) {
    static bool sInitialized = false;
    if (!sInitialized) {
        DVDInit();
        sInitialized = true;
    }
    const s32 entry = DVDConvertPathToEntrynum(path);
    DVDDir dir;
    if (entry >= 0 && DVDFastOpenDir(entry, &dir)) {
        DVDDirEntry child;
        while (DVDReadDir(&dir, &child)) {
            const std::string name = std::string(path) + (path[std::strlen(path) - 1] == '/' ? "" : "/") + child.name;
            const bool isMovie = name.size() > 4 && name.compare(name.size() - 4, 4, ".thp") == 0;
            if (child.isDir || isMovie) {
                testMovie(name.c_str());
            }
        }
        return;
    }

    DVDFileInfo info;
    const bool isOpen = DVDOpen(path, &info);
    CHECK(isOpen);
    if (!isOpen) {
        std::printf("no file '%s'\n", path);
        return;
    }
    std::vector<u8> file((info.length + 31) / 32 * 32 + 32);
    CHECK(DVDReadPrio(&info, file.data(), static_cast<s32>((info.length + 31) / 32 * 32), 0, 2) >= 0);
    DVDClose(&info);

    const auto at = [&](size_t offset) { return tns::be_load<u32>(&file[offset]); };
    const u32 frameNum = at(0x14);
    const u32 compInfo = at(0x20);
    const u32 compNum = at(compInfo);
    const u32 width = at(compInfo + 0x14);
    const u32 height = at(compInfo + 0x18);
    const bool hasSound = compNum > 1;
    std::printf("%s: %ux%u, %u frames, %.2f fps", path, width, height, frameNum, tns::be_load<f32>(&file[0x10]));
    if (hasSound) {
        std::printf(", %u channels, %u Hz, %u tracks", at(compInfo + 0x20), at(compInfo + 0x24), at(compInfo + 0x2C));
    }
    std::printf("\n");

    std::vector<u8> y(width * height), u(width * height / 4), v(width * height / 4), work(THP_WORK_SIZE);
    std::vector<s16> sound(at(0x0C) * 2 + 2);
    u32 offset = at(0x28);
    u32 size = at(0x18);
    int minY = 255, maxY = 0, peak = 0, errors = 0;
    double sumY = 0;
    u64 samples = 0, loud = 0;
    const auto start = std::chrono::steady_clock::now();
    for (u32 i = 0; i < frameNum; i++) {
        const u8* sizes = &file[offset + 8];
        u8* data = &file[offset + 8 + compNum * 4];
        if (THPVideoDecode(data, y.data(), u.data(), v.data(), work.data()) != 0) {
            errors++;
        }
        const auto range = std::minmax_element(y.begin(), y.end());
        minY = std::min<int>(minY, *range.first);
        maxY = std::max<int>(maxY, *range.second);
        u64 sum = 0;
        for (u8 value : y) {
            sum += value;
        }
        sumY += static_cast<double>(sum) / y.size();
        if (hasSound) {
            const u32 count = THPAudioDecode(sound.data(), data + tns::be_load<u32>(sizes), 0);
            samples += count;
            for (u32 j = 0; j < count * 2; j++) {
                peak = std::max(peak, std::abs(static_cast<int>(sound[j])));
                loud += sound[j] != 0;
            }
        }
        const u32 next = at(offset);
        CHECK(size > 0 && size <= at(0x08)); // THPSimple refuses larger ones
        offset += size;
        size = next;
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::printf("  Y %d to %d, mean %.1f; %llu samples, %.0f%% not 0, peak %d; %d errors, %.2f ms a frame\n", minY, maxY,
                sumY / frameNum, static_cast<unsigned long long>(samples),
                samples != 0 ? 50.0 * static_cast<double>(loud) / static_cast<double>(samples) : 0.0, peak, errors,
                ms / frameNum);
    CHECK(errors == 0);
    CHECK(maxY - minY > 32);
    CHECK(!hasSound || peak > 0);
}
