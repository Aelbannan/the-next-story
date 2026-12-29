#include <wchar.h>
#include <string.h>

wchar_t* wmemcpy(wchar_t* dest, const wchar_t* src, size_t n) {
    return (wchar_t*)memcpy(dest, src, n * sizeof(wchar_t));
}

wchar_t* wmemmove(wchar_t* dest, const wchar_t* src, size_t n) {
    return (wchar_t*)memmove(dest, src, n * sizeof(wchar_t));
}

//not present in the retail binary; kept commented out for reference
//void wmemcpy_s(){
//}

//void wmemmove_s(){
//}

//void wmemset(){
//}

wchar_t* wmemchr(wchar_t* s, wchar_t c, int n) {
    while(n--) {
        if(*s == c) return s;
        s++;
    }
    return NULL;
}

int wmemcmp(const wchar_t* s1, const wchar_t* s2, size_t n) {
    int diff = 0;
    while(n--) {
        diff = *s1 - *s2;
        if(diff) break;
        s1++;
        s2++;
    }
    return diff;
}
