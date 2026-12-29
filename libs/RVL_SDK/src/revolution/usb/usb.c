#include <revolution/IPC.h>
#include <revolution/OS.h>
#include <revolution/USB.h>

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define IUSB_HEAP_SIZE 0x4000
#define IUSB_ALIGN 32
#define IUSB_MAX_CLEAN 8

// USB is little endian
#define USB_SWAP16(x) (((x) & 0xFF) << 8 | ((x) & 0xFF00) >> 8)

// Types of the vectored requests to the USB drivers of IOS
#define IUSB_IOCTLV_CTRL_MSG 0
#define IUSB_IOCTLV_BLK_MSG 1
#define IUSB_IOCTLV_INTR_MSG 2
#define IUSB_IOCTLV_ISO_MSG 9
#define IUSB_IOCTLV_LONG_BLK_MSG 10
#define IUSB_IOCTLV_GET_DEVICE_LIST 12
#define IUSB_IOCTL_REMOVAL_NOTIFY 26
#define IUSB_IOCTLV_INSERTION_NOTIFY_CLASS 28
#define IUSB_IOCTLV_INSERTION_NOTIFY_ID 30

// Longest transfer of the short bulk messages
#define IUSB_SHORT_BLK_MAX 0xFFFF

// Longest packet of a full speed device
#define IUSB_ISO_PACKET_MAX 1023

// Standard request for a descriptor
#define USB_REQTYPE_DEVICE_TO_HOST 0x80
#define USB_REQUEST_GET_DESCRIPTOR 6
#define USB_DESCRIPTOR_DEVICE 1
#define USB_DESCRIPTOR_STRING 3
#define USB_DEVICE_DESCRIPTOR_SIZE 18
#define USB_STRING_DESCRIPTOR_MAX 256

typedef struct IUSBRequest {
    USBCallback callback;        // at 0x0
    USBISOCallback isoCallback;  // at 0x4
    void* callbackArg;           // at 0x8
    void* isoCallbackArg;        // at 0xC
    char unk10[0x14 - 0x10];     //
    void* clean[IUSB_MAX_CLEAN]; // at 0x14
    u32 nclean;                  // at 0x34
    char unk38[0x40 - 0x38];     //
    union {
        char path[64];
        struct {
            void* buffer;
            u16 length;
        };
    }; // at 0x40
} IUSBRequest;

static s32 hId = -1;           // heap handle; named as in the public decompilations
void* lo = NULL;               // start of the heap in the IPC arena
void* hi = NULL;               // end of the IPC arena
static u8 s_usb_log = FALSE;   // log output on
static u8 s_usb_err = TRUE;    // error output on

void USB_LOG(const char* msg, ...) {
    va_list list;

    if (s_usb_log) {
        OSReport("USB: ");
        va_start(list, msg);
        vprintf(msg, list);
        va_end(list);
    }
}

void USB_ERR(const char* msg, ...) {
    va_list list;

    if (s_usb_err) {
        OSReport("USB ERR: ");
        va_start(list, msg);
        vprintf(msg, list);
        va_end(list);
    }
}

static inline void* iusbAlloc(u32 size) {
    void* block = iosAllocAligned(hId, size, IUSB_ALIGN);

    if (block == NULL) {
        USB_ERR("iosAllocAligned(%d, %u) failed: %d\n", hId, size, block);
    }
    return block;
}

static inline void iusbFree(void* block) {
    if (block != NULL) {
        s32 error = iosFree(hId, block);

        if (error < 0) {
            USB_ERR("iosFree(%d, 0x%x) failed: %d\n", hId, block, error);
        }
    }
}

IPCResult IUSB_OpenLib(void) {
    s32 result = IPC_RESULT_OK;
    BOOL enabled = OSDisableInterrupts();

    if (hId != -1) {
        USB_LOG("Library is already initialized. Heap Id = %d\n", hId);
        goto out;
    }

    if (lo == NULL) {
        lo = IPCGetBufferLo();
        hi = IPCGetBufferHi();

        USB_LOG("iusb size: %d lo: %x hi: %x\n", sizeof(IUSBRequest), lo,
                hi);

        if ((u8*)lo + IUSB_HEAP_SIZE > (u8*)hi) {
            USB_ERR("Not enough IPC arena\n");
            result = IPC_RESULT_ALLOC_FAILED;
            goto out;
        }

        IPCSetBufferLo((u8*)lo + IUSB_HEAP_SIZE);
    }

    hId = iosCreateHeap(lo, IUSB_HEAP_SIZE);
    if (hId < 0) {
        USB_ERR("Not enough heaps\n");
        result = IPC_RESULT_ALLOC_FAILED;
    }

out:
    OSRestoreInterrupts(enabled);
    return result;
}

IPCResult IUSB_CloseLib(void) {
    return IPC_RESULT_OK;
}

