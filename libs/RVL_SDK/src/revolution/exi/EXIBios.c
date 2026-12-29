#include <revolution/EXI.h>
#include <revolution/OS.h>
#include <string.h>

// clang-format off
const char* __EXIVersion = "<< RVL_SDK - EXI \trelease build: Aug 23 2010 17:30:08 (0x4302_145) >>";
// clang-format on

// The interrupts of a channel follow those of the one before.
#define EXI_INTR_MASK(intr, chan) ((u32)OS_INTR_MASK(intr) >> (3 * (chan)))

static EXIData Ecb[EXI_MAX_CHAN];
static u32 IDSerialPort1;

static void SetExiInterruptMask(EXIChannel chan, EXIData* exi) {
    EXIData* debug = &Ecb[EXI_CHAN_2];

    switch (chan) {
    case EXI_CHAN_0:
        if ((exi->exiCallback == NULL && debug->exiCallback == NULL) || (exi->state & EXI_STATE_LOCKED)) {
            __OSMaskInterrupts(OS_INTR_MASK(OS_INTR_EXI_0_EXI) | OS_INTR_MASK(OS_INTR_EXI_2_EXI));
        } else {
            __OSUnmaskInterrupts(OS_INTR_MASK(OS_INTR_EXI_0_EXI) | OS_INTR_MASK(OS_INTR_EXI_2_EXI));
        }
        break;
    case EXI_CHAN_1:
        if (exi->exiCallback == NULL || (exi->state & EXI_STATE_LOCKED)) {
            __OSMaskInterrupts(OS_INTR_MASK(OS_INTR_EXI_1_EXI));
        } else {
            __OSUnmaskInterrupts(OS_INTR_MASK(OS_INTR_EXI_1_EXI));
        }
        break;
    case EXI_CHAN_2:
        if (__OSGetInterruptHandler(OS_INTR_PI_DEBUG) == NULL || (exi->state & EXI_STATE_LOCKED)) {
            __OSMaskInterrupts(OS_INTR_MASK(OS_INTR_PI_DEBUG));
        } else {
            __OSUnmaskInterrupts(OS_INTR_MASK(OS_INTR_PI_DEBUG));
        }
        break;
    }
}

static void CompleteTransfer(EXIChannel chan) {
    EXIData* exi = &Ecb[chan];
    u32 data;
    s32 len;
    u8* buf;
    s32 i;

    if (exi->state & EXI_STATE_BUSY) {
        if ((exi->state & EXI_STATE_IMM_ACCESS) && (len = exi->bytesRead) != 0) {
            buf = exi->buffer;
            data = EXI_CHAN_PARAMS[chan].data;
            for (i = 0; i < len; i++) {
                *buf++ = (u8)(data >> ((3 - i) * 8));
            }
        }
        exi->state &= ~EXI_STATE_BUSY;
    }
}

BOOL EXIImm(EXIChannel chan, void* buf, s32 len, u32 type, EXICallback callback) {
    EXIData* exi = &Ecb[chan];
    BOOL enabled;

    enabled = OSDisableInterrupts();
    if ((exi->state & EXI_STATE_BUSY) || !(exi->state & EXI_STATE_SELECTED)) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    exi->tcCallback = callback;
    if (exi->tcCallback != NULL) {
        EXIClearInterrupts(chan, FALSE, TRUE, FALSE);
        __OSUnmaskInterrupts(EXI_INTR_MASK(OS_INTR_EXI_0_TC, chan));
    }

    exi->state |= EXI_STATE_IMM_ACCESS;

    if (type != EXI_READ) {
        u32 data = 0;
        s32 i;

        for (i = 0; i < len; i++) {
            data |= ((u8*)buf)[i] << ((3 - i) * 8);
        }
        EXI_CHAN_PARAMS[chan].data = data;
    }

    exi->buffer = buf;
    exi->bytesRead = type != EXI_WRITE ? len : 0;
    EXI_CHAN_PARAMS[chan].cr = type << 2 | EXI_CR_TSTART | (len - 1) << 4;

    OSRestoreInterrupts(enabled);
    return TRUE;
}

