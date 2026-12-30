// The pictures of buttons (src/tns/gfx_common/button_glyphs.hpp).

#include "test.hpp"

#include "../src/tns/gfx_common/button_glyphs.hpp"

#include <cstdio>
#include <set>
#include <string>

using namespace tns::button_glyphs;

namespace {

const uint8_t* getPixel(const Picture& picture, float x, float y) {
    const auto column = static_cast<size_t>(x * static_cast<float>(picture.width));
    const auto row = static_cast<size_t>(y * static_cast<float>(picture.height));
    return &picture.rgba[(row * picture.width + column) * 4];
}

bool isEmpty(const Picture& picture, uint32_t column, uint32_t row, uint32_t count) {
    const uint32_t size = picture.width / count;
    for (uint32_t y = row * size; y < (row + 1) * size; y++) {
        for (uint32_t x = column * size; x < (column + 1) * size; x++) {
            if (picture.rgba[(size_t{y} * picture.width + x) * 4] != 0) {
                return false;
            }
        }
    }
    return true;
}

void testSheets() {
    std::set<std::string> names;
    for (size_t i = 0; i < SHEET_COUNT; i++) {
        const Sheet sheet = static_cast<Sheet>(i);
        const char* name = getTextureName(sheet);
        CHECK(names.insert(name).second);
        unsigned width = 0, height = 0;
        CHECK(std::sscanf(name, "tex1_%ux%u_", &width, &height) == 2);
        for (size_t j = 0; j < STYLE_COUNT; j++) {
            const Picture picture = render(sheet, static_cast<Style>(j));
            if (!isReplaced(sheet, static_cast<Style>(j))) {
                CHECK(picture.rgba.empty());
                continue;
            }
            CHECK(picture.rgba.size() == size_t{picture.width} * picture.height * 4);
            // The game's coordinates still fit, and it is sharper
            CHECK(picture.width * height == picture.height * width);
            CHECK(picture.width >= 2 * width);
        }
    }
}

// Cells that the game never draws stay empty, and the others are not.
void testCells() {
    for (size_t j = 0; j < STYLE_COUNT; j++) {
        const Style style = static_cast<Style>(j);
        const Picture hud = render(Sheet::HudGlyphs, style);
        const Picture mask = render(Sheet::PromptMask, style);
        for (uint32_t row = 0; row < 4; row++) {
            for (uint32_t column = 0; column < 4; column++) {
                const bool isUnused = column == 3 && (row == 1 || row == 3);
                CHECK(isEmpty(hud, column, row, 4) == isUnused);
            }
        }
        CHECK(!isEmpty(mask, 0, 0, 4));
        CHECK(isEmpty(mask, 3, 3, 4));
        // The outline ends before the next cell
        CHECK(*getPixel(mask, 0.125f, 0.125f) == 255);
        CHECK(*getPixel(mask, 0.001f, 0.125f) == 0);
        CHECK(*getPixel(mask, 0.249f, 0.125f) == 0);
        // Transparent around the +Control Pad
        const Picture dpad = render(Sheet::HudDpad, style);
        CHECK(getPixel(dpad, 0.02f, 0.02f)[3] == 0);
        CHECK(getPixel(dpad, 0.5f, 0.66f)[3] == 255);
    }
}

void testStyles() {
    for (Sheet sheet : {Sheet::PromptColor, Sheet::HudGlyphs}) {
        std::set<std::vector<uint8_t>> pictures;
        for (size_t j = 0; j < STYLE_COUNT; j++) {
            pictures.insert(render(sheet, static_cast<Style>(j)).rgba);
        }
        CHECK(pictures.size() == STYLE_COUNT);
    }
    // The A of the Classic Controller is the right button, red on the gamepad of an Xbox
    const Picture xbox = render(Sheet::PromptColor, Style::Xbox);
    const uint8_t* pixel = getPixel(xbox, 0.125f, 0.05f);
    CHECK(pixel[0] > 150 && pixel[1] < 100 && pixel[2] < 100);
}

// The letters on the sticks take their colors from the label of the trigger, so both must be at the same place.
void testStickLetters() {
    for (Style style : {Style::Xbox, Style::PlayStation, Style::Switch}) {
        const Picture color = render(Sheet::PromptColor, style);
        const Picture mask = render(Sheet::PromptMask, style);
        const uint32_t size = mask.width / 4;
        for (uint32_t column = 0; column < 2; column++) {
            int bright = 0, dark = 0;
            for (uint32_t i = 0; i < size * size; i++) {
                const uint32_t x = column * size + i % size, y = size + i / size;
                if (mask.rgba[(size_t{y + size} * mask.width + x) * 4] == 255) {
                    const uint8_t value = color.rgba[(size_t{y} * color.width + x) * 4];
                    bright += value > 200;
                    dark += value < 60;
                }
            }
            CHECK(bright > 200 && dark > 200);
        }
    }
    // The game cuts the lower part of the picture of a stick off
    const Picture stick = render(Sheet::Stick, Style::Keyboard);
    CHECK(*getPixel(stick, 0.56f, 0.32f) == 255);
    CHECK(*getPixel(stick, 0.56f, 0.57f) == 0);
}

} // namespace

void tns_tests::testButtonGlyphs() {
    testSheets();
    testCells();
    testStyles();
    testStickLetters();
}
