// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "revoex/NHTTPPrivate.h"

// The received header and the receive buffer of an answer.

// Sets block and offset to a position of the received header.
#define SEEK_HEADER(response, pos)                             \
    if ((pos) < NHTTP_HDRRECVBUF_INILEN) {                                 \
        offset = (pos);                                        \
        block = NULL;                                          \
    } else {                                                   \
        int count = ((pos) - NHTTP_HDRRECVBUF_INILEN) >> NHTTP_HDRRECVBUF_BLOCKSHIFT; \
                                                               \
        block = (response)->hdrBufBlock_p;                            \
        for (; count != 0; count--) {                          \
            block = block->next_p;                               \
        }                                                      \
        offset = ((pos) - NHTTP_HDRRECVBUF_INILEN) & NHTTP_HDRRECVBUF_BLOCKMASK;     \
    }

// Reads the next character of the received header.
static inline char ReadHeader(const NHTTPResponseInfo* response, NHTTPi_HDRBUFLIST** block, int* offset) {
    if (*block == NULL) {
        if (*offset < NHTTP_HDRRECVBUF_INILEN) {
            return response->hdrBufFirst[(*offset)++];
        }
        *block = response->hdrBufBlock_p;
        *offset = 0;
    } else if (*offset == NHTTP_HDRRECVBUF_BLOCKLEN) {
        *offset = 0;
        *block = (*block)->next_p;
    }
    return (*block)->block[(*offset)++];
}

// 0x8069ABDC: start of the next line, 0 at the end and -1 if the line has no end
int NHTTPi_findNextLineHdrRecvBuf(const NHTTPResponseInfo* response, int pos, int end, int* colon, int* newlineLength) {
    NHTTPi_HDRBUFLIST* block;
    int offset;
    int next;
    BOOL hasReturn;
    char c;

    if (colon != NULL) {
        *colon = -1;
    }
    if (pos < end) {
        next = -1;
        hasReturn = FALSE;
        SEEK_HEADER(response, pos);
        for (; pos < end; pos++) {
            c = ReadHeader(response, &block, &offset);
            if (c == ':' && colon != NULL && *colon < 0) {
                *colon = pos;
            }
            if (hasReturn) {
                if (c == '\n') {
                    next = pos == end - 1 ? 0 : pos + 1;
                    if (newlineLength != NULL) {
                        *newlineLength = 2;
                    }
                }
                return next;
            }
            if (c == '\r') {
                hasReturn = TRUE;
                next = pos == end - 1 ? 0 : pos + 1;
                if (newlineLength != NULL) {
                    *newlineLength = 1;
                }
            }
            if (c == '\n') {
                next = pos == end - 1 ? 0 : pos + 1;
                if (newlineLength != NULL) {
                    *newlineLength = 1;
                }
                return next;
            }
        }
    }
    return -1;
}

// 0x8069ADD4: first character that is not a space
int NHTTPi_skipSpaceHdrRecvBuf(const NHTTPResponseInfo* response, int pos, int end) {
    int offset;
    NHTTPi_HDRBUFLIST* block;
    char c;

    if (pos < end) {
        SEEK_HEADER(response, pos);
        for (; pos < end; pos++) {
            c = ReadHeader(response, &block, &offset);
            if (c != ' ') {
                return pos;
            }
        }
    }
    return -1;
}

// 0x8069AECC: 0 if the header has the text at the position, without case
int NHTTPi_compareTokenN_HdrRecvBuf(const NHTTPResponseInfo* response, int pos, int end, const char* text,
                                    char delimiter) {
    NHTTPi_HDRBUFLIST* block;
    int offset;
    char c;

    if (pos < end) {
        SEEK_HEADER(response, pos);
        c = ReadHeader(response, &block, &offset);
        while (TO_LOWER(c) == TO_LOWER(*text)) {
            if (*text == 0 || *text == ' ' || *text == delimiter || pos == end - 1) {
                return 0;
            }
            c = ReadHeader(response, &block, &offset);
            pos++;
            text++;
        }
    }
    return -1;
}

// 0x8069B0BC: copies a part of the header
BOOL NHTTPi_loadFromHdrRecvBuf(NHTTPResponseInfo* response, char* dst, int pos, int size) {
    if (pos + size <= response->headerLen) {
        if (size != 0) {
            int length;

            if (pos < NHTTP_HDRRECVBUF_INILEN) {
                length = size;
                if (length > NHTTP_HDRRECVBUF_INILEN - pos) {
                    length = NHTTP_HDRRECVBUF_INILEN - pos;
                }
                NHTTPi_memcpy(dst, (char*)&response->hdrBufFirst[pos], length);
                pos += length;
                size -= length;
                dst += length;
            }
            if (size != 0) {
                NHTTPi_HDRBUFLIST* block = response->hdrBufBlock_p;
                int count;

                pos -= NHTTP_HDRRECVBUF_INILEN;
                count = pos >> NHTTP_HDRRECVBUF_BLOCKSHIFT;
                pos &= NHTTP_HDRRECVBUF_BLOCKMASK;
                for (; count != 0; count--) {
                    block = block->next_p;
                }
                while (size != 0) {
                    length = size;
                    if (length > NHTTP_HDRRECVBUF_BLOCKLEN - pos) {
                        length = NHTTP_HDRRECVBUF_BLOCKLEN - pos;
                    }
                    NHTTPi_memcpy(dst, &block->block[pos], length);
                    block = block->next_p;
                    pos += length;
                    pos &= NHTTP_HDRRECVBUF_BLOCKMASK;
                    size -= length;
                    dst += length;
                }
            }
        }
        return TRUE;
    }
    return FALSE;
}

// 0x8069B200
BOOL NHTTPi_isRecvBufFull(NHTTPResponseInfo* response, u32 length) {
    return response->recvBufLen <= length;
}

// 0x8069B21C: receives into the rest of the buffer
int NHTTPi_RecvBuf(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request, int socket, int offset, int flags) {
    NHTTPResponseInfo* response = request->response;

    return NHTTPi_SocRecv(mutexInfo, request, socket, response->recvBuf_p + offset, response->recvBufLen - offset,
                          flags);
}

// 0x8069B23C: receives at most size bytes into the buffer
int NHTTPi_RecvBufN(NHTTPMutexInfo* mutexInfo, NHTTPRequestInfo* request, int socket, u32 offset, int size, int flags) {
    NHTTPResponseInfo* response = request->response;
    char* buffer;
    int rest;

    if (response->recvBufLen <= offset) {
        return -1003;
    }
    rest = response->recvBufLen - offset;
    buffer = response->recvBuf_p + offset;
    if (size > rest) {
        size = rest;
    }
    return NHTTPi_SocRecv(mutexInfo, request, socket, buffer, size, flags);
}
