// High-level C reconstruction of RVL_SDK/src/revolution/os/OSPlayTime
// All functions match the retail symbols exactly.

#include <types.h>
#include <string.h>
#include <revolution/OS.h>
#include <revolution/AI.h>
#include <revolution/VI.h>
#include <revolution/ESP.h>
#include <revolution/NAND.h>
#include <revolution/OS/OSStateTM.h>
#include <revolution/OS/OSReset.h>
#include <revolution/OS/OSInterrupt.h>
#include <revolution/OS/OSCache.h>
#include <revolution/OS/OSThread.h>
#include <revolution/OS/OSAlarm.h>
#include <revolution/OS/OSError.h>

// Internal struct for the AI DMA fade double-buffer
typedef struct FadeAIData {
    u8 buf[0x480];             // 0x000: double-buffered audio data
    u32 bufIndex;              // 0x480: active buffer index (0 or 1)
    s16* ptr;                   // 0x484: current position in audio stream
    u32 state;                 // 0x488: fade state counter
    s16 fadeL;                 // 0x48C: left channel fade volume
    s16 fadeR;                 // 0x48E: right channel fade volume
    void (*callback)(void);    // 0x490: AI DMA callback
} FadeAIData;

// Retail defines these in OSPlayTime.o (.sbss/.bss); keep global bindings.
/* Retail .sbss runs __OSExpireAIFade..__OSExpireTime ascending; this compiler
 * emits file-scope objects in reverse declaration order. */
u64 __OSExpireTime;
void (*__OSExpireCallback)(void);
u32 __OSExpireSetExpiredFlag;
FadeAIData* __OSExpireAIFade;
OSAlarm __OSExpireAlarm;

BOOL OSPlayTimeIsLimited(void) {
    return __OSExpireTime != 0;
}

void __OSPlayTimeFadeLastAIDCallback(void) {
    s16* buf;
    s16* dst;
    u32 len;
    u32 rem;

    if (__OSExpireAIFade->callback != NULL) {
        __OSExpireAIFade->callback();
    }

    if (__OSExpireAIFade->state == 0) {
        __OSExpireAIFade->ptr = (s16*)(AIGetDMAStartAddr() + 0x80000000);
    }

    if (__OSExpireAIFade->state == 1) {
        DCInvalidateRange(__OSExpireAIFade->ptr, 4);
        __OSExpireAIFade->fadeL = *__OSExpireAIFade->ptr++;
        __OSExpireAIFade->fadeR = *__OSExpireAIFade->ptr;
    }

    if (__OSExpireAIFade->state >= 1) {
        buf = (s16*)&__OSExpireAIFade->buf[__OSExpireAIFade->bufIndex * 0x240];
        dst = buf;
        len = AIGetDMALength();

        for (rem = len; rem != 0; rem -= 4) {
            f32 scale = 0.995f;

            *dst++ = __OSExpireAIFade->fadeL;
            *dst++ = __OSExpireAIFade->fadeR;
            __OSExpireAIFade->fadeL *= scale;
            __OSExpireAIFade->fadeR *= scale;
        }

        DCFlushRange(buf, len);
        AIInitDMA(buf, len);
        __OSExpireAIFade->bufIndex += 1;
        __OSExpireAIFade->bufIndex &= 1;
    }

    __OSExpireAIFade->state++;
}

s32 __OSWriteExpiredFlag(void) {
    NANDFileInfo info;
    u8 attr = 0;
    s32 result;
    BOOL opened = FALSE;
    u8 titleId[0x20] __attribute__((aligned(32)));

    result = NANDPrivateCreate("/shared2/expired", 0x3F, attr);
    if (result == 0 || result == -6) {
        result = NANDPrivateOpen("/shared2/expired", &info, NAND_ACCESS_WRITE);
        if (result == 0) {
            opened = TRUE;

            result = ESP_InitLib();
            if (result == 0) {
                memset(&titleId, 0, sizeof(titleId));
                result = ESP_GetTitleId((ESTitleId*)&titleId);
                if (result == 0) {
                    result = NANDWrite(&info, &titleId, sizeof(titleId));
                    if (result < 0) {
                        /* keep the negative write error */
                    } else if (result != (s32)sizeof(titleId)) {
                        result = -8;
                    } else {
                        result = 0;
                    }
                }
            }
        }
    }

    if (opened) {
        NANDClose(&info);
    }

    return (result == 0) ? 1 : 0;
}

s32 __OSWriteExpiredFlagIfSet(void) {
    if (__OSExpireSetExpiredFlag) {
        return __OSWriteExpiredFlag();
    }
    return 0;
}

