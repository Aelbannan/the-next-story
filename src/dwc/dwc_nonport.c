// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "dwc/dwc_nonport.h"

#include "dwc/dwc_memfunc.h"
#include "dwc/dwc_report.h"

#include "revoex/NWC24UserId.h"
#include "tns/wfc.h"

#include <revolution/OS.h>
#include <revolution/VF/VFInternal.h>
#include <string.h>

#define WORK_SIZE 0x4000
#define CODE_WORK_SIZE 0x8000

static BOOL dwci_np_try_get_consoleid;
static u64 dwci_np_consoleid;

// Copies between buffers of any alignment. The copy width is the widest one both addresses allow.
void DWCi_Np_CPUCopyFast(void* dst, const void* src, u32 size) {
    u32 count;
    int blocks;
    int rest;
    u8* d = dst;
    const u8* s = src;

    if (size > 32) {
        u32 diff = (u32)(((uintptr_t)dst ^ (uintptr_t)src) & 15);

        if (diff & 1) {
            goto copy8;
        } else if (diff & 2) {
            int head = 2 - (int)((uintptr_t)dst & 1);

            if (head != 0) {
                d = dst;
                s = src;
                *d++ = *s++;
                src = s;
                dst = d;
                size--;
            }
            goto copy16;
        } else if (diff & 4) {
            int head = 4 - (int)((uintptr_t)dst & 3);

            switch (head) {
                case 3:
                    *d++ = *s++;
                case 2:
                    *d++ = *s++;
                case 1:
                    *d++ = *s++;
                    src = s;
                    dst = d;
                    size -= head;
            }
            goto copy32;
        } else {
            int head = 8 - (int)((uintptr_t)dst & 7);

            switch (head) {
                case 7:
                    *d++ = *s++;
                case 6:
                    *d++ = *s++;
                case 5:
                    *d++ = *s++;
                case 4:
                    *d++ = *s++;
                case 3:
                    *d++ = *s++;
                case 2:
                    *d++ = *s++;
                case 1:
                    *d++ = *s++;
                    src = s;
                    dst = d;
                    size -= head;
            }
            goto copy64;
        }
    }

    if (((uintptr_t)dst & 7) == 0 && ((uintptr_t)src & 7) == 0) {
        goto copy64;
    }
    if (((uintptr_t)dst & 3) == 0 && ((uintptr_t)src & 3) == 0) {
        goto copy32;
    }
    if (((uintptr_t)dst & 1) == 0 && ((uintptr_t)src & 1) == 0) {
        goto copy16;
    }

copy8:
    memcpy(dst, src, size);
    return;

copy16:
    count = size >> 1;
    if (count != 0) {
        u16* d16 = dst;
        const u16* s16 = src;

        for (blocks = (int)count >> 4; blocks > 0; blocks--) {
            d16[0] = s16[0];
            d16[1] = s16[1];
            d16[2] = s16[2];
            d16[3] = s16[3];
            d16[4] = s16[4];
            d16[5] = s16[5];
            d16[6] = s16[6];
            d16[7] = s16[7];
            d16[8] = s16[8];
            d16[9] = s16[9];
            d16[10] = s16[10];
            d16[11] = s16[11];
            d16[12] = s16[12];
            d16[13] = s16[13];
            d16[14] = s16[14];
            d16[15] = s16[15];
            d16 += 16;
            s16 += 16;
        }
        rest = count & 15;
        switch (rest) {
            case 15:
                *d16++ = *s16++;
            case 14:
                *d16++ = *s16++;
            case 13:
                *d16++ = *s16++;
            case 12:
                *d16++ = *s16++;
            case 11:
                *d16++ = *s16++;
            case 10:
                *d16++ = *s16++;
            case 9:
                *d16++ = *s16++;
            case 8:
                *d16++ = *s16++;
            case 7:
                *d16++ = *s16++;
            case 6:
                *d16++ = *s16++;
            case 5:
                *d16++ = *s16++;
            case 4:
                *d16++ = *s16++;
            case 3:
                *d16++ = *s16++;
            case 2:
                *d16++ = *s16++;
            case 1:
                *d16++ = *s16++;
        }
        src = s16;
        dst = d16;
    }
    d = dst;
    s = src;
    rest = size & 1;
    switch (rest) {
        case 1:
            *d++ = *s++;
    }
    return;

copy32:
    count = size >> 2;
    if (count != 0) {
        u32* d32 = dst;
        const u32* s32 = src;

        for (blocks = (int)count >> 3; blocks > 0; blocks--) {
            d32[0] = s32[0];
            d32[1] = s32[1];
            d32[2] = s32[2];
            d32[3] = s32[3];
            d32[4] = s32[4];
            d32[5] = s32[5];
            d32[6] = s32[6];
            d32[7] = s32[7];
            d32 += 8;
            s32 += 8;
        }
        rest = count & 7;
        switch (rest) {
            case 7:
                *d32++ = *s32++;
            case 6:
                *d32++ = *s32++;
            case 5:
                *d32++ = *s32++;
            case 4:
                *d32++ = *s32++;
            case 3:
                *d32++ = *s32++;
            case 2:
                *d32++ = *s32++;
            case 1:
                *d32++ = *s32++;
        }
        src = s32;
        dst = d32;
    }
    d = dst;
    s = src;
    rest = size & 3;
    switch (rest) {
        case 3:
            *d++ = *s++;
        case 2:
            *d++ = *s++;
        case 1:
            *d++ = *s++;
    }
    return;

copy64:
    count = size >> 3;
    if (count != 0) {
        u64* d64 = dst;
        const u64* s64 = src;

        for (blocks = (int)count >> 3; blocks > 0; blocks--) {
            d64[0] = s64[0];
            d64[1] = s64[1];
            d64[2] = s64[2];
            d64[3] = s64[3];
            d64[4] = s64[4];
            d64[5] = s64[5];
            d64[6] = s64[6];
            d64[7] = s64[7];
            d64 += 8;
            s64 += 8;
        }
        rest = count & 7;
        switch (rest) {
            case 7:
                *d64++ = *s64++;
            case 6:
                *d64++ = *s64++;
            case 5:
                *d64++ = *s64++;
            case 4:
                *d64++ = *s64++;
            case 3:
                *d64++ = *s64++;
            case 2:
                *d64++ = *s64++;
            case 1:
                *d64++ = *s64++;
        }
        src = s64;
        dst = d64;
    }
    d = dst;
    s = src;
    rest = size & 7;
    switch (rest) {
        case 7:
            *d++ = *s++;
        case 6:
            *d++ = *s++;
        case 5:
            *d++ = *s++;
        case 4:
            *d++ = *s++;
        case 3:
            *d++ = *s++;
        case 2:
            *d++ = *s++;
        case 1:
            *d++ = *s++;
    }
}