static s32 _intrBlkCtrlIsoCb(s32 result, void* arg) {
    u32 i;
    IUSBRequest* req = arg;

    USB_LOG("_intrBlkCtrlIsoCb returned: %d\n", result);
    USB_LOG("_intrBlkCtrlIsoCb: nclean = %d\n", req->nclean);

    if (req->nclean != 2 && req->nclean != 3 && req->nclean != 4 &&
        req->nclean != 7 && req->nclean != 0) {
        USB_ERR("__intrBlkCtrlIsoCb: got invalid nclean\n");
    } else {
        for (i = 0; i < req->nclean; i++) {
            USB_LOG("Freeing clean[%d] = %x\n", i, req->clean[i]);
            iusbFree(req->clean[i]);
        }

        req->nclean = 0;
    }

    USB_LOG("cb = %x cbArg = %x\n", req->callback, req->callbackArg);

    if (req->callback != NULL) {
        req->callback(result, req->callbackArg);
    } else if (req->isoCallback != NULL) {
        USB_LOG("calling iso callback\n");
        req->isoCallback(result, req->isoCallbackArg, req->callbackArg);
    }

    iusbFree(req);
    return result;
}

IPCResult IUSB_OpenDeviceIds(const char* interface, u16 vid, u16 pid,
                             IPCResult* resultOut) {
    s32 result;
    IUSBRequest* req = NULL;

    if (resultOut == NULL) {
        result = IPC_RESULT_INVALID_INTERNAL;
        goto out;
    }

    req = iusbAlloc(sizeof(IUSBRequest));
    if (req == NULL) {
        USB_ERR("OpenDeviceIds: Not enough memory\n");
        result = IPC_RESULT_ALLOC_FAILED;
        goto out;
    }

    memset(req, 0, sizeof(IUSBRequest));
    snprintf(req->path, sizeof(req->path), "/dev/usb/%s/%x/%x", interface, vid,
             pid);
    USB_LOG("OpenDevice - %s\n", req->path);

    result = IOS_Open(req->path, IPC_OPEN_NONE);
    USB_LOG("OpenDevice returned: %d\n", result);
    *resultOut = result;

out:
    iusbFree(req);
    return result;
}

// Removed by the linker. Reconstructed from the texts at 0x807B8C78 and
// 0x807B8C84; the name and body are not proven.
IPCResult IUSB_OpenDeviceIdsAsync(const char* interface, u16 vid, u16 pid,
                                  USBCallback callback, void* callbackArg) {
    s32 result;
    IUSBRequest* req;

    USB_LOG("OpenDevice\n");

    req = iusbAlloc(sizeof(IUSBRequest));
    if (req == NULL) {
        USB_ERR("OpenDeviceIdsAsync: Not enough memory\n");
        result = IPC_RESULT_ALLOC_FAILED;
        goto out;
    }

    memset(req, 0, sizeof(IUSBRequest));
    req->callback = callback;
    req->callbackArg = callbackArg;
    snprintf(req->path, sizeof(req->path), "/dev/usb/%s/%x/%x", interface, vid,
             pid);

    result = IOS_OpenAsync(req->path, IPC_OPEN_NONE, _intrBlkCtrlIsoCb, req);
    USB_LOG("OpenDevice returned: %d\n", result);
    if (result < 0) {
        iusbFree(req);
    }

out:
    return result;
}

// Removed by the linker. Reconstructed from the texts at 0x807B8CAC and
// 0x807B8CBC, which stand before the one of IUSB_CloseDeviceAsync; the name and
// body are not proven.
IPCResult IUSB_CloseDevice(s32 fd) {
    s32 result;

    USB_LOG("CloseDevice\n");
    result = IOS_Close(fd);
    USB_LOG("CloseDevice returned: %d\n", result);

    return result;
}

IPCResult IUSB_CloseDeviceAsync(s32 fd, USBCallback callback,
                                void* callbackArg) {
    s32 result;
    IUSBRequest* req;

    USB_LOG("CloseDevice\n");

    req = iusbAlloc(sizeof(IUSBRequest));
    if (req == NULL) {
        USB_ERR("CloseDeviceAsync: Not enough memory\n");
        result = IPC_RESULT_ALLOC_FAILED;
        goto out;
    }

    memset(req, 0, sizeof(IUSBRequest));
    req->callback = callback;
    req->callbackArg = callbackArg;
    req->nclean = 0;

    result = IOS_CloseAsync(fd, _intrBlkCtrlIsoCb, req);
    USB_LOG("CloseDevice returned: %d\n", result);
    if (result < 0) {
        iusbFree(req);
    }

out:
    return result;
}

// Removed by the linker. Reconstructed from the text at 0x807B8D00; the
// body is not proven.
static s32 openDevice(const char* path) {
    s32 result;
    IUSBRequest* req = iusbAlloc(sizeof(IUSBRequest));

    if (req == NULL) {
        USB_ERR("openDevice: Not enough memory\n");
        return IPC_RESULT_ALLOC_FAILED;
    }

    memset(req, 0, sizeof(IUSBRequest));
    strncpy(req->path, path, sizeof(req->path) - 1);
    result = IOS_Open(req->path, IPC_OPEN_NONE);
    iusbFree(req);

    return result;
}

