#include <revolution/IPC.h>
#include <revolution/OS.h>

#include <string.h>

#define IPC_REQUEST_MAX 96
#define IPC_FD_MAX 128
#define IPC_PATH_MAX 48

static s32 IpcNumPendingReqs = 0;
static s32 IpcNumUnIssuedReqs = 0;

static IPCRequest sUnk807E7800[IPC_REQUEST_MAX] = {0};  // copy of each request that is under way
static IPCRequestEx* IpcReqPtrArray[IPC_REQUEST_MAX] = {0};
static s64 sUnk807E8580[IPC_REQUEST_MAX] = {0};  // when it was queued
static char sUnk807E8880[IPC_FD_MAX][IPC_PATH_MAX] = {0};  // path of each open file
static char sUnk807EA080[IPC_REQUEST_MAX][IPC_PATH_MAX] = {0};  // path of each open request

static void AddReqInfo(IPCRequestEx* req);
static void DelReqInfo(IPCRequestEx* req);

void IPCiProfInit(void) {
    int i;

    IpcNumPendingReqs = 0;
    IpcNumUnIssuedReqs = 0;

    for (i = 0; i < IPC_REQUEST_MAX; i++) {
        IpcReqPtrArray[i] = NULL;
        sUnk807E8580[i] = 0;
    }

    memset(sUnk807E8880, 0, sizeof(sUnk807E8880));
    memset(sUnk807EA080, 0, sizeof(sUnk807EA080));
    memset(sUnk807E7800, 0, sizeof(sUnk807E7800));
}

void IPCiProfQueueReq(IPCRequestEx* req, s32 fd) {
    IpcNumPendingReqs++;
    IpcNumUnIssuedReqs++;
    AddReqInfo(req);
}

void IPCiProfAck(void) {
    IpcNumUnIssuedReqs--;
}

void IPCiProfReply(IPCRequestEx* req, s32 fd) {
    IpcNumPendingReqs--;
    DelReqInfo(req);
}

static void AddReqInfo(IPCRequestEx* req) {
    int i;
    BOOL enabled;

    for (i = 0; i < IPC_REQUEST_MAX; i++) {
        if (IpcReqPtrArray[i] == NULL) {
            enabled = OSDisableInterrupts();

            IpcReqPtrArray[i] = req;
            sUnk807E7800[i] = req->base;
            sUnk807E8580[i] = OSGetTime();

            if (sUnk807E7800[i].type == IPC_REQ_OPEN) {
                strncpy(sUnk807EA080[i],
                        OSPhysicalToCached((u32)sUnk807E7800[i].open.path),
                        IPC_PATH_MAX - 1);
                sUnk807EA080[i][IPC_PATH_MAX - 1] = '\0';
                sUnk807E7800[i].open.path = (const char*)sUnk807EA080[i];
            }

            OSRestoreInterrupts(enabled);
            break;
        }
    }
}

static void DelReqInfo(IPCRequestEx* req) {
    int i;
    BOOL enabled;

    for (i = 0; i < IPC_REQUEST_MAX; i++) {
        // The game compares the fd with the type of the stored copy
        if (req == IpcReqPtrArray[i] && req->base.fd == sUnk807E7800[i].type) {
            enabled = OSDisableInterrupts();

            if (sUnk807E7800[i].type == IPC_REQ_OPEN && req->base.ret >= 0) {
                strncpy(sUnk807E8880[req->base.ret],
                        sUnk807E7800[i].open.path, IPC_PATH_MAX - 1);
                sUnk807E8880[req->base.ret][IPC_PATH_MAX - 1] = '\0';
                memset(sUnk807EA080[i], 0, IPC_PATH_MAX);
            }

            if (sUnk807E7800[i].type == IPC_REQ_CLOSE) {
                memset(sUnk807E8880[sUnk807E7800[i].fd], 0, IPC_PATH_MAX);
            }

            IpcReqPtrArray[i] = NULL;
            memset(&sUnk807E7800[i], 0, sizeof(IPCRequest));
            sUnk807E8580[i] = 0;

            OSRestoreInterrupts(enabled);
            break;
        }
    }
}
