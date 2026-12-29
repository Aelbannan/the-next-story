#include <types.h>

#define K1 0x80808080
#define K2 0xFEFEFEFF

//thanks metrowerks very cool
char* strcpy(char* dst, const char* src) {
    register u8 *destb, *fromb;
    register u32 w, t, align;

    fromb = (u8*)src;
    destb = (u8*)dst;

    if((align = ((int)fromb & 3)) != ((int)destb & 3)) {
        goto bytecopy;
    }

    if(align) {
        if((*destb = *fromb) == 0) return (dst);
        for(align = 3 - align; align; align--) {
            if((*(++destb) = *(++fromb)) == 0) return (dst);
        }
        ++destb;
        ++fromb;
    }

    w = *((int*)(fromb));

    t = w + K2;
    t &= ~w;
    if(t & K1) goto bytecopy;
    --((int*)(destb));

    do {
        *(++((int*)(destb))) = w;
        w = *(++((int*)(fromb)));

        t = w + K2;
        t &= ~w;
        if(t & K1) goto adjust;
    } while(1);

adjust:
    ++((int*)(destb));
bytecopy:
    if((*destb = *fromb) == 0) return dst;
    do {
        if((*(++destb) = *(++fromb)) == 0) return dst;
    } while(1);

    return dst;
}

char* strncpy(char* dst, const char* src, size_t n) {
    const unsigned char* p = (const unsigned char*)src - 1;
    unsigned char* q = (unsigned char*)dst - 1;
    unsigned char zero = 0;

    n++;

    while(--n)
        if(!(*++q = *++p)) {
            while(--n)
                *++q = 0;
            break;
        }
    return (dst);
}

char* strcat(char* dst, const char* src) {
    const u8* p = (u8*)src - 1;
    u8* q = (u8*)dst - 1;

    //scan forward to the terminating NUL (MWCC idiom: empty loop body)
    while(*++q)
        ;

    q--;

    //copy src (including its NUL) onto the end of dst
    while(*++q = *++p)
        ;

    return (dst);
}

char* strncat(char* dst, const char* src, size_t n) {
    const u8* p = (u8*)src - 1;
    u8* q = (u8*)dst - 1;

    while(*++q)
        ;

    q--;
    n++;

    while(--n)
        if(!(*++q = *++p)) {
            q--;
            break;
        }

    *++q = 0;

    return dst;
}

int strcmp(const char* str1, const char* str2) {
    register u8* left = (u8*)str1;
    register u8* right = (u8*)str2;
    u32 align, lword, rword, x;

    lword = *left;
    rword = *right;
    if(lword - rword) {
        return (lword - rword);
    }

    if((align = ((int)left & 3)) != ((int)right & 3)) {
        goto bytecopy;
    }
    if(align) {
        if(lword == 0) {
            return 0;
        }
        for(align = 3 - align; align; align--) {
            lword = *(++left);
            rword = *(++right);
            if(lword - rword) {
                return (lword - rword);
            }
            if(lword == 0) {
                return 0;
            }
        }
        left++;
        right++;
    }

    lword = *(int*)left;
    rword = *(int*)right;
    x = lword + K2;
    x &= ~lword;
    if(x & K1) {
        goto adjust;
    }
    while(lword == rword) {
        lword = *(++((int*)(left)));
        rword = *(++((int*)(right)));
        x = lword + K2;
        if(x & K1) {
            goto adjust;
        }
    }

adjust:
    lword = *left;
    rword = *right;
    if(lword - rword) {
        return (lword - rword);
    }
bytecopy:
    if(lword == 0) {
        return 0;
    }
    do {
        lword = *(++left);
        rword = *(++right);
        if(lword - rword) {
            return (lword - rword);
        }
        if(lword == 0) {
            return 0;
        }
    } while(1);
}

int strncmp(const char* str1, const char* str2, size_t n) {
    const u8* p1 = (u8*)str1 - 1;
    const u8* p2 = (u8*)str2 - 1;
    u32 c1, c2;

    n++;

    while(--n)
        if((c1 = *++p1) != (c2 = *++p2)) return (c1 - c2);
        else if(!c1) break;
    return 0;
}

char* strchr(const char* str, int chr) {
    const u8* p = (u8*)str - 1;
    u32 c = (chr & 0xFF);
    u32 ch;

    while(ch = *++p)
        if(ch == c) return ((char*)p);

    return (c ? 0 : (char*)p);
}

char* strrchr(const char* str, int chr) {
    const u8* p = (const u8*)str - 1;
    u32 c = (chr & 0xFF);
    u32 ch;
    char* result = NULL;

    while(ch = *++p)
        if(ch == c) result = (char*)p;

    if(result)
        return result;

    return (c ? NULL : (char*)p);
}

size_t strcspn(const char* str, const char* reject) {
    u8 table[32];
    const u8* p = (const u8*)reject - 1;
    const u8* q;
    u8 c;
    u32* t = (u32*)table;
    int i;

    for(i = 0; i < 8; i++)
        t[i] = 0;

    while(c = *++p)
        table[c >> 3] |= (u8)(1 << (c & 7));

    q = (const u8*)str - 1;

    while(c = *++q)
        if(table[c >> 3] & (u8)(1 << (c & 7)))
            break;

    return (size_t)(q - (const u8*)str);
}

char* strtok(char* str, const char* delim) {
    static char* end = "";
    static char* rest = "";
    u8 table[32];
    u8* p;
    u8* tok;
    char* next;
    u8 c;
    u32* t = (u32*)table;
    int i;

    for(i = 0; i < 8; i++)
        t[i] = 0;

    if(str != NULL)
        rest = str;

    p = (u8*)delim - 1;
    while(c = *++p)
        table[c >> 3] |= (u8)(1 << (c & 7));

    p = (u8*)rest - 1;
    while(c = *++p) {
        if(!(table[c >> 3] & (u8)(1 << (c & 7))))
            break;
    }

    if(c == 0) {
        rest = end;
        return NULL;
    }

    tok = p;
    while(c = *++p) {
        if(table[c >> 3] & (u8)(1 << (c & 7)))
            break;
    }

    if(c == 0) {
        rest = end;
    } else {
        next = (char*)p + 1;
        rest = next;
        *p = 0;
    }

    return (char*)tok;
}

char* strstr(const char* str, const char* pat) {
    u8* s1 = (u8*)str - 1;
    u8* p1 = (u8*)pat - 1;
    u32 firstc, c1, c2;

    if(pat == NULL || !(firstc = *++p1)) return (char*)str;

    while((c1 = *++s1)) {
        if(c1 == firstc) {
            const u8* s2 = s1 - 1;
            const u8* p2 = p1 - 1;

            while((c1 = *(++s2)) == (c2 = *(++p2)) && c1)
                ;

            if(!c2) return (char*)s1;
        }
    }

    return NULL;
}