// Removed by the linker. Reconstructed from the text at 0x807B8D20; the
// body is not proven.
IPCResult IUSB_GetDeviceList(const char* path, void* list, u8 max, u8 devClass,
                             u8* count) {
    s32 result;
    s32 fd;
    IPCIOVector* vectors;
    u8* maxArg;
    u8* classArg;
    u8* countArg;

    fd = openDevice(path);
    if (fd < 0) {
        return fd;
    }

    vectors = iusbAlloc(4 * IUSB_ALIGN);
    maxArg = iusbAlloc(IUSB_ALIGN);
    classArg = iusbAlloc(IUSB_ALIGN);
    countArg = iusbAlloc(IUSB_ALIGN);

    if (vectors == NULL || maxArg == NULL || classArg == NULL ||
        countArg == NULL) {
        USB_ERR("getDeviceList: Not enough memory\n");
        result = IPC_RESULT_ALLOC_FAILED;
        goto out;
    }

    *maxArg = max;
    *classArg = devClass;

    vectors[0].base = maxArg;
    vectors[0].length = sizeof(u8);
    vectors[1].base = classArg;
    vectors[1].length = sizeof(u8);
    vectors[2].base = countArg;
    vectors[2].length = sizeof(u8);
    vectors[3].base = list;
    vectors[3].length = max * 8;

    DCFlushRange(maxArg, IUSB_ALIGN);
    DCFlushRange(classArg, IUSB_ALIGN);
    DCFlushRange(vectors, 4 * IUSB_ALIGN);

    result = IOS_Ioctlv(fd, IUSB_IOCTLV_GET_DEVICE_LIST, 2, 2, vectors);
    *count = *countArg;

out:
    iusbFree(maxArg);
    iusbFree(classArg);
    iusbFree(countArg);
    iusbFree(vectors);
    IOS_Close(fd);

    return result;
}

static s32 __LongBlkMsgInt(s32 fd, u32 endpoint, u32 length, void* buffer,
                           USBCallback callback, void* callbackArg, u8 async) {
    s32 result;
    IPCIOVector* vectors;
    u8* endpointArg;
    u32* lengthArg;
    IUSBRequest* req;

    vectors = iusbAlloc(3 * IUSB_ALIGN);
    endpointArg = iusbAlloc(IUSB_ALIGN);
    lengthArg = iusbAlloc(IUSB_ALIGN);

    if (vectors == NULL || endpointArg == NULL || lengthArg == NULL) {
        USB_ERR("__LongBlkMsgInt: Not enough memory\n");
        result = IPC_RESULT_ALLOC_FAILED;
        goto out;
    }

    *endpointArg = endpoint;
    *lengthArg = length;

    vectors[0].base = endpointArg;
    vectors[0].length = sizeof(u8);
    vectors[1].base = lengthArg;
    vectors[1].length = sizeof(u32);
    vectors[2].base = buffer;
    vectors[2].length = length;

    DCFlushRange(endpointArg, IUSB_ALIGN);
    DCFlushRange(lengthArg, IUSB_ALIGN);
    DCFlushRange(vectors, 3 * IUSB_ALIGN);

    if (!async) {
        result = IOS_Ioctlv(fd, IUSB_IOCTLV_LONG_BLK_MSG, 2, 1, vectors);
        USB_LOG("Long bulk ioctl returned: %d\n", result);
        goto out;
    }

    req = iusbAlloc(sizeof(IUSBRequest));
    if (req == NULL) {
        USB_ERR("LongBlkMsgInt (async): Not enough memory\n");
        result = IPC_RESULT_ALLOC_FAILED;
        goto out;
    }

    memset(req, 0, sizeof(IUSBRequest));
    req->callback = callback;
    req->callbackArg = callbackArg;
    USB_LOG("longblkmsg: cb = 0x%x cbArg = 0x%x\n", callback, callbackArg);
    req->nclean = 3;
    req->clean[0] = endpointArg;
    req->clean[1] = lengthArg;
    req->clean[2] = vectors;
    req->buffer = buffer;
    req->length = length;

    result = IOS_IoctlvAsync(fd, IUSB_IOCTLV_LONG_BLK_MSG, 2, 1, vectors,
                             _intrBlkCtrlIsoCb, req);
    if (result >= 0) {
        goto done;
    }

    if (result == IPC_RESULT_ALLOC_FAILED) {
        OSReport("%s: IoctlvAsync returned error %d\n", __FUNCTION__, result);
    }
    iusbFree(req);

out:
    iusbFree(endpointArg);
    iusbFree(lengthArg);
    iusbFree(vectors);

done:
    return result;
}