BOOL EXIImmEx(EXIChannel chan, void* buf, s32 len, u32 type) {
    s32 size;

    while (len != 0) {
        size = len < 4 ? len : 4;
        if (!EXIImm(chan, buf, size, type, NULL)) {
            return FALSE;
        }
        if (!EXISync(chan)) {
            return FALSE;
        }
        (u8*)buf += size;
        len -= size;
    }
    return TRUE;
}

BOOL EXIDma(EXIChannel chan, void* buf, s32 len, u32 type, EXICallback callback) {
    EXIData* exi = &Ecb[chan];
    BOOL enabled;

    enabled = OSDisableInterrupts();
    if ((exi->state & EXI_STATE_BUSY) || !(exi->state & EXI_STATE_SELECTED)) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    exi->tcCallback = callback;
    if (exi->tcCallback != NULL) {
        EXIClearInterrupts(chan, FALSE, TRUE, FALSE);
        __OSUnmaskInterrupts(EXI_INTR_MASK(OS_INTR_EXI_0_TC, chan));
    }

    exi->state |= EXI_STATE_DMA_ACCESS;

    EXI_CHAN_PARAMS[chan].mar = (u8*)((u32)buf & ~0x1F);
    EXI_CHAN_PARAMS[chan].length = len;
    EXI_CHAN_PARAMS[chan].cr = type << 2 | EXI_CR_DMA | EXI_CR_TSTART;

    OSRestoreInterrupts(enabled);
    return TRUE;
}

BOOL EXISync(EXIChannel chan) {
    EXIData* exi = &Ecb[chan];
    BOOL rc = FALSE;
    BOOL enabled;

    while (exi->state & EXI_STATE_SELECTED) {
        if (!(EXI_CHAN_PARAMS[chan].cr & EXI_CR_TSTART)) {
            enabled = OSDisableInterrupts();
            if (exi->state & EXI_STATE_SELECTED) {
                CompleteTransfer(chan);
                if (__OSGetDIConfig() != 0xFF || (OSGetConsoleType() & 0xF0000000) == 0x20000000 ||
                    exi->bytesRead != 4 || (EXI_CHAN_PARAMS[chan].cpr & EXI_CPR_CLK) ||
                    (EXI_CHAN_PARAMS[chan].data != EXI_ID_USB_ADAPTER &&
                     EXI_CHAN_PARAMS[chan].data != EXI_ID_IS_DOL_VIEWER &&
                     EXI_CHAN_PARAMS[chan].data != 0x04220001) ||
                    OS_DVD_DEVICE_CODE == 0x8200) {
                    rc = TRUE;
                }
            }
            OSRestoreInterrupts(enabled);
            break;
        }
    }
    return rc;
}

void EXIClearInterrupts(EXIChannel chan, BOOL exi, BOOL tc, BOOL ext) {
    u32 cpr = EXI_CHAN_PARAMS[chan].cpr;

    cpr &= ~(EXI_CPR_EXIINT | EXI_CPR_TCINT | EXI_CPR_EXTINT) & 0x7FF;
    if (exi) {
        cpr |= EXI_CPR_EXIINT;
    }
    if (tc) {
        cpr |= EXI_CPR_TCINT;
    }
    if (ext) {
        cpr |= EXI_CPR_EXTINT;
    }
    EXI_CHAN_PARAMS[chan].cpr = cpr;
}

EXICallback EXISetExiCallback(EXIChannel chan, EXICallback callback) {
    EXIData* exi = &Ecb[chan];
    EXICallback prev;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    prev = exi->exiCallback;
    exi->exiCallback = callback;

    if (chan != EXI_CHAN_2) {
        SetExiInterruptMask(chan, exi);
    } else {
        SetExiInterruptMask(EXI_CHAN_0, &Ecb[EXI_CHAN_0]);
    }

    OSRestoreInterrupts(enabled);
    return prev;
}

