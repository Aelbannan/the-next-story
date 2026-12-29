// swprintf for wide characters. The name of the file is descriptive, that of atn::swprintf is in LastWorld_tools.rso.
#include "atn/StringUtil.h"

#include <extras.h>
#include <math.h>
#include <stdarg.h>
#include <string.h>
#include <wchar.h>

#include "atn/File.h"

wchar_t* PadNumber(wchar_t* spec, wchar_t* text);    // 0x800DD1EC, name descriptive
wchar_t* PadDecimal(wchar_t* spec, wchar_t* text);   // 0x800DD2A8, name descriptive

namespace {

// The languages 2 to 5 write a comma. Inlined in PadDecimal and atn::swprintf, the name is descriptive.
inline int GetDecimalPoint() {
    int language = atn::GetLangType();
    if (language >= 2 && language <= 5) {
        return L',';
    }
    return L'.';
}

}  // namespace

// Fills a number up to the width that the format gives. The result replaces the text of the width.
wchar_t* PadNumber(wchar_t* spec, wchar_t* text) {
    int length = wcslen(text);
    int width = atn::atoi(spec);
    if (width > length) {
        bool isZero = spec[0] == L'0';
        int count = width - length;
        for (int i = 0; i < count; i++) {
            if (isZero) {
                spec[i] = L'0';
            } else {
                spec[i] = L' ';
            }
        }
        spec[count] = 0;
        wcscat(spec, text);
        text = spec;
    }
    return text;
}

// The same for a number with a decimal point: the format gives the width in front of the point and the number of
// digits behind it.
wchar_t* PadDecimal(wchar_t* spec, wchar_t* text) {
    int point = GetDecimalPoint();
    int wholeLength = wcslen(text);
    wchar_t* value = wcschr(text, point);
    if (value != 0) {
        wholeLength -= wcslen(value);
    }
    int valueLength = value != 0 ? wcslen(value + 1) : 0;
    wchar_t* precisionText = wcschr(spec, L'.');
    int precision = precisionText != 0 ? atn::atoi(precisionText + 1) : 5;
    int width = spec[0] != L'.' ? atn::atoi(spec) : wholeLength;
    if (precision < valueLength) {
        bool isZero = spec[0] == L'0';
        int count = width - wholeLength;
        for (int i = 0; i < count; i++) {
            if (isZero) {
                spec[i] = L'0';
            } else {
                spec[i] = L' ';
            }
        }
        // BUG: count is negative if the number is wider than the width, also with "%0.2f", and this writes ahead of
        // spec.
        spec[count] = 0;
        wcscat(spec, text);
        spec[wcslen(text) - (valueLength - precision)] = 0;
        text = spec;
    }
    return text;
}

// The separate pointers specEnd and wholeText follow the public decompilation of the European version
// (TheSoraHD/TheLastStoryDecomp, CC0).
int atn::swprintf(wchar_t* buffer, const wchar_t* format, ...) {
    va_list args;
    va_start(args, format);
    wchar_t number[64];
    wchar_t spec[64];
    wchar_t* digits;
    int value;
    wchar_t* wholeText;
    wchar_t* text;
    wchar_t* specEnd;
    const wchar_t* in = format;
    wchar_t* out = buffer;
    int hasPlus;
    int hasSpace;
    int specLength;
    while (*in != 0) {
        if (*in != L'%') {
            *out++ = *in++;
            continue;
        }
        specEnd = spec;
        text = 0;
        hasPlus = 0;
        hasSpace = 0;
        specLength = 0;
        in++;
        while (text == 0) {
            wchar_t c = *in;
            switch (c) {
                case L'%':
                    number[0] = L'%';
                    number[1] = 0;
                    text = number;
                    break;
                case L's':
                    text = va_arg(args, wchar_t*);
                    break;
                case L'c':
                    number[0] = va_arg(args, wchar_t);
                    number[1] = 0;
                    text = number;
                    break;
                case L'b': {
                    digits = itow(va_arg(args, int), number, 2);
                    text = digits;
                    if (specLength > 0) {
                        text = PadNumber(spec, digits);
                    }
                    break;
                }
                case L'o': {
                    digits = itow(va_arg(args, int), number, 8);
                    text = digits;
                    if (specLength > 0) {
                        text = PadNumber(spec, digits);
                    }
                    break;
                }
                case L'x': {
                    digits = itow(va_arg(args, int), number, 16);
                    text = digits;
                    if (specLength > 0) {
                        text = PadNumber(spec, digits);
                    }
                    break;
                }
                case L'd': {
                    value = va_arg(args, int);
                    digits = itow(value, number, 10);
                    text = digits;
                    if (specLength > 0) {
                        memcpy(number, PadNumber(spec, digits), sizeof(number));
                        text = number;
                    }
                    if ((hasPlus || hasSpace) && value >= 0) {
                        memmove(&number[1], &number[0], sizeof(number) - sizeof(number[0]));
                        number[0] = hasPlus ? L'+' : L' ';
                        hasPlus = 0;
                        hasSpace = 0;
                    }
                    break;
                }
                case L'f': {
                    float real = va_arg(args, double);
                    int whole = real;
                    value = fabsf((real - whole) * 10000000.0f);
                    if (value > 0) {
                        value += 5;
                    }
                    wholeText = itow(whole, number, 10);
                    int length = wcslen(wholeText);
                    wholeText[length] = GetDecimalPoint();
                    // BUG: the zeros behind the point are lost (1.05 gives 1.5), and so is the sign of -0.5.
                    itow(value, &wholeText[length + 1], 10);
                    digits = number;
                    text = digits;
                    if (specLength > 0) {
                        text = PadDecimal(spec, digits);
                    }
                    break;
                }
                case L'0':
                case L'1':
                case L'2':
                case L'3':
                case L'4':
                case L'5':
                case L'6':
                case L'7':
                case L'8':
                case L'9':
                case L'.':
                    spec[specLength++] = c;
                    *++specEnd = 0;
                    in++;
                    break;
                case L'+':
                    if (in[-1] == L'%') {
                        hasPlus = 1;
                    }
                    in++;
                    break;
                case L' ':
                    if (in[-1] == L'%') {
                        hasSpace = 1;
                    }
                    in++;
                    break;
                default:
                    number[0] = 0;
                    text = number;
                    break;
            }
        }
        in++;
        while (*text != 0) {
            *out++ = *text++;
        }
    }
    *out = 0;
    va_end(args);
    return out - buffer;
}

int atn::FormatStrings(wchar_t* buffer, const wchar_t* format, int count, ...) {
    va_list args;
    va_start(args, count);
    wchar_t special[64];
    const wchar_t* strings[32];
    for (int i = 0; i < count; i++) {
        strings[i] = va_arg(args, const wchar_t*);
    }
    va_end(args);
    wchar_t* out = buffer;
    while (*format != 0) {
        if (*format != L'%') {
            *out++ = *format++;
            continue;
        }
        const wchar_t* text = 0;
        format++;
        while (text == 0) {
            switch (*format) {
                case L'%':
                    special[0] = L'%';
                    special[1] = 0;
                    text = special;
                    break;
                case L's':
                    format++;
                    text = strings[*format - L'0'];
                    break;
                default:
                    special[0] = 0;
                    text = special;
                    break;
            }
        }
        format++;
        while (*text != 0) {
            *out++ = *text++;
        }
    }
    *out = 0;
    return out - buffer;
}