static s32 __IntrBlkMsgInt(s32 fd, u32 endpoint, u32 length, void* buffer,
                           s32 type, USBCallback callback, void* callbackArg,
                           u8 async) {
    s32 result;
    IPCIOVector* vectors;
    u8* endpointArg;
    u16* lengthArg;
    IUSBRequest* req;

    vectors = iusbAlloc(3 * IUSB_ALIGN);
    endpointArg = iusbAlloc(IUSB_ALIGN);
    lengthArg = iusbAlloc(IUSB_ALIGN);

    if (vectors == NULL || endpointArg == NULL || lengthArg == NULL) {
        USB_ERR("__IntrBlkMsgInt: Not enough memory\n");
        result = IPC_RESULT_ALLOC_FAILED;
        goto out;
    }

    *endpointArg = endpoint;
    *lengthArg = length;

    vectors[0].base = endpointArg;
    vectors[0].length = sizeof(u8);
    vectors[1].base = lengthArg;
    vectors[1].length = sizeof(u16);
    vectors[2].base = buffer;
    vectors[2].length = length;

    DCFlushRange(endpointArg, IUSB_ALIGN);
    DCFlushRange(lengthArg, IUSB_ALIGN);
    DCFlushRange(vectors, 3 * IUSB_ALIGN);

    if (!async) {
        result = IOS_Ioctlv(fd, type, 2, 1, vectors);
        USB_LOG("intr/blk ioctl returned: %d\n", result);
        goto out;
    }

    req = iusbAlloc(sizeof(IUSBRequest));
    if (req == NULL) {
        USB_ERR("IntBlkMsgInt (async): Not enough memory\n");
        result = IPC_RESULT_ALLOC_FAILED;
        goto out;
    }

    memset(req, 0, sizeof(IUSBRequest));
    req->callback = callback;
    req->callbackArg = callbackArg;
    USB_LOG("intrblkmsg: cb = 0x%x cbArg = 0x%x\n", callback, callbackArg);
    req->nclean = 3;
    req->clean[0] = endpointArg;
    req->clean[1] = lengthArg;
    req->clean[2] = vectors;
    req->buffer = buffer;
    req->length = length;

    result =
        IOS_IoctlvAsync(fd, type, 2, 1, vectors, _intrBlkCtrlIsoCb, req);
    if (result >= 0) {
        goto done;
    }

    if (result == IPC_RESULT_ALLOC_FAILED) {
        OSReport("%s: IoctlvAsync returned error %d\n", __FUNCTION__, result);
    }
    iusbFree(req);

out:
    iusbFree(endpointArg);
    iusbFree(lengthArg);
    iusbFree(vectors);

done:
    return result;
}

IPCResult IUSB_ReadIntrMsgAsync(s32 fd, u32 endpoint, u32 length, void* buffer,
                                USBCallback callback, void* callbackArg) {
    DCInvalidateRange(buffer, length);
    return __IntrBlkMsgInt(fd, endpoint, length, buffer, IUSB_IOCTLV_INTR_MSG,
                           callback, callbackArg, TRUE);
}

// Removed by the linker. Reconstructed from the texts at 0x807B8EB4 and
// 0x807B8EEC, and from the synchronous half of __IntrBlkMsgInt and
// __LongBlkMsgInt; the name and body are not proven.
IPCResult IUSB_ReadBlkMsg(s32 fd, u32 endpoint, u32 length, void* buffer) {
    DCInvalidateRange(buffer, length);

    if (length <= IUSB_SHORT_BLK_MAX) {
        USB_LOG("calling short blk transfer fn: buflen = %u limit = %u\n",
                length, IUSB_SHORT_BLK_MAX);
        return __IntrBlkMsgInt(fd, endpoint, length, buffer,
                               IUSB_IOCTLV_BLK_MSG, NULL, NULL, FALSE);
    }

    USB_LOG("calling long blk transfer fn: buflen = %u limit = %u\n", length,
            IUSB_SHORT_BLK_MAX);
    return __LongBlkMsgInt(fd, endpoint, length, buffer, NULL, NULL, FALSE);
}

IPCResult IUSB_ReadBlkMsgAsync(s32 fd, u32 endpoint, u32 length, void* buffer,
                               USBCallback callback, void* callbackArg) {
    DCInvalidateRange(buffer, length);

    if (length <= 0xFFFF) {
        return __IntrBlkMsgInt(fd, endpoint, length, buffer,
                               IUSB_IOCTLV_BLK_MSG, callback, callbackArg,
                               TRUE);
    }

    return __LongBlkMsgInt(fd, endpoint, length, buffer, callback, callbackArg,
                           TRUE);
}

IPCResult IUSB_WriteBlkMsgAsync(s32 fd, u32 endpoint, u32 length,
                                const void* buffer, USBCallback callback,
                                void* callbackArg) {
    DCFlushRange(buffer, length);

    if (length <= 0xFFFF) {
        return __IntrBlkMsgInt(fd, endpoint, length, (void*)buffer,
                               IUSB_IOCTLV_BLK_MSG, callback, callbackArg,
                               TRUE);
    }

    return __LongBlkMsgInt(fd, endpoint, length, (void*)buffer, callback,
                           callbackArg, TRUE);
}