static BOOL __EXIProbe(EXIChannel chan) {
    EXIData* exi = &Ecb[chan];
    BOOL enabled;
    BOOL rc;
    u32 cpr;
    s32 t;

    if (chan == EXI_CHAN_2) {
        return TRUE;
    }

    rc = TRUE;
    enabled = OSDisableInterrupts();
    cpr = EXI_CHAN_PARAMS[chan].cpr;
    if (!(exi->state & EXI_STATE_ATTACHED)) {
        if (cpr & EXI_CPR_EXTINT) {
            EXIClearInterrupts(chan, FALSE, FALSE, TRUE);
            exi->lastInsert = 0;
            OS_EXI_LAST_INSERT[chan] = 0;
        }

        if (cpr & EXI_CPR_EXT) {
            t = (s32)(OS_TICKS_TO_MSEC(OSGetTime()) / 100) + 1;
            if (OS_EXI_LAST_INSERT[chan] == 0) {
                OS_EXI_LAST_INSERT[chan] = t;
            }
            if (t - OS_EXI_LAST_INSERT[chan] < 3) {
                rc = FALSE;
            }
        } else {
            exi->lastInsert = 0;
            OS_EXI_LAST_INSERT[chan] = 0;
            rc = FALSE;
        }
    } else if (!(cpr & EXI_CPR_EXT) || (cpr & EXI_CPR_EXTINT)) {
        exi->lastInsert = 0;
        OS_EXI_LAST_INSERT[chan] = 0;
        rc = FALSE;
    }
    OSRestoreInterrupts(enabled);
    return rc;
}

BOOL EXIProbe(EXIChannel chan) {
    EXIData* exi = &Ecb[chan];
    BOOL rc;
    u32 id;

    rc = __EXIProbe(chan);
    if (rc && exi->lastInsert == 0) {
        rc = EXIGetID(chan, EXI_DEV_EXT, &id) ? TRUE : FALSE;
    }
    return rc;
}

static BOOL __EXIAttach(EXIChannel chan, EXICallback callback) {
    EXIData* exi = &Ecb[chan];
    BOOL enabled;

    enabled = OSDisableInterrupts();
    if ((exi->state & EXI_STATE_ATTACHED) || !__EXIProbe(chan)) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    EXIClearInterrupts(chan, TRUE, FALSE, FALSE);
    exi->extCallback = callback;
    __OSUnmaskInterrupts(EXI_INTR_MASK(OS_INTR_EXI_0_EXT, chan));
    exi->state |= EXI_STATE_ATTACHED;
    OSRestoreInterrupts(enabled);
    return TRUE;
}

BOOL EXIAttach(EXIChannel chan, EXICallback callback) {
    EXIData* exi = &Ecb[chan];
    BOOL enabled;
    BOOL rc;

    EXIProbe(chan);

    enabled = OSDisableInterrupts();
    if (exi->lastInsert == 0) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    rc = __EXIAttach(chan, callback);
    OSRestoreInterrupts(enabled);
    return rc;
}

BOOL EXIDetach(EXIChannel chan) {
    EXIData* exi = &Ecb[chan];
    BOOL enabled;

    enabled = OSDisableInterrupts();
    if (!(exi->state & EXI_STATE_ATTACHED)) {
        OSRestoreInterrupts(enabled);
        return TRUE;
    }
    if ((exi->state & EXI_STATE_LOCKED) && exi->dev == EXI_DEV_EXT) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    exi->state &= ~EXI_STATE_ATTACHED;
    __OSMaskInterrupts(((u32)OS_INTR_MASK(OS_INTR_EXI_0_EXI) | (u32)OS_INTR_MASK(OS_INTR_EXI_0_EXT)) >> (3 * chan));
    OSRestoreInterrupts(enabled);
    return TRUE;
}