u64 DWCi_Np_GetConsoleId(void) {
    int state;
    void* buffer;
    void* work;

    if (tnsWfcIsActive()) {
        return tnsWfcGetFriendCode();
    }

    if (!dwci_np_try_get_consoleid) {
        state = VFIsAvailable();  // 1 if the game has started the library already
        buffer = DWC_AllocEx(DWC_ALLOCTYPE_UTIL, WORK_SIZE, 32);
        work = DWC_AllocEx(DWC_ALLOCTYPE_UTIL, CODE_WORK_SIZE, 32);
        dwci_np_try_get_consoleid = TRUE;

        if (state != 1) {
            VFInitEx(work, CODE_WORK_SIZE);
        }

        if (NWC24GetMyUserId(&dwci_np_consoleid) == NWC24_OK) {
            DWC_Printf(DWC_REPORTFLAG_UTIL, " get console friend code = %016lld\n", dwci_np_consoleid);
        } else {
            DWC_Printf(DWC_REPORTFLAG_UTIL, " failed to get console friend code.\n");
            dwci_np_consoleid = 0;
        }

        if (state != 1) {
            VFFinalize();
        }

        DWC_Free(DWC_ALLOCTYPE_UTIL, buffer, 0);
        DWC_Free(DWC_ALLOCTYPE_UTIL, work, 0);
    }

    return dwci_np_consoleid;
}

const char* DWCi_Np_GetConsoleName(void) {
    return "Wii";
}

const char* DWCi_Np_GetAppGameName(void) {
    return OSGetAppGamename();
}