static s32 __CtrlMsgInt(s32 fd, u8 requestType, u8 request, u16 value,
                        u16 index, u16 length, void* buffer,
                        USBCallback callback, void* callbackArg, u8 async) {
    s32 result;
    IPCIOVector* vectors;
    u8* requestTypeArg;
    u8* requestArg;
    u8* unkArg;
    u16* valueArg;
    u16* indexArg;
    u16* lengthArg;
    IUSBRequest* req;

    if ((buffer == NULL && length != 0) || (u32)buffer % IUSB_ALIGN != 0) {
        result = IPC_RESULT_INVALID_INTERNAL;
        USB_ERR("ctrlmsg: bad data buffer\n");
        goto done;
    }

    vectors = iusbAlloc(7 * IUSB_ALIGN);
    requestTypeArg = iusbAlloc(IUSB_ALIGN);
    requestArg = iusbAlloc(IUSB_ALIGN);
    unkArg = iusbAlloc(IUSB_ALIGN);
    valueArg = iusbAlloc(IUSB_ALIGN);
    indexArg = iusbAlloc(IUSB_ALIGN);
    lengthArg = iusbAlloc(IUSB_ALIGN);

    if (requestTypeArg == NULL || requestArg == NULL || unkArg == NULL ||
        valueArg == NULL || indexArg == NULL || lengthArg == NULL ||
        vectors == NULL) {
        USB_ERR("Ctrl Msg: Not enough memory\n");
        result = IPC_RESULT_ALLOC_FAILED;
        goto out;
    }

    *requestTypeArg = requestType;
    *requestArg = request;
    *valueArg = USB_SWAP16(value);
    *indexArg = USB_SWAP16(index);
    *lengthArg = USB_SWAP16(length);
    *unkArg = 0;

    vectors[0].base = requestTypeArg;
    vectors[0].length = sizeof(u8);
    vectors[1].base = requestArg;
    vectors[1].length = sizeof(u8);
    vectors[2].base = valueArg;
    vectors[2].length = sizeof(u16);
    vectors[3].base = indexArg;
    vectors[3].length = sizeof(u16);
    vectors[4].base = lengthArg;
    vectors[4].length = sizeof(u16);
    vectors[5].base = unkArg;
    vectors[5].length = sizeof(u8);
    vectors[6].base = buffer;
    vectors[6].length = length;

    DCFlushRange(requestTypeArg, IUSB_ALIGN);
    DCFlushRange(requestArg, IUSB_ALIGN);
    DCFlushRange(unkArg, IUSB_ALIGN);
    DCFlushRange(valueArg, IUSB_ALIGN);
    DCFlushRange(indexArg, IUSB_ALIGN);
    DCFlushRange(lengthArg, IUSB_ALIGN);
    DCFlushRange(vectors, 7 * IUSB_ALIGN);

    if (!async) {
        result = IOS_Ioctlv(fd, IUSB_IOCTLV_CTRL_MSG, 6, 1, vectors);
        goto out;
    }

    req = iusbAlloc(sizeof(IUSBRequest));
    if (req == NULL) {
        USB_ERR("CtrlMsgInt (async): Not enough memory\n");
        result = IPC_RESULT_ALLOC_FAILED;
        goto out;
    }

    memset(req, 0, sizeof(IUSBRequest));
    req->callback = callback;
    req->callbackArg = callbackArg;
    USB_LOG("ctrlmsgint: cb = 0x%x cbArg = 0x%x\n", callback, callbackArg);
    req->nclean = 7;
    req->clean[0] = requestTypeArg;
    req->clean[1] = requestArg;
    req->clean[2] = valueArg;
    req->clean[3] = indexArg;
    req->clean[4] = lengthArg;
    req->clean[5] = unkArg;
    req->clean[6] = vectors;
    req->buffer = buffer;
    req->length = length;

    result = IOS_IoctlvAsync(fd, IUSB_IOCTLV_CTRL_MSG, 6, 1, vectors,
                             _intrBlkCtrlIsoCb, req);
    USB_LOG("Ctrl Msg async returned: %d\n", result);
    if (result >= 0) {
        goto done;
    }
    iusbFree(req);

out:
    iusbFree(requestTypeArg);
    iusbFree(requestArg);
    iusbFree(valueArg);
    iusbFree(indexArg);
    iusbFree(lengthArg);
    iusbFree(unkArg);
    iusbFree(vectors);

done:
    return result;
}

IPCResult IUSB_WriteCtrlMsgAsync(s32 fd, u8 requestType, u8 request, u16 value,
                                 u16 index, u16 length, void* buffer,
                                 USBCallback callback, void* callbackArg) {
    DCFlushRange(buffer, length);
    return __CtrlMsgInt(fd, requestType, request, value, index, length, buffer,
                        callback, callbackArg, TRUE);
}

// Removed by the linker. Reconstructed from the texts at 0x807B9008 and
// 0x807B9070, whose helper this is; the name and body are not proven. Gives the
// length of the text, or -1.
static s32 __UnicodeToAscii(const u8* descriptor, char* text, u32 size) {
    u32 i;
    u32 length;

    if (descriptor[1] != USB_DESCRIPTOR_STRING || descriptor[0] < 2) {
        return -1;
    }

    length = (descriptor[0] - 2) / 2;
    if (length + 1 > size) {
        return -1;
    }

    for (i = 0; i < length; i++) {
        text[i] = descriptor[2 + i * 2];
    }
    text[length] = '\0';

    return length;
}

// Removed by the linker. Reconstructed from the texts at
// 0x807B8FCC-0x807B9038, the name from the one at 0x807B9094; the body is not
// proven.
static void _GetStrCb(IPCResult result, void* arg) {
    IUSBRequest* req = arg;

    USB_LOG("GetStrCb returned: %d\n", result);
    USB_LOG("GetStrCb: buf = 0x%x buflen = %u\n", req->buffer, req->length);

    if (result >= 0) {
        result = __UnicodeToAscii(req->clean[0], req->buffer, req->length);
        if (result < 0) {
            USB_ERR("Failed to convert buffer from unicode 2 ascii\n");
        }
    }

    if (req->callback != NULL) {
        USB_LOG("calling cb 0x%x with arg 0x%x\n", req->callback,
                req->callbackArg);
        req->callback(result, req->callbackArg);
    }

    iusbFree(req->clean[0]);
    iusbFree(req);
}

