// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "dwc/dwc_base64.h"

#include "dwc/dwc_common.h"
#include "dwc/dwc_nonport.h"

#include <string.h>

// Base 64 with '.', '-' and '*' in place of '+', '/' and '=', so that the text can be a part of a URL.

#define PADDING '*'

static const char* sBase64EncodeAlphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.-";

int DWC_Base64Encode(const void* src, u32 srcSize, char* dst, u32 dstSize) {
    u32 size = srcSize / 3 * 4 + (srcSize % 3 != 0 ? 4 : 0);
    u32 characters;
    const u8* in;
    const u8* end;
    char* out;
    u8 block[3];
    int rest;
    int blockSize;

    if (dst == NULL) {
        return size;
    }
    if (dstSize < size) {
        return -1;
    }

    in = src;
    end = in + srcSize;
    out = dst;
    while (in != end) {
        rest = end - in;
        characters = rest * 8u / 6 + (rest * 8u % 6 != 0 ? 1 : 0);
        blockSize = rest < 3 ? rest : 3;
        memset(block, 0, sizeof(block));
        DWCi_Np_CPUCopyFast(block, in, blockSize);

        out[0] = sBase64EncodeAlphabet[block[0] >> 2];
        if (characters >= 2) {
            out[1] = sBase64EncodeAlphabet[(block[0] & 0x03) << 4 | block[1] >> 4];
        } else {
            out[1] = PADDING;
        }
        if (characters >= 3) {
            out[2] = sBase64EncodeAlphabet[(block[1] & 0x0F) << 2 | block[2] >> 6];
        } else {
            out[2] = PADDING;
        }
        if (characters >= 4) {
            out[3] = sBase64EncodeAlphabet[block[2] & 0x3F];
        } else {
            out[3] = PADDING;
        }

        in += blockSize;
        out += 4;
    }

    return out - dst;
}

int DWC_Base64Decode(const char* src, int srcSize, void* dst, u32 dstSize) {
    s8 values[4];
    char* out;
    int size;
    int i;
    int length;

    if ((srcSize & 3) != 0) {
        return -1;
    }

    size = 0;
    for (i = 0; i < srcSize; i++) {
        if (src[i] != PADDING) {
            size += 6;
        }
    }
    size /= 8;

    if (dst == NULL) {
        return size;
    }
    if (dstSize < size) {
        return -1;
    }
    if (srcSize == 0) {
        return 0;
    }

    out = dst;
    while (TRUE) {
        for (i = 0; i < 4; i++) {
            if ('A' <= src[i] && src[i] <= 'Z') {
                values[i] = src[i] - 'A';
            } else if ('a' <= src[i] && src[i] <= 'z') {
                values[i] = src[i] - 'a' + 26;
            } else if ('0' <= src[i] && src[i] <= '9') {
                values[i] = src[i] - '0' + 52;
            } else if (src[i] == '.') {
                values[i] = 62;
            } else if (src[i] == '-') {
                values[i] = 63;
            } else {
                values[i] = 0;
            }
        }
        src += 4;

        out[0] = values[0] << 2 | values[1] >> 4;
        length = out + 1 - (char*)dst;
        if (length >= size) {
            break;
        }
        out[1] = values[1] << 4 | values[2] >> 2;
        length = out + 2 - (char*)dst;
        if (length >= size) {
            break;
        }
        out[2] = values[2] << 6 | values[3];
        out += 3;
        length = out - (char*)dst;
        if (length >= size) {
            break;
        }
    }

    return length;
}
