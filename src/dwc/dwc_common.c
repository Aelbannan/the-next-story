// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "dwc/dwc_common.h"

#include "dwc/dwci_np_math.h"

#include "revoex/net_startup.h"

#include <revolution/OS.h>
#include <stdio.h>
#include <string.h>

#define KEY_VALUE_MAX 0x1000

static MATHRandContext32 stRandContext32;

int DWC_SetCommonKeyValueString(const char* key, const char* value, char* buffer, char separator) {
    snprintf(buffer, KEY_VALUE_MAX, "%c%s%c%s", separator, key, separator, value);
    return strlen(buffer);
}

int DWC_AddCommonKeyValueString(const char* key, const char* value, char* buffer, char separator) {
    DWC_SetCommonKeyValueString(key, value, strchr(buffer, '\0'), separator);
    return strlen(buffer);
}

int DWC_GetCommonValueString(const char* key, char* value, u32 size, const char* buffer, char separator) {
    const char* begin;
    const char* end;
    int length;

    begin = strchr(buffer, separator);
    if (begin == NULL) {
        return -1;
    }

    // the keys are every second entry
    while (TRUE) {
        if (strncmp(begin + 1, key, strlen(key)) == 0 && separator == begin[strlen(key) + 1]) {
            break;
        }

        begin = strchr(begin + 1, separator);
        if (begin == NULL) {
            return -1;
        }
        begin = strchr(begin + 1, separator);
        if (begin == NULL) {
            return -1;
        }
    }

    begin = strchr(begin + 1, separator);
    if (begin == NULL) {
        return -1;
    }

    end = strchr(begin + 1, separator);
    if (end != NULL) {
        length = end - (begin + 1);
    } else {
        length = strlen(begin + 1);
    }

    if (value == NULL) {
        return length;
    }

    if ((u32)length >= size) {
        return -1;
    }

    strncpy(value, begin + 1, length);
    value[length] = '\0';
    return length;
}

u32 DWCi_GetMathRand32(u32 max) {
    if (stRandContext32.x == 0 && stRandContext32.mul == 0 && stRandContext32.add == 0) {
        u64 seed;
        s64 time;

        NETGetWirelessMacAddress((u8*)&seed);
        time = OSGetTime();
        seed = ((seed >> 24) & 0xFFFFFF) | (time << 24);
        MATH_InitRand32(&stRandContext32, seed);
    }

    return MATH_Rand32(&stRandContext32, max);
}

u32 _StrLenW(const wchar_t* text) {
    u32 length = 0;

    while (*text != 0) {
        text++;
        length++;
    }

    return length;
}