// Removed by the linker. Reconstructed from the texts at 0x807B9058 and
// 0x807B9070; the name and body are not proven.
IPCResult IUSB_GetAsciiStr(s32 fd, u8 index, u16 language, char* text,
                           u16 size) {
    s32 result;
    u8* descriptor = iusbAlloc(USB_STRING_DESCRIPTOR_MAX);

    if (descriptor == NULL) {
        return IPC_RESULT_ALLOC_FAILED;
    }

    DCInvalidateRange(descriptor, USB_STRING_DESCRIPTOR_MAX);
    result = __CtrlMsgInt(fd, USB_REQTYPE_DEVICE_TO_HOST,
                          USB_REQUEST_GET_DESCRIPTOR,
                          USB_DESCRIPTOR_STRING << 8 | index, language,
                          USB_STRING_DESCRIPTOR_MAX, descriptor, NULL, NULL,
                          FALSE);
    if (result < 0) {
        USB_ERR("Failed __CtrlMsg: %d", result);
        goto out;
    }

    result = __UnicodeToAscii(descriptor, text, size);
    if (result < 0) {
        USB_ERR("Failed to convert unicode 2 ascii\n");
    }

out:
    iusbFree(descriptor);
    return result;
}

// Removed by the linker. Reconstructed from the texts at
// 0x807B9094-0x807B90D0; the body is not proven.
IPCResult IUSB_GetAsciiStrAsync(s32 fd, u8 index, u16 language, char* text,
                                u16 size, USBCallback callback,
                                void* callbackArg) {
    s32 result;
    IUSBRequest* req;
    u8* descriptor;

    USB_LOG("GetStr - _GetStrCb\n");

    req = iusbAlloc(sizeof(IUSBRequest));
    descriptor = iusbAlloc(USB_STRING_DESCRIPTOR_MAX);
    if (req == NULL || descriptor == NULL) {
        USB_ERR(" GetAsciiStrAsync: Not enough memory\n");
        result = IPC_RESULT_ALLOC_FAILED;
        goto out;
    }

    memset(req, 0, sizeof(IUSBRequest));
    req->callback = callback;
    req->callbackArg = callbackArg;
    req->clean[0] = descriptor;
    req->buffer = text;
    req->length = size;

    DCInvalidateRange(descriptor, USB_STRING_DESCRIPTOR_MAX);
    result = __CtrlMsgInt(fd, USB_REQTYPE_DEVICE_TO_HOST,
                          USB_REQUEST_GET_DESCRIPTOR,
                          USB_DESCRIPTOR_STRING << 8 | index, language,
                          USB_STRING_DESCRIPTOR_MAX, descriptor, _GetStrCb,
                          req, TRUE);
    if (result >= 0) {
        goto done;
    }
    USB_ERR("__CtrlMsgInt failed %d\n", result);

out:
    iusbFree(descriptor);
    iusbFree(req);

done:
    return result;
}

// Removed by the linker. Reconstructed from the text at 0x807B90E8, the name
// from the one at 0x807B914C; the body is not proven.
static void _GetDescrCb(IPCResult result, void* arg) {
    IUSBRequest* req = arg;

    USB_LOG("GetDescrCb returned: %d\n", result);

    if (result >= 0) {
        memcpy(req->buffer, req->clean[0], req->length);
    }
    if (req->callback != NULL) {
        req->callback(result, req->callbackArg);
    }

    iusbFree(req->clean[0]);
    iusbFree(req);
}

// Removed by the linker. Reconstructed from the texts at
// 0x807B9104-0x807B9138; the body is not proven.
IPCResult IUSB_GetDevDescr(s32 fd, void* buffer) {
    s32 result;
    u8* descriptor;

    USB_LOG("GetDevDescr\n");

    descriptor = iusbAlloc(IUSB_ALIGN);
    if (descriptor == NULL) {
        USB_ERR("GetDevDescr: Not enough memory\n");
        return IPC_RESULT_ALLOC_FAILED;
    }

    DCInvalidateRange(descriptor, IUSB_ALIGN);
    result = __CtrlMsgInt(fd, USB_REQTYPE_DEVICE_TO_HOST,
                          USB_REQUEST_GET_DESCRIPTOR,
                          USB_DESCRIPTOR_DEVICE << 8, 0,
                          USB_DEVICE_DESCRIPTOR_SIZE, descriptor, NULL, NULL,
                          FALSE);
    USB_LOG("GetDevDescr: %d\n", result);
    if (result >= 0) {
        memcpy(buffer, descriptor, USB_DEVICE_DESCRIPTOR_SIZE);
    }

    iusbFree(descriptor);
    return result;
}

