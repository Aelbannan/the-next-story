#include "revoex/NHTTPPrivate.h"
#include <string.h>

// Text and memory helpers of the NHTTP library.

// 0x8069C7B0
void NHTTPi_memcpy(char* dst, const char* src, u32 size) {
    memcpy(dst, src, size);
}

// 0x8069C7B4
int NHTTPi_strlen(const char* text) {
    return strlen(text);
}

// 0x8069C7B8
int NHTTPi_strcmp(const char* a, const char* b) {
    return strcmp(a, b);
}

// 0x8069C7BC
void NHTTPi_memclr(char* dst, u32 size) {
    memset(dst, 0, size);
}

// 0x8069C7C8: compares without case, 0 if the texts are the same
int NHTTPi_strnicmp(const char* a, const char* b, int length) {
    while (length > 0) {
        int c1 = *a++;
        int c2 = *b++;

        if (c1 == 0 || c2 == 0) {
            if (c1 == 0 && c2 == 0) {
                length = 0;
                break;
            }
        }
        if ((c2 >= 'A') & (c2 <= 'Z')) {
            c2 += 'a' - 'A';
        }
        if ((c1 >= 'A') & (c1 <= 'Z')) {
            c1 += 'a' - 'A';
        }
        if (c1 != c2) {
            break;
        }
        length--;
    }
    return length;
}

// 0x8069C894: length of the URL encoded text
int NHTTPi_getUrlEncodedSize(const char* text) {
    int length = 0;
    char c = *text++;

    while (c != 0) {
        if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == ' ') {
            length++;
        } else {
            length += 3;
        }
        c = *text++;
    }
    return length;
}

// 0x8069C904: length of the URL encoded data
int NHTTPi_getUrlEncodedSize2(const char* data, int size) {
    int length = 0;
    char c = *data++;
    int i;

    for (i = 0; i < size; i++) {
        if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == ' ') {
            length++;
        } else {
            length += 3;
        }
        c = *data++;
    }
    return length;
}

// 0x8069C978: writes one URL encoded character
int NHTTPi_encodeUrlChar(char* dst, char c) {
    int high;
    int low;

    if (c == ' ') {
        *dst = '+';
        return 1;
    }
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) {
        *dst = c;
        return 1;
    }
    high = (c >> 4) & 0xF;
    low = c & 0xF;
    dst[0] = '%';
    dst[1] = high < 10 ? high + '0' : high + 'A' - 10;
    dst[2] = low < 10 ? low + '0' : low + 'A' - 10;
    return 3;
}

// 0x8069CA18: reads a hexadecimal number
int NHTTPi_strToHex(const char* text, int length) {
    int value;
    BOOL hasDigit;
    char c;
    int i;

    if (length > 8) {
        return -1;
    }
    if ((length == 8) & (*text > '7')) {
        return -1;
    }
    value = 0;
    hasDigit = FALSE;
    for (i = 0; i < length; i++, text++) {
        c = TO_LOWER(*text);
        if (c >= '0' && c <= '9') {
            hasDigit = TRUE;
            value = value * 16 + c - '0';
        } else if (c >= 'a' && c <= 'f') {
            hasDigit = TRUE;
            value = value * 16 + c - ('a' - 10);
        } else if (hasDigit && (c == ' ' || c == 0)) {
            break;
        } else if (hasDigit || c != ' ') {
            return -1;
        }
    }
    return value;
}

// 0x8069CB3C: reads a decimal number
int NHTTPi_strToInt(const char* text, int length) {
    int value;
    BOOL hasDigit;
    int i;

    if (length > 10) {
        return -1;
    }
    value = 0;
    hasDigit = FALSE;
    for (i = 0; i < length; i++, text++) {
        char c = *text;

        if (hasDigit && (c == ' ' || c == 0)) {
            break;
        }
        if (hasDigit || c != ' ') {
            int last;

            if (c < '0' || c > '9') {
                return -1;
            }
            last = value;
            hasDigit = TRUE;
            value = value * 10 + c - '0';
            if (last > value) {
                return -1;
            }
        }
    }
    return value;
}

// 0x8069CBDC: writes a decimal number, returns its length
int NHTTPi_intToStr(char* dst, u32 value) {
    const u32 units[] = {1000000000, 100000000, 10000000, 1000000, 100000, 10000, 1000, 100, 10};
    int i;
    BOOL hasDigit;
    int length;

    length = 0;
    hasDigit = FALSE;

    for (i = 0; i < 9; i++) {
        if (value >= units[i]) {
            int digit = value / units[i];

            value %= units[i];
            dst[length] = digit + '0';
            hasDigit = TRUE;
            length++;
        } else if (hasDigit) {
            dst[length] = '0';
            length++;
        }
    }
    dst[length] = value + '0';
    return length + 1;
}

// 0x8069CD58: compares two names without case up to a space
int NHTTPi_compareToken(const char* a, const char* b) {
    while (TO_LOWER(*a) == TO_LOWER(*b)) {
        if (*a == 0 || *a == ' ') {
            return 0;
        }
        a++;
        b++;
    }
    return -1;
}

// 0x8069CE0C: reads a decimal number and skips other characters
int NHTTPi_strtonum(const char* text, u32 length) {
    char c;
    int value;
    int digits;

    digits = 0;
    value = 0;
    for (; length != 0; length--, text++) {
        c = *text;

        if (c != ' ') {
            if ((c >= '0') & (c <= '9')) {
                digits++;
                value = value * 10 + c - '0';
                if (digits > 9) {
                    return -1;
                }
            }
        }
    }
    return digits != 0 ? value : -1;
}

// 0x8069CE9C: 0 if the data contains the pattern
int NHTTPi_memfind(const char* data, int length, const char* pattern, int patternLength) {
    int i;
    int j;

    if (length < patternLength) {
        return -1;
    }
    for (i = 0; i < length - patternLength + 1; i++) {
        if (pattern[0] == data[i]) {
            const char* s = &data[i];

            for (j = 1; j < patternLength; j++) {
                if (s[j] != pattern[j]) {
                    break;
                }
            }
            if (j == patternLength) {
                return 0;
            }
        }
    }
    return -1;
}

// 0x8069CF48: Base64, returns the length
int NHTTPi_Base64Encode(char* dst, const char* src) {
    const char* table = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    char* out = dst;
    int length = strlen(src);
    int i;

    for (i = 0; i < length; i += 3) {
        out[0] = table[src[0] >> 2];
        out[1] = table[((src[0] & 3) << 4) + (src[1] >> 4)];
        out[2] = table[((src[1] & 0xF) << 2) + (src[2] >> 6)];
        out[3] = table[src[2] & 0x3F];
        src += 3;
        out += 4;
    }
    if (i == length + 1) {
        out[-1] = '=';
    } else if (i == length + 2) {
        out[-2] = '=';
        out[-1] = '=';
    }
    *out = 0;
    return strlen(dst);
}
