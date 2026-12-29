/**
 * Functions of the MSL header <extras.h> that are not in the C standard.
 */

#ifndef TNS_PLATFORM_EXTRAS_H
#define TNS_PLATFORM_EXTRAS_H

#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#if defined(_WIN32)

// The native headers already declare stricmp, strupr and itoa. No macros here: they would rename atn::strupr and atn::itoa.
static inline wchar_t* itow(int value, wchar_t* str, int radix) {
    return _itow(value, str, radix);
}

#else

#include <ctype.h>
#include <strings.h>

static inline int stricmp(const char* a, const char* b) {
    return strcasecmp(a, b);
}

static inline char* strupr(char* str) {
    char* p;
    for (p = str; *p != '\0'; p++) {
        *p = (char)toupper((unsigned char)*p);
    }
    return str;
}

// Digits of a number, from the last to the first. Only the radix 10 has negative numbers. None for an invalid radix.
static inline int __tns_digits(int value, char* digits, int radix) {
    if (radix < 2 || radix > 36) return 0;
    int negative = radix == 10 && value < 0;
    unsigned int rest = negative ? 0u - (unsigned int)value : (unsigned int)value;
    int count = 0;
    do {
        digits[count++] = "0123456789abcdefghijklmnopqrstuvwxyz"[rest % (unsigned int)radix];
        rest /= (unsigned int)radix;
    } while (rest != 0);
    if (negative) {
        digits[count++] = '-';
    }
    return count;
}

static inline char* itoa(int value, char* str, int radix) {
    char digits[33];
    int count = __tns_digits(value, digits, radix);
    int i;
    for (i = 0; i < count; i++) {
        str[i] = digits[count - 1 - i];
    }
    str[count] = '\0';
    return str;
}

static inline wchar_t* itow(int value, wchar_t* str, int radix) {
    char digits[33];
    int count = __tns_digits(value, digits, radix);
    int i;
    for (i = 0; i < count; i++) {
        str[i] = (wchar_t)digits[count - 1 - i];
    }
    str[count] = L'\0';
    return str;
}

#endif

#endif