// Removed by the linker. Reconstructed from the texts at 0x807B914C and
// 0x807B9168; the body is not proven.
IPCResult IUSB_GetDevDescrAsync(s32 fd, void* buffer, USBCallback callback,
                                void* callbackArg) {
    s32 result;
    IUSBRequest* req;
    u8* descriptor;

    USB_LOG("GetDevDescr - _GetDescrCb\n");

    req = iusbAlloc(sizeof(IUSBRequest));
    descriptor = iusbAlloc(IUSB_ALIGN);
    if (req == NULL || descriptor == NULL) {
        USB_ERR("GetDevDescrAsync: Not enough memory\n");
        result = IPC_RESULT_ALLOC_FAILED;
        goto out;
    }

    memset(req, 0, sizeof(IUSBRequest));
    req->callback = callback;
    req->callbackArg = callbackArg;
    req->clean[0] = descriptor;
    req->buffer = buffer;
    req->length = USB_DEVICE_DESCRIPTOR_SIZE;

    DCInvalidateRange(descriptor, IUSB_ALIGN);
    result = __CtrlMsgInt(fd, USB_REQTYPE_DEVICE_TO_HOST,
                          USB_REQUEST_GET_DESCRIPTOR,
                          USB_DESCRIPTOR_DEVICE << 8, 0,
                          USB_DEVICE_DESCRIPTOR_SIZE, descriptor, _GetDescrCb,
                          req, TRUE);
    if (result >= 0) {
        goto done;
    }

out:
    iusbFree(descriptor);
    iusbFree(req);

done:
    return result;
}

// Removed by the linker. Reconstructed from the text at 0x807B9190; the body
// is not proven.
IPCResult IUSB_DeviceRemovalNotifyAsync(s32 fd, USBCallback callback,
                                        void* callbackArg) {
    s32 result;
    IUSBRequest* req;

    USB_LOG("DeviceRemovalNotifyAsync\n");

    req = iusbAlloc(sizeof(IUSBRequest));
    if (req == NULL) {
        return IPC_RESULT_ALLOC_FAILED;
    }

    memset(req, 0, sizeof(IUSBRequest));
    req->callback = callback;
    req->callbackArg = callbackArg;

    result = IOS_IoctlAsync(fd, IUSB_IOCTL_REMOVAL_NOTIFY, NULL, 0, NULL, 0,
                            _intrBlkCtrlIsoCb, req);
    if (result < 0) {
        iusbFree(req);
    }

    return result;
}

// Removed by the linker. Reconstructed from the text at 0x807B91AC, which
// stands before the ones of IUSB_IsoMsgAsync; the name and body are not proven.
// Gives the length of all packets, or 0.
static u32 __GetIsoLength(const u16* packetSizes, u32 packetNum) {
    u32 i;
    u32 length = 0;

    for (i = 0; i < packetNum; i++) {
        if (packetSizes[i] > IUSB_ISO_PACKET_MAX) {
            USB_ERR("packet %u too big: %u\n", i, packetSizes[i]);
            return 0;
        }
        length += packetSizes[i];
    }

    return length;
}

// Removed by the linker. Reconstructed from the texts at 0x807B91C4 and
// 0x807B91F4, and from isoCallback, which nothing else sets; the body is not
// proven.
IPCResult IUSB_IsoMsgAsync(s32 fd, u32 endpoint, u32 packetNum,
                           u16* packetSizes, void* buffer,
                           USBISOCallback callback, void* isoCallbackArg,
                           void* callbackArg) {
    s32 result;
    u32 length;
    IPCIOVector* vectors;
    u8* endpointArg;
    u16* lengthArg;
    u8* packetNumArg;
    IUSBRequest* req;

    length = __GetIsoLength(packetSizes, packetNum);
    if (length == 0 || buffer == NULL) {
        USB_ERR("Invalid parameters for ISO transfer request\n");
        return IPC_RESULT_INVALID_INTERNAL;
    }

    vectors = iusbAlloc(5 * IUSB_ALIGN);
    endpointArg = iusbAlloc(IUSB_ALIGN);
    lengthArg = iusbAlloc(IUSB_ALIGN);
    packetNumArg = iusbAlloc(IUSB_ALIGN);
    req = iusbAlloc(sizeof(IUSBRequest));

    if (vectors == NULL || endpointArg == NULL || lengthArg == NULL ||
        packetNumArg == NULL || req == NULL) {
        USB_ERR("IUSB_IsoMsgAsync: Not enough memory\n");
        result = IPC_RESULT_ALLOC_FAILED;
        goto out;
    }

    *endpointArg = endpoint;
    *lengthArg = length;
    *packetNumArg = packetNum;

    vectors[0].base = endpointArg;
    vectors[0].length = sizeof(u8);
    vectors[1].base = lengthArg;
    vectors[1].length = sizeof(u16);
    vectors[2].base = packetNumArg;
    vectors[2].length = sizeof(u8);
    vectors[3].base = packetSizes;
    vectors[3].length = packetNum * sizeof(u16);
    vectors[4].base = buffer;
    vectors[4].length = length;

    DCFlushRange(endpointArg, IUSB_ALIGN);
    DCFlushRange(lengthArg, IUSB_ALIGN);
    DCFlushRange(packetNumArg, IUSB_ALIGN);
    DCFlushRange(packetSizes, packetNum * sizeof(u16));
    DCFlushRange(buffer, length);
    DCFlushRange(vectors, 5 * IUSB_ALIGN);

    memset(req, 0, sizeof(IUSBRequest));
    req->isoCallback = callback;
    req->isoCallbackArg = isoCallbackArg;
    req->callbackArg = callbackArg;
    req->nclean = 4;
    req->clean[0] = endpointArg;
    req->clean[1] = lengthArg;
    req->clean[2] = packetNumArg;
    req->clean[3] = vectors;

    result = IOS_IoctlvAsync(fd, IUSB_IOCTLV_ISO_MSG, 3, 2, vectors,
                             _intrBlkCtrlIsoCb, req);
    if (result >= 0) {
        goto done;
    }

out:
    iusbFree(endpointArg);
    iusbFree(lengthArg);
    iusbFree(packetNumArg);
    iusbFree(vectors);
    iusbFree(req);

done:
    return result;
}

