#include "atn/WordWrap.h"

#include "atn/Font.h"
#include "atn/LineBreak.h"

std::wstring WrapText(const wchar_t* text, float width, float size, bool proportional, int lang, float spacing,
                      atn::WordWrapWidthCallback callback, bool oneCharacter) {
    std::wstring result;
    const wchar_t* line = text;
    const wchar_t* next = text;
    float x = 0.0f;
    do {
        wchar_t c = *next++;
        if (c == 0) {
            break;
        }
        if (c == L'\r') {
            continue;
        }
        if (c == L'\n') {
            int end = next - text;
            for (int i = line - text; i < end; i++) {
                result += text[i];
            }
            line = next;
            x = 0.0f;
        } else if (c == L'\\' && *next == L'n') {
            int end = next - text;
            for (int i = line - text; i < end; i++) {
                if (i == end - 1) {
                    result += L'\n';
                } else {
                    result += text[i];
                }
            }
            next++;
            line = next;
            x = 0.0f;
        } else {
            if (callback != 0) {
                float charWidth = callback(c, &next, size);
                if (charWidth < 0.0f) {
                    charWidth = atn::Font::instance_->GetFontSizeUnicode(size, c, proportional, lang);
                }
                x += charWidth;
            } else {
                x += atn::Font::instance_->GetFontSizeUnicode(size, c, proportional, lang);
            }
            x += spacing;
            if (x > width) {
                if (!oneCharacter) {
                    const wchar_t* current = next - 1;
                    while (--next > line) {
                        if (CanBreakLine(next, line)) {
                            break;
                        }
                        if (*next == L' ' && next[-1] == L'.') {
                            break;
                        }
                    }
                    if (next <= line) {
                        if (current > line) {
                            // BUG: one character too early. If only one stands in front of it, the line is empty and
                            // this never ends.
                            next = current - 1;
                        } else {
                            next = current;
                        }
                    }
                } else {
                    next--;
                    if (!CanBreakLine(next, line)) {
                        next++;
                    }
                }
                int end = next - text;
                for (int i = line - text; i < end; i++) {
                    result += text[i];
                }
                result += L'\n';
                next = FindNextLine(next);
                line = next;
                x = 0.0f;
            }
        }
    } while (next != 0);
    if (line != 0) {
        result += line;
    }
    return result;
}

void WrapTextLines(std::vector<std::wstring>& lines, const wchar_t* text, float width, float size, bool proportional,
                   int lang, float spacing, atn::WordWrapWidthCallback callback) {
    std::wstring wrapped = WrapText(text, width, size, proportional, lang, spacing, callback, false);
    std::wstring::size_type start = 0;
    for (;;) {
        std::wstring::size_type end = wrapped.find(L'\n', start);
        if (end == std::wstring::npos) {
            break;
        }
        lines.push_back(wrapped.substr(start, end - start));
        start = end + 1;
    }
    lines.push_back(wrapped.substr(start));
}
