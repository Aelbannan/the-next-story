// The font in the ROM of the console (OSFont.h).
//
// The PC does not have that ROM. The font here has the metrics of the real one
// and only blank glyphs: its users read the header without checking whether
// OSInitFont failed, so it has to succeed.

#include "os_internal.hpp"

#include <cstring>

namespace {

constexpr u16 CELL_SIZE = 24;
constexpr u16 SHEET_SIZE = 512; // texels, 4 bits each
constexpr u32 SHEET_BYTES = SHEET_SIZE * SHEET_SIZE / 2;
constexpr u8 BLANK_WIDTH = 12;
constexpr u32 FORMAT_I4 = 0;

// Size of the buffer that ErrorManager allocates for OSInitFont
constexpr u32 FONT_SIZE = 288 + SHEET_BYTES;

OSFontHeader* sFont;

} // namespace

extern "C" {

// The game is the North American version, whose consoles have the ANSI font.
u16 OSGetFontEncode(void) { return OS_FONT_ENCODE_ANSI; }

BOOL OSInitFont(OSFontHeader* font) {
    constexpr u32 sheetOfs = FONT_SIZE - SHEET_BYTES;

    std::memset(font, 0, FONT_SIZE);
    font->firstChar = 0x20;
    font->lastChar = 0xFF;
    font->invalidChar = 0x20;
    font->ascent = CELL_SIZE;
    font->width = CELL_SIZE;
    font->leading = CELL_SIZE;
    font->cellWidth = CELL_SIZE;
    font->cellHeight = CELL_SIZE;
    font->sheetSize = SHEET_BYTES;
    font->sheetFormat = FORMAT_I4;
    font->sheetNumCol = SHEET_SIZE / CELL_SIZE;
    font->sheetNumRow = SHEET_SIZE / CELL_SIZE;
    font->sheetWidth = SHEET_SIZE;
    font->sheetHeight = SHEET_SIZE;
    font->widthTableOfs = sizeof(OSFontHeader);
    font->sheetImageOfs = sheetOfs;
    font->sheetFullSize = SHEET_BYTES;
    std::memset(reinterpret_cast<u8*>(font) + font->widthTableOfs, BLANK_WIDTH,
                sheetOfs - font->widthTableOfs);

    sFont = font;
    OSReport("[OS] no ROM font: its text will be blank\n");
    return TRUE;
}

const char* OSGetFontWidth(const char* str, u32* widthOut) {
    if (widthOut != nullptr) {
        *widthOut = BLANK_WIDTH;
    }
    return *str != 0 ? str + 1 : str;
}

const char* OSGetFontTexture(const char* str, void** texOut, u32* xOut,
                             u32* yOut, u32* widthOut) {
    *texOut = sFont != nullptr
                  ? reinterpret_cast<u8*>(sFont) + sFont->sheetImageOfs
                  : nullptr;
    *xOut = 0;
    *yOut = 0;
    return OSGetFontWidth(str, widthOut);
}

} // extern "C"
