#include <types.h>
#include <ctype.h>
#include <extras.h>
#include <wchar.h>

int __msl_strnicmp(const char* s1, const char* s2, int n);
char* __msl_itoa(int value, char* str, int radix);

int stricmp(const char* s1, const char* s2) {
    char c1, c2;
    do {
        c1 = tolower(*s1++);
        c2 = tolower(*s2++);
        if(c1 < c2) return -1;
        if(c1 > c2) return 1;
    } while(c1 != 0);
    return 0;
}

// Like strupr: converts the string in place.
char* strupr(char* str) {
    char* p = str;
    while (*p != 0) {
        *p = toupper(*p);
        p++;
    }
    return str;
}

int strncasecmp(const char* s1, const char* s2, int n) {
    return __msl_strnicmp(s1, s2, n);
}

int strcasecmp(const char* s1, const char* s2) {
    char c1, c2;
    do {
        c1 = tolower(*s1++);
        c2 = tolower(*s2++);
        if(c1 < c2) return -1;
        if(c1 > c2) return 1;
    } while(c1 != 0);
    return 0;
}

// Like itoa.
char* itoa(int value, char* str, int radix) {
    return __msl_itoa(value, str, radix);
}

// Turns the string around, like _wcsrev. Only inlined in the game; descriptive name.
static inline wchar_t* wide_reverse(wchar_t* str) {
    int i;
    int j;
    wchar_t tmp;

    for(i = 0, j = wcslen(str) - 1; i < j; i++, j--) {
        tmp = str[i];
        str[i] = str[j];
        str[j] = tmp;
    }
    return str;
}

// itoa for wide strings.
wchar_t* itow(int value, wchar_t* str, int radix) {
    int neg = 0;
    int len = 0;
    int digit;
    unsigned int num;

    if(value < 0) {
        value = -value;
        neg = 1;
    }

    num = (unsigned int)value;
    do {
        digit = num % radix;
        if(digit > 9) {
            str[len++] = (wchar_t)(digit + L'A' - 10);
        } else {
            str[len++] = (wchar_t)(digit + L'0');
        }
        num /= radix;
    } while(num != 0);

    if(neg) {
        str[len] = L'-';
        len++;
    }
    str[len] = L'\0';

    wide_reverse(str);
    return str;
}
