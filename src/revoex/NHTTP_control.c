// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "revoex/NHTTPPrivate.h"

// Header fields and POST values of a request.

// 0x8069A438
BOOL addHdrList(NHTTPHeader** list, NHTTPBgnEndInfo* info, const char* name, const char* value) {
    BOOL found = FALSE;
    NHTTPHeader* field = *list;

    if (field != NULL) {
        if (NHTTPi_compareToken(name, field->name) != 0) {
            for (field = field->next; field != *list; field = field->next) {
                if (NHTTPi_compareToken(name, field->name) == 0) {
                    found = TRUE;
                    break;
                }
            }
        } else {
            found = TRUE;
        }
    }
    if (found) {
        field->value = value;
    } else {
        field = (NHTTPHeader*)NHTTPi_alloc(sizeof(NHTTPHeader), 4);
        if (field == NULL) {
            printf("failed to allocate memory\n");
            NHTTPi_SetError(info, NHTTP_ERROR_ALLOC);
            return FALSE;
        }
        field->name = name;
        field->value = value;
        field->length = 0;
        field->isBinary = FALSE;
        if (*list != NULL) {
            field->prev = (*list)->prev;
            field->next = *list;
            (*list)->prev->next = field;
            (*list)->prev = field;
        } else {
            field->next = field;
            field->prev = field;
            *list = field;
        }
    }
    return TRUE;
}

// 0x8069A574
NHTTPHeader* NHTTPi_getHdrFromList(NHTTPHeader** list) {
    NHTTPHeader* field = *list;

    if (field != NULL) {
        if (field != field->prev) {
            field->prev->next = field->next;
            field->next->prev = field->prev;
            *list = field->next;
        } else {
            *list = NULL;
        }
    }
    return field;
}

// 0x8069A5BC
BOOL NHTTP_AddHeaderField(NHTTPRequestInfo* request, NHTTPBgnEndInfo* info, const char* name, const char* value) {
    if (request->isStarted) {
        return FALSE;
    }
    return addHdrList(&request->headers, info, name, value);
}

static inline u8 incAscii(u8 c) {
    c++;
    if (c == 'z' + 1) {
        c = '0';
    } else if (c == 'Z' + 1) {
        c = 'a';
    } else if (c == '9' + 1) {
        c = 'A';
    }
    return c;
}

// Changes the boundary until the value does not contain it.
static inline BOOL checkTagPost(NHTTPRequestInfo* request, const char* value, int length) {
    int i;

    if (NHTTPi_memfind(value, length, &request->multipartBoundary[2], LEN_POSTBOUND) < 0) {
        return TRUE;
    }
    for (i = 2 + LEN_POSTBOUND - 1; i >= 2; i--) {
        char c = request->multipartBoundary[i];
        char last = NHTTPi_strMultipartBound[i];

        while (TRUE) {
            c = incAscii(c);
            request->multipartBoundary[i] = c;
            if (c == last) {
                break;
            }
            if (NHTTPi_memfind(value, length, &request->multipartBoundary[2], LEN_POSTBOUND) < 0) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

// 0x8069A5DC
BOOL NHTTP_AddPostDataAscii(NHTTPRequestInfo* request, NHTTPBgnEndInfo* info, const char* name, const char* value) {
    BOOL result = FALSE;
    int length = 0;

    if (request->isStarted) {
        return FALSE;
    }
    if (request->isRawData) {
        printf("already called NHTTPAddPostDataRaw (exclusive fucntion)\n");
        return FALSE;
    }
    if (value != NULL) {
        length = NHTTPi_strlen(value);
    }
    if (checkTagPost(request, value, length)) {
        result = addHdrList(&request->postData, info, name, value);
        if (result) {
            request->postData->prev->length = length;
        }
    }
    return result;
}

// Removed by the linker. Reconstructed from the name NHTTPAddPostDataBinary at 0x807BC780, whose helper this is, and from
// isBinary, which nothing else sets; the name and body are not proven. The sister is NHTTP_AddPostDataAscii.
BOOL NHTTPi_AddPostDataBinary(NHTTPRequestInfo* request, NHTTPBgnEndInfo* info, const char* name, const char* value,
                              int length) {
    BOOL result = FALSE;

    if (request->isStarted) {
        return FALSE;
    }
    if (request->isRawData) {
        printf("already called NHTTPAddPostDataRaw (exclusive fucntion)\n");
        return FALSE;
    }
    if (checkTagPost(request, value, length)) {
        result = addHdrList(&request->postData, info, name, value);
        if (result) {
            request->postData->prev->length = length;
            request->postData->prev->isBinary = TRUE;
        }
    }
    return result;
}