static u32 __OSPlayTimeRebootThread(void* arg) {
    BOOL enabled;
    u8 fadeBuf[0x494] __attribute__((aligned(32)));
    u32 i;
    u32 level;

    __OSExpireAIFade = (FadeAIData*)fadeBuf;
    memset(fadeBuf, 0, sizeof(FadeAIData));

    // Store the previous AI DMA callback, register the fade callback
    __OSExpireAIFade->callback =
        AIRegisterDMACallback(__OSPlayTimeFadeLastAIDCallback);

    // Gradual dimming over 20 retrace cycles
    for (i = 0; i < 20; i++) {
        /* i / 5 (mulhwu magic 0xCCCCCCCD) + 1, clamped to 7 */
        level = i / 5 + 1;
        if (level > 7) {
            level = 7;
        }
        VIWaitForRetrace();
        __OSSetVIForceDimming(1, level, level);
    }

    AIRegisterDMACallback(NULL);
    VISetBlack(TRUE);
    VIFlush();

    // Write the expired flag atomically
    {
        enabled = OSDisableInterrupts();
        if (__OSExpireSetExpiredFlag) {
            __OSWriteExpiredFlag();
        }
        OSRestoreInterrupts(enabled);
    }

    OSReturnToMenu();

    (void)arg;
    return 0;
}

void __OSPlayTimeAlarmExpired(OSAlarm* alarm, OSContext* ctx) {
    OSThread* thread;
    u32 mem;
    OSThread* rebootThread;

    if (__OSExpireCallback != NULL) {
        __OSExpireCallback();
        return;
    }

    // Suspend all active threads
    thread = *(OSThread**)0x800000DC;
    while (thread != NULL) {
        OSSuspendThread(thread);
        thread = thread->linkActive.next;
    }

    // Create and start the reboot thread
    mem = *(u32*)0x80003128 - 0x1320;
    rebootThread = (OSThread*)mem;
    if (!OSCreateThread(rebootThread, (OSThreadFunc)__OSPlayTimeRebootThread,
                        NULL, (void*)(mem + 0x1320), 0x1000, 0, 0)) {
        __OSHotResetForError();
    }
    OSResumeThread(rebootThread);

    (void)alarm;
    (void)ctx;
}

s32 __OSGetPlayTime(ESTicketView* ticket, s32* outType, u32* outRemaining) {
    ESTicketView aligned __attribute__((aligned(32)));
    ESLpEntry entries[8] __attribute__((aligned(32)));
    u32 hasConsumed = 0;
    s32 result;
    u32 lastUnknown = 0;
    u32 i;

    if (((u32)ticket & 31) != 0) {
        memcpy(&aligned, ticket, sizeof(ESTicketView));
        ticket = &aligned;
    }

    // Probe for consumption data (NULL entries = probe only)
    result = ESP_GetConsumption(ticket->ticketID, NULL, &hasConsumed);
    if (result <= 0) {
        switch (result) {
        case 0:
            if (hasConsumed != 0) {
                result = ESP_GetConsumption(ticket->ticketID, entries, &hasConsumed);
                switch (result) {
                case 0:
                    break;
                default:
                    break;
                }
            }
            break;
        default:
            break;
        }
    }

    if (result == 0) {
        // Search the 8-element limits array
        for (i = 0; i < 8; i++) {
            u32 code = ticket->limits[i].code;
            if (code == 1) {
                *outType = 1;
                if (hasConsumed == 0) {
                    *outRemaining = ticket->limits[i].limit;
                } else {
                    if (entries[i].limit >= ticket->limits[i].limit) {
                        *outRemaining = 0;
                    } else {
                        *outRemaining = ticket->limits[i].limit - entries[i].limit;
                    }
                }
                return result;
            }
            if (code != 0) {
                lastUnknown = i + 1;
            }
        }

        if (lastUnknown == 0) {
            *outType = 0;
            *outRemaining = (u32)-1;
            return result;
        }

        // Fallback: use the last non-zero, non-one limit entry
        lastUnknown--;
        if (ticket->limits[lastUnknown].code == 4) {
            *outType = 4;
            *outRemaining = ticket->limits[lastUnknown].limit;
            if (hasConsumed != 0) {
                *outRemaining -= entries[lastUnknown].limit;
            }
        } else {
            *outType = 9;
        }

        return result;
    }

    return result;
}

void __OSInitPlayTime(void) {
    ESTicketView ticketView __attribute__((aligned(32)));
    u32 remaining;
    s32 resultType;
    s32 result;

    __OSExpireTime = 0;
    __OSExpireCallback = NULL;
    __OSExpireSetExpiredFlag = TRUE;

    result = ESP_InitLib();
    switch (result) {
    case 0:
        result = ESP_DiGetTicketView(NULL, &ticketView);
        if (result != -0x3F9) {
            switch (result) {
            case 0:
                result = __OSGetPlayTime(&ticketView, &resultType, &remaining);
                break;
            default:
                break;
            }
        }

        if (result != 0) {
            switch (result) {
            case -0x3F9:
                break;
            default:
                break;
            }
        } else {
            if (resultType != 0 && resultType == 1) {
                if (remaining == 0) {
                    OSPanic("OSPlayTime.c", 0x2E1, "Expired");
                }

                // Set up an alarm that fires when the play time expires
                OSCreateAlarm(&__OSExpireAlarm);
                OSSetAlarm(&__OSExpireAlarm, OS_SEC_TO_TICKS((s64)remaining + 20),
                           __OSPlayTimeAlarmExpired);

                // Store the alarm end time for OSPlayTimeIsLimited
                __OSExpireTime = __OSExpireAlarm.end;
                OSReport("PlayTime: %d seconds left\n", remaining);
            }
        }
        break;
    default:
        break;
    }

    ESP_CloseLib();
}