BOOL EXISelect(EXIChannel chan, u32 dev, u32 freq) {
    EXIData* exi = &Ecb[chan];
    u32 cpr;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    if ((exi->state & EXI_STATE_SELECTED) ||
        (chan != EXI_CHAN_2 && ((dev == EXI_DEV_EXT && !(exi->state & EXI_STATE_ATTACHED) && !__EXIProbe(chan)) ||
                                !(exi->state & EXI_STATE_LOCKED) || exi->dev != dev))) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    exi->state |= EXI_STATE_SELECTED;
    cpr = EXI_CHAN_PARAMS[chan].cpr;
    cpr &= EXI_CPR_EXIINTMASK | EXI_CPR_TCINTMASK | EXI_CPR_EXTINTMASK;
    cpr |= (1 << dev) * EXI_CPR_CS0B | freq << 4;
    EXI_CHAN_PARAMS[chan].cpr = cpr;

    if (exi->state & EXI_STATE_ATTACHED) {
        switch (chan) {
        case EXI_CHAN_0:
            __OSMaskInterrupts(OS_INTR_MASK(OS_INTR_EXI_0_EXT));
            break;
        case EXI_CHAN_1:
            __OSMaskInterrupts(OS_INTR_MASK(OS_INTR_EXI_1_EXT));
            break;
        }
    }

    OSRestoreInterrupts(enabled);
    return TRUE;
}

BOOL EXIDeselect(EXIChannel chan) {
    EXIData* exi = &Ecb[chan];
    u32 cpr;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    if (!(exi->state & EXI_STATE_SELECTED)) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    exi->state &= ~EXI_STATE_SELECTED;
    cpr = EXI_CHAN_PARAMS[chan].cpr;
    EXI_CHAN_PARAMS[chan].cpr = cpr & (EXI_CPR_EXIINTMASK | EXI_CPR_TCINTMASK | EXI_CPR_EXTINTMASK);

    if (exi->state & EXI_STATE_ATTACHED) {
        switch (chan) {
        case EXI_CHAN_0:
            __OSUnmaskInterrupts(OS_INTR_MASK(OS_INTR_EXI_0_EXT));
            break;
        case EXI_CHAN_1:
            __OSUnmaskInterrupts(OS_INTR_MASK(OS_INTR_EXI_1_EXT));
            break;
        }
    }

    OSRestoreInterrupts(enabled);

    if (chan != EXI_CHAN_2 && (cpr & EXI_CPR_CS0B)) {
        return __EXIProbe(chan) ? TRUE : FALSE;
    }
    return TRUE;
}

static void EXIIntrruptHandler(s32 intr, OSContext* ctx) {
    EXIChannel chan;
    EXICallback callback;

    chan = (EXIChannel)((intr - OS_INTR_EXI_0_EXI) / 3);
    EXIClearInterrupts(chan, TRUE, FALSE, FALSE);
    callback = Ecb[chan].exiCallback;
    if (callback != NULL) {
        OSContext exceptionCtx;

        OSClearContext(&exceptionCtx);
        OSSetCurrentContext(&exceptionCtx);
        callback(chan, ctx);
        OSClearContext(&exceptionCtx);
        OSSetCurrentContext(ctx);
    }
}

static void TCIntrruptHandler(s32 intr, OSContext* ctx) {
    EXIChannel chan;
    EXIData* exi;
    EXICallback callback;

    chan = (EXIChannel)((intr - OS_INTR_EXI_0_TC) / 3);
    exi = &Ecb[chan];
    __OSMaskInterrupts(0x80000000 >> intr);
    EXIClearInterrupts(chan, FALSE, TRUE, FALSE);
    callback = exi->tcCallback;
    if (callback != NULL) {
        OSContext exceptionCtx;

        exi->tcCallback = NULL;
        CompleteTransfer(chan);

        OSClearContext(&exceptionCtx);
        OSSetCurrentContext(&exceptionCtx);
        callback(chan, ctx);
        OSClearContext(&exceptionCtx);
        OSSetCurrentContext(ctx);
    }
}

