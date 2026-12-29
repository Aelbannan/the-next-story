#include "PowerPC_EABI_Support/MSL_C/MSL_Common/wstring.h"
#include <string.h>

size_t wcslen(const wchar_t* str) {
    size_t len = -1;
    wchar_t* p = (wchar_t*)str - 1;
    do {
        len++;
    } while(*++p);
    return len;
}

//not present in the retail binary; kept commented out for reference
//void wcsnlen_s(){
//}

wchar_t* wcscpy(wchar_t* dest, const wchar_t* src) {
    const wchar_t* p = src - 1;
    wchar_t* q = dest - 1;
    while(*++q = *++p)
        ;
    return dest;
}

//not present in the retail binary; kept commented out for reference
//void wcscpy_s(){
//}

wchar_t* wcsncpy(wchar_t* dest, const wchar_t* src, size_t num) {
    const wchar_t* p = (const wchar_t*)src - 1;
    wchar_t* q = (wchar_t*)dest - 1;
    wchar_t zero = 0;

    num++;

    while(--num) {
        if(!(*++q = *++p)) {
            while(--num) {
                *++q = 0;
            }

            break;
        }
    }

    return dest;
}

//not present in the retail binary; kept commented out for reference
//void wcsncpy_s(){
//}

wchar_t* wcscat(wchar_t* dest, const wchar_t* src) {
    const wchar_t* p = src - 1;
    wchar_t* q = dest - 1;

    while(*++q)
        ;

    q--;

    while(*++q = *++p)
        ;

    return dest;
}

//void wcscat_s(){
//}

//void wcsncat(){
//}

//void wcsncat_s(){
//}

int wcscmp(const wchar_t* str1, const wchar_t* str2) {
    const wchar_t* p1 = str1 - 1;
    const wchar_t* p2 = str2 - 1;
    wchar_t c1, c2;
    while((c1 = *++p1) == (c2 = *++p2)) {
        if(c1 == 0) return 0;
    }
    return (int)c1 - (int)c2;
}

int wcsncmp(const wchar_t* str1, const wchar_t* str2, size_t num) {
    const wchar_t* p1 = str1 - 1;
    const wchar_t* p2 = str2 - 1;
    wchar_t c1, c2;

    num++;

    while(--num)
        if((c1 = *++p1) != (c2 = *++p2)) return (int)c1 - (int)c2;
        else if(!c1) break;
    return 0;
}

wchar_t* wcschr(const wchar_t* s, wchar_t c) {
    const wchar_t* p = s - 1;
    wchar_t ch;
    while(ch = *++p) {
        if(ch == c) {
            return (wchar_t*)p;
        }
    }
    return c ? NULL : (wchar_t*)p;
}

//not present in the retail binary; kept commented out for reference
//void wcscoll(){
//}

//void wcsxfrm(){
//}

//void wcsrchr(){
//}

//void wcspbrk(){
//}

//void wcsspn(){
//}

//void wcscspn(){
//}


wchar_t* wcstok(wchar_t* str, const wchar_t* delim, wchar_t** ptr) {
    static wchar_t* end = L"";
    signed char table[8192];
    wchar_t* p;
    wchar_t* tok;
    wchar_t c;
    wchar_t* new_ptr;

    memset(table, 0, sizeof(table));

    if(str != NULL) {
        tok = str;
    } else if(*ptr != NULL) {
        tok = *ptr;
    } else {
        return NULL;
    }

    p = (wchar_t*)delim - 1;
    while(c = *++p) {
        table[(unsigned short)c >> 3] |= (signed char)(1 << (c & 7));
    }

    p = tok - 1;
    while(c = *++p) {
        if(!(table[(unsigned short)c >> 3] & (1 << (c & 7)))) break;
    }

    if(c == 0) {
        *ptr = NULL;
        return NULL;
    }

    tok = p;
    while((c = *++p)) {
        if(table[(unsigned short)c >> 3] & (1 << (c & 7))) break;
    }

    if(c == 0) {
        new_ptr = end;
    } else {
        *p = 0;
        new_ptr = p + 1;
    }

    if(tok == NULL) {
        *ptr = NULL;
    } else {
        *ptr = new_ptr;
    }

    return tok;
}

wchar_t* wcsstr(const wchar_t* str, const wchar_t* pat) {
    wchar_t* s = (wchar_t*)str - 1;
    wchar_t* p = (wchar_t*)pat - 1;
    wchar_t firstc;
    wchar_t c2, c1;

    if(!(firstc = *++p)) return (wchar_t*)str;

    while(c1 = *++s) {
        if(c1 == firstc) {
            wchar_t* s2 = s - 1;
            wchar_t* p2 = p - 1;
            do {
                c1 = *++s2;
                c2 = *++p2;
            } while(c1 == c2 && c1);
            if(!c2) return (wchar_t*)s;
        }
    }
    return NULL;
}