// Removed by the linker. Reconstructed from the text at 0x807B921C, which
// stands before the one of IUSB_RegisterInsertionNotifyAsync; the name and body
// are not proven.
static s32 __InsertionNotifyInt(const char* path, u8 devClass,
                                USBCallback callback, void* callbackArg) {
    s32 result;
    s32 fd;
    IPCIOVector* vectors;
    u8* classArg;
    IUSBRequest* req;

    fd = openDevice(path);
    if (fd < 0) {
        USB_ERR("Open(%s) failed\n", path);
        return fd;
    }

    vectors = iusbAlloc(IUSB_ALIGN);
    classArg = iusbAlloc(IUSB_ALIGN);
    req = iusbAlloc(sizeof(IUSBRequest));
    if (vectors == NULL || classArg == NULL || req == NULL) {
        result = IPC_RESULT_ALLOC_FAILED;
        goto out;
    }

    *classArg = devClass;
    vectors[0].base = classArg;
    vectors[0].length = sizeof(u8);
    DCFlushRange(classArg, IUSB_ALIGN);
    DCFlushRange(vectors, IUSB_ALIGN);

    memset(req, 0, sizeof(IUSBRequest));
    req->callback = callback;
    req->callbackArg = callbackArg;
    req->nclean = 2;
    req->clean[0] = classArg;
    req->clean[1] = vectors;

    result = IOS_IoctlvAsync(fd, IUSB_IOCTLV_INSERTION_NOTIFY_CLASS, 1, 0,
                             vectors, _intrBlkCtrlIsoCb, req);
    if (result >= 0) {
        goto done;
    }

out:
    iusbFree(classArg);
    iusbFree(vectors);
    iusbFree(req);

done:
    IOS_Close(fd);
    return result;
}

// Removed by the linker. Reconstructed from the text at 0x807B9230; the name
// and body are not proven.
IPCResult IUSB_RegisterInsertionNotifyAsync(const char* path, u8 devClass,
                                            USBCallback callback,
                                            void* callbackArg) {
    if (path == NULL || devClass == 0) {
        USB_ERR("Invalid path or devClass in insertion notification call\n");
        return IPC_RESULT_INVALID_INTERNAL;
    }

    return __InsertionNotifyInt(path, devClass, callback, callbackArg);
}

// Removed by the linker. Reconstructed from the texts at
// 0x807B9270-0x807B92B0; the body is not proven.
IPCResult IUSB_RegisterInsertionNotifyWithIdAsync(const char* path, u16 vid,
                                                  u16 pid, u8 isOnce, u32* id,
                                                  USBCallback callback,
                                                  void* callbackArg) {
    s32 result;
    s32 fd;
    IPCIOVector* vectors;
    u16* vidArg;
    u16* pidArg;
    u8* onceArg;
    IUSBRequest* req;

    vectors = iusbAlloc(4 * IUSB_ALIGN);
    vidArg = iusbAlloc(IUSB_ALIGN);
    pidArg = iusbAlloc(IUSB_ALIGN);
    onceArg = iusbAlloc(IUSB_ALIGN);
    req = iusbAlloc(sizeof(IUSBRequest));
    if (vectors == NULL || vidArg == NULL || pidArg == NULL ||
        onceArg == NULL || req == NULL) {
        USB_ERR("%s: Not enough memory\n", __FUNCTION__);
        result = IPC_RESULT_ALLOC_FAILED;
        goto out;
    }

    fd = openDevice(path);
    if (fd < 0) {
        USB_ERR("Failed to open %s: %d\n", path, fd);
        result = fd;
        goto out;
    }

    *vidArg = vid;
    *pidArg = pid;
    *onceArg = isOnce;

    vectors[0].base = vidArg;
    vectors[0].length = sizeof(u16);
    vectors[1].base = pidArg;
    vectors[1].length = sizeof(u16);
    vectors[2].base = onceArg;
    vectors[2].length = sizeof(u8);
    vectors[3].base = id;
    vectors[3].length = sizeof(u32);

    DCFlushRange(vidArg, IUSB_ALIGN);
    DCFlushRange(pidArg, IUSB_ALIGN);
    DCFlushRange(onceArg, IUSB_ALIGN);
    DCFlushRange(vectors, 4 * IUSB_ALIGN);

    memset(req, 0, sizeof(IUSBRequest));
    req->callback = callback;
    req->callbackArg = callbackArg;
    req->nclean = 4;
    req->clean[0] = vidArg;
    req->clean[1] = pidArg;
    req->clean[2] = onceArg;
    req->clean[3] = vectors;

    result = IOS_IoctlvAsync(fd, IUSB_IOCTLV_INSERTION_NOTIFY_ID, 3, 1,
                             vectors, _intrBlkCtrlIsoCb, req);
    IOS_Close(fd);
    if (result >= 0) {
        goto done;
    }

out:
    iusbFree(vidArg);
    iusbFree(pidArg);
    iusbFree(onceArg);
    iusbFree(vectors);
    iusbFree(req);

done:
    return result;
}