static void EXTIntrruptHandler(s32 intr, OSContext* ctx) {
    EXIChannel chan;
    EXIData* exi;
    EXICallback callback;

    chan = (EXIChannel)((intr - OS_INTR_EXI_0_EXT) / 3);
    __OSMaskInterrupts(((u32)OS_INTR_MASK(OS_INTR_EXI_0_EXI) | (u32)OS_INTR_MASK(OS_INTR_EXI_0_EXT)) >> (3 * chan));
    exi = &Ecb[chan];
    callback = exi->extCallback;
    exi->state &= ~EXI_STATE_ATTACHED;
    if (callback != NULL) {
        OSContext exceptionCtx;

        OSClearContext(&exceptionCtx);
        OSSetCurrentContext(&exceptionCtx);
        exi->extCallback = NULL;
        callback(chan, ctx);
        OSClearContext(&exceptionCtx);
        OSSetCurrentContext(ctx);
    }
}

void EXIProbeReset(void) {
    OS_EXI_LAST_INSERT[0] = OS_EXI_LAST_INSERT[1] = 0;
    Ecb[EXI_CHAN_0].lastInsert = Ecb[EXI_CHAN_1].lastInsert = 0;
    __EXIProbe(EXI_CHAN_0);
    __EXIProbe(EXI_CHAN_1);
}

void EXIInit(void) {
    u32 id;

    while ((EXI_CHAN_PARAMS[EXI_CHAN_0].cr & EXI_CR_TSTART) == EXI_CR_TSTART ||
           (EXI_CHAN_PARAMS[EXI_CHAN_1].cr & EXI_CR_TSTART) == EXI_CR_TSTART ||
           (EXI_CHAN_PARAMS[EXI_CHAN_2].cr & EXI_CR_TSTART) == EXI_CR_TSTART) {
    }

    __OSMaskInterrupts(OS_INTR_MASK(OS_INTR_EXI_0_EXI) | OS_INTR_MASK(OS_INTR_EXI_0_TC) |
                       OS_INTR_MASK(OS_INTR_EXI_0_EXT) | OS_INTR_MASK(OS_INTR_EXI_1_EXI) |
                       OS_INTR_MASK(OS_INTR_EXI_1_TC) | OS_INTR_MASK(OS_INTR_EXI_1_EXT) |
                       OS_INTR_MASK(OS_INTR_EXI_2_EXI) | OS_INTR_MASK(OS_INTR_EXI_2_TC));

    EXI_CHAN_PARAMS[EXI_CHAN_0].cpr = 0;
    EXI_CHAN_PARAMS[EXI_CHAN_1].cpr = 0;
    EXI_CHAN_PARAMS[EXI_CHAN_2].cpr = 0;
    EXI_CHAN_PARAMS[EXI_CHAN_0].cpr = EXI_CPR_ROMDIS;

    __OSSetInterruptHandler(OS_INTR_EXI_0_EXI, EXIIntrruptHandler);
    __OSSetInterruptHandler(OS_INTR_EXI_0_TC, TCIntrruptHandler);
    __OSSetInterruptHandler(OS_INTR_EXI_0_EXT, EXTIntrruptHandler);
    __OSSetInterruptHandler(OS_INTR_EXI_1_EXI, EXIIntrruptHandler);
    __OSSetInterruptHandler(OS_INTR_EXI_1_TC, TCIntrruptHandler);
    __OSSetInterruptHandler(OS_INTR_EXI_1_EXT, EXTIntrruptHandler);
    __OSSetInterruptHandler(OS_INTR_EXI_2_EXI, EXIIntrruptHandler);
    __OSSetInterruptHandler(OS_INTR_EXI_2_TC, TCIntrruptHandler);

    EXIGetID(EXI_CHAN_0, EXI_DEV_NET, &IDSerialPort1);

    if (__OSInIPL) {
        EXIProbeReset();
    } else if (EXIGetID(EXI_CHAN_0, EXI_DEV_EXT, &id) && id == 0x07010000) {
        __OSEnableBarnacle(EXI_CHAN_1, EXI_DEV_EXT);
    } else if (EXIGetID(EXI_CHAN_1, EXI_DEV_EXT, &id) && id == 0x07010000) {
        __OSEnableBarnacle(EXI_CHAN_0, EXI_DEV_NET);
    }

    OSRegisterVersion(__EXIVersion);
}

BOOL EXILock(EXIChannel chan, u32 dev, EXICallback callback) {
    EXIData* exi = &Ecb[chan];
    BOOL enabled;
    s32 i;

    enabled = OSDisableInterrupts();
    if (exi->state & EXI_STATE_LOCKED) {
        if (callback != NULL) {
            for (i = 0; i < exi->numItems; i++) {
                if (exi->items[i].dev == dev) {
                    OSRestoreInterrupts(enabled);
                    return FALSE;
                }
            }
            exi->items[exi->numItems].callback = callback;
            exi->items[exi->numItems].dev = dev;
            exi->numItems++;
        }
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    exi->state |= EXI_STATE_LOCKED;
    exi->dev = dev;
    SetExiInterruptMask(chan, exi);
    OSRestoreInterrupts(enabled);
    return TRUE;
}

BOOL EXIUnlock(EXIChannel chan) {
    EXIData* exi = &Ecb[chan];
    BOOL enabled;
    EXICallback callback;

    enabled = OSDisableInterrupts();
    if (!(exi->state & EXI_STATE_LOCKED)) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    exi->state &= ~EXI_STATE_LOCKED;
    SetExiInterruptMask(chan, exi);
    if (exi->numItems > 0) {
        callback = exi->items[0].callback;
        if (--exi->numItems > 0) {
            memmove(&exi->items[0], &exi->items[1], exi->numItems * sizeof(EXIItem));
        }
        callback(chan, NULL);
    }
    OSRestoreInterrupts(enabled);
    return TRUE;
}

static void UnlockedHandler(EXIChannel chan, OSContext* ctx) {
    u32 id;

    EXIGetID(chan, EXI_DEV_EXT, &id);
}

s32 EXIGetID(EXIChannel chan, u32 dev, u32* out) {
    EXIData* exi = &Ecb[chan];
    BOOL err;
    u32 cmd;
    s32 startTime;
    BOOL enabled;

    if (chan == EXI_CHAN_0 && dev == EXI_DEV_NET && IDSerialPort1 != 0) {
        *out = IDSerialPort1;
        return 1;
    }

    if (chan < EXI_CHAN_2 && dev == EXI_DEV_EXT) {
        if (!__EXIProbe(chan)) {
            return 0;
        }
        if (exi->lastInsert == OS_EXI_LAST_INSERT[chan]) {
            *out = exi->id;
            return exi->lastInsert;
        }
        if (!__EXIAttach(chan, NULL)) {
            return 0;
        }
        startTime = OS_EXI_LAST_INSERT[chan];
    }

    enabled = OSDisableInterrupts();
    err = !EXILock(chan, dev, chan < EXI_CHAN_2 && dev == EXI_DEV_EXT ? UnlockedHandler : NULL);
    if (!err) {
        err = !EXISelect(chan, dev, EXI_FREQ_1MHZ);
        if (!err) {
            cmd = 0;
            err |= !EXIImm(chan, &cmd, 2, EXI_WRITE, NULL);
            err |= !EXISync(chan);
            err |= !EXIImm(chan, out, sizeof(u32), EXI_READ, NULL);
            err |= !EXISync(chan);
            err |= !EXIDeselect(chan);
        }
        EXIUnlock(chan);
    }
    OSRestoreInterrupts(enabled);

    if (chan < EXI_CHAN_2 && dev == EXI_DEV_EXT) {
        EXIDetach(chan);
        enabled = OSDisableInterrupts();
        err |= startTime != OS_EXI_LAST_INSERT[chan];
        if (!err) {
            exi->id = *out;
            exi->lastInsert = startTime;
        }
        OSRestoreInterrupts(enabled);
        return err ? 0 : exi->lastInsert;
    }
    return err ? FALSE : TRUE;
}
