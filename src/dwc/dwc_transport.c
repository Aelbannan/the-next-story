// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "dwc/dwc_transport.h"

#include "dwc/dwc_common.h"
#include "dwc/dwc_error.h"
#include "dwc/dwc_main.h"
#include "dwc/dwc_match.h"
#include "dwc/dwc_memfunc.h"
#include "dwc/dwc_nonport.h"
#include "dwc/dwc_reliable.h"
#include "dwc/dwc_report.h"

#include <string.h>


enum {
    DWC_TRANSPORT_KEEPALIVE_DEFAULT = 20000, // ms
    DWC_TRANSPORT_ERROR_QUEUE = -630,
    DWC_TRANSPORT_ERROR_CONNECTION = -640,
    DWC_TRANSPORT_UNRELIABLE_MAX = 1462,
    DWC_TRANSPORT_SYN_BODY_SIZE = 28,
    DWC_TRANSPORT_SYN_ACK_BODY_SIZE = 4,
    DWC_TRANSPORT_ACK_HEADER_SIZE = 8,
    DWC_TRANSPORT_NODE_WIRE_SIZE = 24
};

// Header of a reliable message, in little endian order.
typedef struct DWCTransportHeader {
    /* 0x00 */ int size;
    /* 0x04 */ u16 type;
    /* 0x06 */ char magicStrings[2];
} DWCTransportHeader;

// Header of an unreliable message that the server passes on, in little endian order.
typedef struct DWCTransportForwardHeader {
    /* 0x00 */ char magic[3];
    /* 0x03 */ u8 srcAid;
    /* 0x04 */ u32 aidBitmap; // one bit for each console
} DWCTransportForwardHeader;

#define DWC_FORWARD_MAGIC "F\xFCW"

static DWCTransportInfo* sTransInfo;

static DWCTransportConnection* DWCs_GetTransConnection(u8 aid) {
    return &sTransInfo->connections[aid];
}

static void DWCs_HandleReliableMessage(GT2Connection connection, GT2Byte* message, int size);
static void DWCs_HandleUnreliableMessage(GT2Connection connection, GT2Byte* message, int size);
static void DWCs_RecvDataHeader(u8 aid, DWCTransportHeader* message, int size);
static void DWCs_RecvDataBody(u8 aid, void* message, int size);
static void DWCs_RecvSystemDataBody(u8 aid, void* message, int size);

static int DWCs_GetSendState(u8 aid) {
    return sTransInfo->connections[aid].sendState;
}

static int DWCs_GetRecvState(u8 aid) {
    return sTransInfo->connections[aid].recvState;
}

static void DWCs_EncodeHeader(DWCTransportHeader* header, u16 type, int size) {
    strncpy(header->magicStrings, DWC_MAGIC_STRINGS, DWC_MAGIC_STRINGS_LEN);
    header->type = DWCi_HtoLEs(type);
    header->size = DWCi_HtoLEl(size);
}

static u16 DWCs_DecodeHeader(const DWCTransportHeader* message, int size) {
    DWCTransportHeader header;

    if (size < (int)sizeof(header)) {
        return DWC_SEND_TYPE_INVALID;
    }

    DWCi_Np_CPUCopyFast(&header, message, sizeof(header));
    if (memcmp(header.magicStrings, DWC_MAGIC_STRINGS, DWC_MAGIC_STRINGS_LEN) == 0) {
        return DWCi_LEtoHs(header.type);
    }

    return DWC_SEND_TYPE_INVALID;
}

// Size of a message of the library with its header
static int DWCs_GetRequiredHeaderSize(u16 type) {
    int size;
    int count;

    switch (type) {
        case DWC_SEND_TYPE_MATCH_SYN:
            size = sizeof(DWCTransportHeader) + DWC_TRANSPORT_SYN_BODY_SIZE;
            break;
        case DWC_SEND_TYPE_MATCH_SYN_ACK:
            size = sizeof(DWCTransportHeader) + DWC_TRANSPORT_SYN_ACK_BODY_SIZE;
            break;
        case DWC_SEND_TYPE_MATCH_ACK:
            count = DWCi_NodeInfoList_GetCount() - 1;
            if (count == 0) {
                size = sizeof(DWCTransportHeader) + DWC_TRANSPORT_ACK_HEADER_SIZE;
            } else {
                size =
                    sizeof(DWCTransportHeader) + DWC_TRANSPORT_ACK_HEADER_SIZE + count * DWC_TRANSPORT_NODE_WIRE_SIZE;
            }
            break;
        default:
            size = sizeof(DWCTransportHeader);
            break;
    }
    return size;
}

static int DWCs_GetOutgoingBufferFreeSize(u8 aid) {
    static const int gamespyUseSize = 512; // GT2 needs this for its own messages
    GT2Connection connection = DWCi_GetGT2Connection(aid);
    int size = gt2GetOutgoingBufferFreeSpace(connection) - DWC_TRANSPORT_GT2HEADER_SIZE - gamespyUseSize;

    return size > 0 ? size : 0;
}

BOOL DWC_IsSendableReliable(u8 aid) {
    return DWCi_IsSendableReliable(aid, DWC_SEND_TYPE_USERDATA);
}

BOOL DWCi_IsSendableReliable(u8 aid, u16 type) {
    int freeSpace;

    if (DWCi_IsError() || (type == DWC_SEND_TYPE_USERDATA && !DWC_IsValidAID(aid))) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "aid %d is unavailable.\n", aid);
        return FALSE;
    }

    if (!DWCi_IsValidAID(aid)) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "aid %d doesn't have GT2 connection.\n", aid);
        return FALSE;
    }

    if (DWCs_GetSendState(aid) == DWC_TRANSPORT_SEND_BUSY) {
        DWC_Printf(DWC_REPORTFLAG_SEND_INFO, "+++ Cannot send to %d from %d (busy)\n", aid, DWC_GetMyAID());
        return FALSE;
    }

    freeSpace = DWCs_GetOutgoingBufferFreeSize(aid);
    if (freeSpace < DWCs_GetRequiredHeaderSize(type)) {
        DWC_Printf(DWC_REPORTFLAG_SEND_INFO, "+++ Cannot send to %d from %d (outgoing buffer is not enough) %d < %d\n",
                   aid,
                    DWC_GetMyAID(), freeSpace, DWCs_GetRequiredHeaderSize(type));
        return FALSE;
    }

    return DWCi_IsReliableQueueFree() ? TRUE : FALSE;
}

// Sends a message. A reliable one is queued if older ones are still waiting.
static void DWCs_Send(u8 aid, const u8* buffer, int size, BOOL reliable) {
    GT2Connection connection = DWCi_GetGT2Connection(aid);
    GT2Result result;

    if (reliable) {
        if (DWCi_ProcessReliableQueue()) {
            result = gt2Send(connection, buffer, size, GT2True);
            if (result == GT2Success) {
                return;
            }
            DWC_Printf(DWC_REPORTFLAG_SEND_INFO, "gt2Send() Failed code:%d\n", result);
        }

        if (!DWCi_InsertReliableQueue(connection, buffer, size)) {
            DWCi_SetError(DWC_ERROR_NETWORK, DWC_ECODE_SEQ_ETC + DWC_ECODE_GS_GT2 + DWC_TRANSPORT_ERROR_QUEUE);
        }
    } else {
        gt2Send(connection, buffer, size, GT2False);
    }
}

BOOL DWC_SendReliable(u8 aid, const void* buffer, int size) {
    return DWCi_SendReliable(DWC_SEND_TYPE_USERDATA, aid, buffer, size);
}

BOOL DWCi_SendReliable(u16 type, u8 aid, const void* buffer, int size) {
    DWCTransportConnection* connection = DWCs_GetTransConnection(aid);
    DWCTransportHeader header;
    int sendSize;
    int freeSpace;

    if (!DWCi_IsSendableReliable(aid, type)) {
        return FALSE;
    }

    connection->sendState = DWC_TRANSPORT_SEND_BUSY;
    connection->sendBuffer = buffer;
    connection->sendingSize = 0;
    connection->requestSendSize = size;

    DWCs_EncodeHeader(&header, type, size);
    DWCs_Send(aid, (const u8*)&header, sizeof(DWCTransportHeader), TRUE);

    if (size > sTransInfo->sendSplitMax) {
        sendSize = sTransInfo->sendSplitMax;
    } else {
        sendSize = size;
    }

    freeSpace = DWCs_GetOutgoingBufferFreeSize(aid);
    if (sendSize > freeSpace) {
        return TRUE;
    }

    DWCs_Send(aid, buffer, sendSize, TRUE);

    connection->sendingSize += sendSize;
    if (connection->sendingSize == connection->requestSendSize) {
        int requestSendSize = connection->requestSendSize;

        connection->sendState = DWC_TRANSPORT_SEND_READY;
        connection->sendBuffer = NULL;
        connection->sendingSize = 0;
        connection->requestSendSize = 0;
        if (sTransInfo->sendCallback != NULL && type == DWC_SEND_TYPE_USERDATA) {
            sTransInfo->sendCallback(requestSendSize, aid, sTransInfo->sendParam);
        }
    }

    return TRUE;
}

BOOL DWC_SendUnreliable(u8 aid, const void* buffer, int size) {
    if (DWCi_IsError()) {
        return FALSE;
    }

    if (!DWC_IsValidAID(aid)) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "aid %d is now unavailable.\n", aid);
        return FALSE;
    }

    if (size > DWC_TRANSPORT_UNRELIABLE_MAX) {
        DWC_Printf(DWC_REPORTFLAG_SEND_INFO, "+++ SendUnreliable size is too large ( %d > %d )\n", size,
                   DWC_TRANSPORT_UNRELIABLE_MAX);
        return FALSE;
    }

    DWCi_SendUnreliable(DWC_GetMyAID(), aid, buffer, size, TRUE);
    if (sTransInfo->sendCallback != NULL) {
        sTransInfo->sendCallback(size, aid, sTransInfo->sendParam);
    }
    return TRUE;
}

BOOL DWC_SetRecvBuffer(u8 aid, void* buffer, int size) {
    DWCTransportConnection* connection = &sTransInfo->connections[aid];

    if (DWCs_GetRecvState(aid) == DWC_TRANSPORT_RECV_BODY) {
        DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "+++ Cannot set recv buffer\n");
        return FALSE;
    }

    connection->recvBuffer = buffer;
    connection->recvBufferSize = size;
    connection->recvState = DWC_TRANSPORT_RECV_HEADER;
    connection->recvingSize = 0;
    connection->requestRecvSize = 0;
    return TRUE;
}

BOOL DWC_Ping(u8 aid) {
    GT2Connection connection;

    if (DWCi_IsError()) {
        return FALSE;
    }

    connection = DWCi_GetGT2Connection(aid);
    if (aid == DWC_GetMyAID() || connection == NULL || gt2GetConnectionState(connection) != GT2Connected) {
        DWC_Printf(DWC_REPORTFLAG_SEND_INFO, "DWC_Ping:not connected yet:%d\n", aid);
        return FALSE;
    }

    gt2Ping(connection);
    return TRUE;
}

BOOL DWC_SetUserSendCallback(DWCUserSendCallback callback, void* param) {
    if (sTransInfo == NULL) {
        return FALSE;
    }

    sTransInfo->sendCallback = callback;
    sTransInfo->sendParam = param;
    return TRUE;
}

BOOL DWC_SetUserRecvCallback(DWCUserRecvCallback callback, void* param) {
    if (sTransInfo == NULL) {
        return FALSE;
    }

    sTransInfo->recvCallback = callback;
    sTransInfo->recvParam = param;
    return TRUE;
}

BOOL DWC_SetUserRecvTimeoutCallback(DWCUserRecvTimeoutCallback callback, void* param) {
    if (sTransInfo == NULL) {
        return FALSE;
    }

    sTransInfo->recvTimeoutCallback = callback;
    sTransInfo->recvTimeoutParam = param;
    return TRUE;
}

BOOL DWC_SetUserPingCallback(DWCUserPingCallback callback, void* param) {
    if (sTransInfo == NULL) {
        return FALSE;
    }

    sTransInfo->pingCallback = callback;
    sTransInfo->pingParam = param;
    return TRUE;
}

BOOL DWC_SetSendSplitMax(u8 aid, u32 time) {
    s64 now;

    if (sTransInfo == NULL) {
        return FALSE;
    }

    sTransInfo->connections[aid].recvTimeoutTime = time;
    now = DWCi_Np_GetTick();
    sTransInfo->connections[aid].previousRecvTick = now;
    return TRUE;
}

BOOL DWC_SetConnectionKeepAliveTime(u32 time) {
    if (sTransInfo == NULL || time == 0) {
        return FALSE;
    }

    sTransInfo->packetRecvTimeout = time;
    return TRUE;
}

static u32 DWC_GetConnectionKeepAliveTime(void) {
    if (sTransInfo != NULL) {
        return sTransInfo->packetRecvTimeout;
    }

    return 0;
}

void DWCi_InitTransport(DWCTransportInfo* info) {
    sTransInfo = info;
    memset(sTransInfo, 0, sizeof(DWCTransportInfo));
    sTransInfo->sendSplitMax = DWC_TRANSPORT_SEND_MAX;
    DWC_SetConnectionKeepAliveTime(DWC_TRANSPORT_KEEPALIVE_DEFAULT);
    DWCi_InitReliableQueue();
}

void DWCi_RecvCallback(GT2Connection connection, GT2Byte* message, int size, GT2Bool reliable) {
    u8 aid;

    if (sTransInfo == NULL) {
        return;
    }

    if (message == NULL || size == 0) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "Recv NULL message %x, size = %d\n", message, size);
        return;
    }

    aid = DWCi_GetConnectionAID(connection);
    if (aid < DWC_MAX_CONNECTIONS && aid != DWC_GetMyAID()) {
        DWCi_ResetLastSomeDataRecvTimeByAid(aid);
    }

    if (reliable) {
        DWCs_HandleReliableMessage(connection, message, size);
    } else {
        DWCs_HandleUnreliableMessage(connection, message, size);
    }
}

void DWCi_PingCallback(GT2Connection connection, int latency) {
    if (sTransInfo->pingCallback != NULL) {
        u8 aid = DWCi_GetConnectionAID(connection);

        sTransInfo->pingCallback(latency, aid, sTransInfo->pingParam);
    }
}

void DWCi_TransportProcess(void) {
    u8* aids;
    int count;
    int i;
    s64 now;
    u32 timeout;

    if (sTransInfo == NULL) {
        return;
    }

    count = DWC_GetAIDList(&aids);
    now = DWCi_Np_GetTick();
    timeout = DWC_GetConnectionKeepAliveTime();

    // close the connections that are silent for too long
    if (DWC_IsServerMyself() || (DWCi_IsServerChanging() && DWCi_IsBackupMine())) {
        for (i = 0; i < count; i++) {
            u32 elapsed;
            s64 lastAlive;
            u8 aid = aids[i];

            if (aid == DWC_GetMyAID()) {
                continue;
            }

            lastAlive = sTransInfo->connections[aid].lastPacketRecvTick;
            elapsed = DWCi_Np_TicksToMilliSeconds(now - lastAlive);
            if (elapsed > timeout) {
                DWC_Printf(DWC_REPORTFLAG_RECV_INFO,
                            "shutdown client: DWCi_TransportProcess:timeout aid=%d,time=%d[ms],timeout time=%d[ms]\n",
                            aid, elapsed, lastAlive);
                DWCi_CloseConnectionHard(aid);
                DWCi_SendServerPolling(1);
            }
        }
    } else {
        u8 aid = DWCi_GetServerOrSubServerAID();

        if (aid != 0xFF && aid != DWC_GetMyAID()) {
            s64 lastAlive = sTransInfo->connections[aid].lastPacketRecvTick;
            u32 elapsed = DWCi_Np_TicksToMilliSeconds(now - lastAlive);
            if (elapsed > timeout) {
                DWC_Printf(DWC_REPORTFLAG_RECV_INFO,
                            "shutdown server: DWCi_TransportProcess:timeout aid=%d,time=%d[ms],timeout time=%d[ms]\n",
                            aid, elapsed, lastAlive);
                DWCi_CloseConnectionHard(aid);
            }
        }
    }

    for (i = 0; i < count; i++) {
        u8 aid = aids[i];

        DWCi_ProcessReliableQueue();

        if (DWC_IsValidAID(aid)) {
            s64 recvTime = DWCi_Np_GetTick();
            DWCTransportConnection* connection = DWCs_GetTransConnection(aid);

            if (sTransInfo->recvTimeoutCallback != NULL && connection->recvTimeoutTime > 0) {
                u32 elapsed = DWCi_Np_TicksToMilliSeconds(recvTime - connection->previousRecvTick);

                if (elapsed > connection->recvTimeoutTime) {
                    DWC_Printf(DWC_REPORTFLAG_RECV_INFO,
                               "DWCi_TransportProcess:timeout aid=%d,time=%d[ms],timeout time=%d[ms]\n",
                               aid, elapsed, connection->recvTimeoutTime);
                    sTransInfo->recvTimeoutCallback(aid, sTransInfo->recvTimeoutParam);
                    connection->previousRecvTick = recvTime;
                }
            }
        }

        if (aid != DWC_GetMyAID() && DWCs_GetSendState(aid) == DWC_TRANSPORT_SEND_BUSY) {
            int rest;
            int size;
            int freeSpace;
            DWCTransportConnection* connection = DWCs_GetTransConnection(aid);

            rest = connection->requestSendSize - connection->sendingSize;
            if (rest > sTransInfo->sendSplitMax) {
                size = sTransInfo->sendSplitMax;
            } else {
                size = rest;
            }

            freeSpace = DWCs_GetOutgoingBufferFreeSize(aid);
            if (freeSpace < size) {
                DWC_Printf(DWC_REPORTFLAG_SEND_INFO, "DWCi_TransportProcess:freeSpace < sendSize:aid:%d, %d < %d\n",
                           aid, freeSpace,
                           size);
                continue;
            }

            DWCs_Send(aid, connection->sendBuffer + connection->sendingSize, size, TRUE);
            connection->sendingSize += size;
            if (connection->sendingSize == connection->requestSendSize) {
                int requestSendSize = connection->requestSendSize;

                connection->sendState = DWC_TRANSPORT_SEND_READY;
                connection->sendBuffer = NULL;
                connection->sendingSize = 0;
                connection->requestSendSize = 0;
                if (sTransInfo->sendCallback != NULL) {
                    sTransInfo->sendCallback(requestSendSize, aid, sTransInfo->sendParam);
                }
            }
        }
    }
}

void DWCi_ClearTransConnection(u8 aid) {
    if (sTransInfo == NULL || aid >= DWC_MAX_CONNECTIONS) {
        return;
    }

    sTransInfo->connections[aid].sendingSize = 0;
    sTransInfo->connections[aid].recvingSize = 0;
    sTransInfo->connections[aid].requestSendSize = 0;
    sTransInfo->connections[aid].requestRecvSize = 0;
    sTransInfo->connections[aid].sendState = DWC_TRANSPORT_SEND_READY;
    sTransInfo->connections[aid].recvBuffer = NULL;
    sTransInfo->connections[aid].recvBufferSize = 0;
    sTransInfo->connections[aid].recvState = DWC_TRANSPORT_RECV_NOBUF;
    sTransInfo->connections[aid].lastRecvType = DWC_SEND_TYPE_INVALID;
}

void DWCi_ShutdownTransport(void) {
    sTransInfo = NULL;
    DWCi_CleanupReliableQueue();
}

void DWCi_ResetLastSomeDataRecvTimeByAid(u8 aid) {
    if (sTransInfo == NULL || aid >= DWC_MAX_CONNECTIONS) {
        return;
    }
    sTransInfo->connections[aid].lastPacketRecvTick = DWCi_Np_GetTick();
}

// Sends an unreliable message. Without a connection to the console the server passes it on.
void DWCi_SendUnreliable(u8 fromAid, u8 toAid, const void* buffer, int size, BOOL relay) {
    BOOL needsRelay = FALSE;
    GT2Connection connection = DWCi_GetGT2Connection(toAid);

    if (connection == NULL) {
        if (!DWC_IsServerMyself()) {
            DWCNodeInfo* server = DWCi_NodeInfoList_GetNodeInfoForIndex(0);

            connection = DWCi_GetGT2Connection(server->aid);
            if (connection == NULL) {
                DWC_Printf(DWC_REPORTFLAG_SEND_INFO, "+++ drop relay unreliable data. (aid %d->%d)\n", fromAid, toAid);
                DWC_Printf(DWC_REPORTFLAG_SEND_INFO, "+++ sv gt2Connection is NULL.(sv aid:%d myaid:%d)\n", server->aid,
                            DWC_GetMyAID());
                return;
            }
            DWC_Printf(DWC_REPORTFLAG_SEND_INFO, "+++ forward unreliable. sent(aid %d->%d)\n", fromAid, toAid);
            needsRelay = TRUE;
        } else {
            DWC_Printf(DWC_REPORTFLAG_SEND_INFO, "+++ drop relay unreliable data. (aid %d->%d)\n", fromAid, toAid);
            return;
        }
    }

    if (relay == TRUE && needsRelay == TRUE) {
        DWCTransportForwardHeader* header = DWC_Alloc(DWC_ALLOCTYPE_BASE, size + sizeof(DWCTransportForwardHeader));

        if (header == NULL) {
            return;
        }

        strncpy(header->magic, DWC_FORWARD_MAGIC, sizeof(header->magic));
        header->srcAid = fromAid;
        header->aidBitmap = DWCi_HtoLEl(1 << toAid);
        DWCi_Np_CPUCopyFast(header + 1, buffer, size);
        gt2Send(connection, (const GT2Byte*)header, size + (int)sizeof(DWCTransportForwardHeader), GT2False);
        if (header != NULL) {
            DWC_Free(DWC_ALLOCTYPE_BASE, header, 0);
        }
    } else {
        gt2Send(connection, buffer, size, GT2False);
    }
}

// Removed by the linker. Reconstructed from the text at 0x807C1AD0; the name and body are not proven.
// Sends an unreliable message to the server, which passes it on to the consoles of the bitmap.
BOOL DWCs_SendUnreliableBitmapForwardToServer(u32 toAids, const void* buffer, int size) {
    u8 serverAid;
    DWCTransportForwardHeader* header;

    if (DWCi_IsError()) {
        return FALSE;
    }

    serverAid = DWC_GetServerAID();
    if (!DWC_IsValidAID(serverAid)) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "server is now unavailable.\n");
        return FALSE;
    }

    header = DWC_Alloc(DWC_ALLOCTYPE_BASE, size + sizeof(DWCTransportForwardHeader));
    if (header == NULL) {
        return FALSE;
    }

    strncpy(header->magic, DWC_FORWARD_MAGIC, sizeof(header->magic));
    header->srcAid = DWC_GetMyAID();
    header->aidBitmap = DWCi_HtoLEl(toAids);
    DWCi_Np_CPUCopyFast(header + 1, buffer, size);
    gt2Send(DWCi_GetGT2Connection(serverAid), (const GT2Byte*)header, size + (int)sizeof(DWCTransportForwardHeader),
            GT2False);
    DWC_Free(DWC_ALLOCTYPE_BASE, header, 0);
    return TRUE;
}

static void DWCs_HandleReliableMessage(GT2Connection connection, GT2Byte* message, int size) {
    u8 aid = DWCi_GetConnectionAID(connection);
    u16 type;

    if (aid >= DWC_MAX_CONNECTIONS) {
        DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "+++ Invalid connection. has no DWCConnectionInfo\n");
        DWCi_SetError(DWC_ERROR_NETWORK, DWC_ECODE_SEQ_ETC + DWC_ECODE_GS_GT2 + DWC_TRANSPORT_ERROR_CONNECTION);
        return;
    }

    switch (DWCs_GetRecvState(aid)) {
        case DWC_TRANSPORT_RECV_NOBUF:
            type = DWCs_DecodeHeader((DWCTransportHeader*)message, size);
            if (type >= DWC_SEND_TYPE_MATCH_SYN && type <= DWC_SEND_TYPE_MATCH_ACK) {
                DWCs_RecvDataHeader(aid, (DWCTransportHeader*)message, size);
            } else {
                DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "+++ Recv buffer is not set\n");
            }
            break;
        case DWC_TRANSPORT_RECV_HEADER:
            DWCs_RecvDataHeader(aid, (DWCTransportHeader*)message, size);
            break;
        case DWC_TRANSPORT_RECV_BODY:
            DWCs_RecvDataBody(aid, message, size);
            break;
        case DWC_TRANSPORT_RECV_SYSTEM_DATA:
            DWCs_RecvSystemDataBody(aid, message, size);
            break;
        case DWC_TRANSPORT_RECV_ERROR:
            DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "+++ Recv size is too large ( buffer size = %d < %d )\n",
                        sTransInfo->connections[aid].recvBufferSize, size);
            sTransInfo->connections[aid].recvState = DWC_TRANSPORT_RECV_HEADER;
            sTransInfo->connections[aid].recvingSize = 0;
            sTransInfo->connections[aid].requestRecvSize = 0;
            break;
        default:
            DWC_Printf(DWC_REPORTFLAG_ERROR, "Recv error (state is %d).\n", DWCs_GetRecvState(aid));
            DWCi_SetError(DWC_ERROR_NETWORK, DWC_ECODE_SEQ_ETC + DWC_ECODE_GS_GT2 + DWC_ECODE_TYPE_TRANS_HEADER);
            break;
    }
}

static void DWCs_HandleUnreliableMessage(GT2Connection connection, GT2Byte* message, int size) {
    DWCTransportConnection* info;
    u8 fromAid;
    u8 aid = DWCi_GetConnectionAID(connection);
    BOOL isRelay = FALSE;
    BOOL isForMe = FALSE;
    u8 i;

    if (aid >= DWC_MAX_CONNECTIONS) {
        DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "+++ Invalid connection. has no DWCConnectionInfo\n");
        DWCi_SetError(DWC_ERROR_NETWORK, DWC_ECODE_SEQ_ETC + DWC_ECODE_GS_GT2 + DWC_TRANSPORT_ERROR_CONNECTION);
        return;
    }

    fromAid = aid;
    if (size >= sizeof(DWCSBMessageHeader) && strncmp((const char*)message, DWC_SB_COMMAND_STRING, 4) == 0) {
        DWCi_HandleGT2UnreliableMatchCommandMessage(message, size);
        return;
    }

    if (size >= (int)sizeof(DWCTransportForwardHeader) && memcmp(message, DWC_FORWARD_MAGIC, 3) == 0) {
        isRelay = TRUE;
    }

    if (isRelay == TRUE) {
        const DWCTransportForwardHeader* header = (const DWCTransportForwardHeader*)message;
        u32 toAids = DWCi_LEtoHl(header->aidBitmap);

        u8 myAid = DWC_GetMyAID();

        fromAid = header->srcAid;
        // The number comes from the network. Only the server passes on what others send, all else is in the own name.
        if (fromAid >= DWC_MAX_CONNECTIONS ||
            (fromAid != aid && (DWC_IsServerMyself() || aid != DWC_GetServerAID()))) {
            DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "+++ Invalid relay from aid %d (as %d)\n", aid, fromAid);
            return;
        }
        if (!DWC_IsServerMyself()) {
            if (myAid < DWC_MAX_CONNECTIONS && (toAids & (1u << myAid))) {
                isForMe = TRUE;
            } else {
                return;
            }
        } else {
            DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "+++ fwd received unreliable. sent(aid %d->%08x)\n", fromAid, toAids);
            for (i = 0; i < DWC_MAX_CONNECTIONS; i++) {
                if (toAids & (1u << i)) {
                    if (i == myAid) {
                        isForMe = TRUE;
                    } else {
                        DWCi_SendUnreliable(fromAid, i, message, size, FALSE);
                    }
                }
            }
        }

        if (!isForMe) {
            return;
        }
    }

    info = &sTransInfo->connections[fromAid];
    if (isRelay == TRUE) {
        message += sizeof(DWCTransportForwardHeader);
        size -= sizeof(DWCTransportForwardHeader);
    }

    if (info->recvBuffer != NULL && info->recvBufferSize >= size) {
        if (sTransInfo->recvCallback != NULL) {
            sTransInfo->recvCallback(fromAid, message, size, sTransInfo->recvParam);
        }
        if (sTransInfo->recvTimeoutCallback != NULL && info->recvTimeoutTime != 0) {
            info->previousRecvTick = DWCi_Np_GetTick();
        }
    } else {
        DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "Recv data size is too large (%d > %d)\n", size, info->recvBufferSize);
    }
}

// Reads the header of a reliable message.
static void DWCs_RecvDataHeader(u8 aid, DWCTransportHeader* message, int size) {
    DWCTransportConnection* connection = &sTransInfo->connections[aid];
    u16 type;

    connection->lastRecvState = connection->recvState;
    type = DWCs_DecodeHeader(message, size);

    switch (type) {
        case DWC_SEND_TYPE_USERDATA: {
            DWCTransportHeader header;

            if (size != sizeof(DWCTransportHeader)) {
                DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "+++ Invalid header from aid %d\n", aid);
                return;
            }

            DWCi_Np_CPUCopyFast(&header, message, sizeof(header));
            header.size = DWCi_HtoLEl(header.size);
            header.type = DWCi_HtoLEs(header.type);
            connection->requestRecvSize = header.size;
            connection->recvingSize = 0;
            if (connection->recvBuffer != NULL && connection->requestRecvSize >= 0 &&
                connection->recvBufferSize >= connection->requestRecvSize) {
                connection->recvState = DWC_TRANSPORT_RECV_BODY;
            } else {
                connection->recvState = DWC_TRANSPORT_RECV_ERROR;
            }
            break;
        }
        case DWC_SEND_TYPE_MATCH_SYN:
        case DWC_SEND_TYPE_MATCH_SYN_ACK:
        case DWC_SEND_TYPE_MATCH_ACK:
            DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "Received system header(%d).\n", type);
            connection->recvState = DWC_TRANSPORT_RECV_SYSTEM_DATA;
            break;
        default:
            DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "+++ Invalid header from aid %d (type:%d)\n", aid, type);
            break;
    }

    connection->lastRecvType = type;
}

// Reads the data of a reliable message.
static void DWCs_RecvDataBody(u8 aid, void* message, int size) {
    DWCTransportConnection* connection = &sTransInfo->connections[aid];

    if (DWCs_GetRecvState(aid) == DWC_TRANSPORT_RECV_BODY) {
        if (connection->recvingSize + size > connection->recvBufferSize) {
            DWC_Printf(DWC_REPORTFLAG_ERROR, "Recv buffer over flow.\n");
            DWCi_SetError(DWC_ERROR_NETWORK, DWC_ECODE_SEQ_ETC + DWC_ECODE_GS_GT2 + DWC_ECODE_TYPE_TRANS_BODY);
            return;
        }
        DWCi_Np_CPUCopyFast(connection->recvBuffer + connection->recvingSize, message, size);
    }

    connection->recvingSize += size;
    DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "aid = %d size = %d/%d state = %d incoming buffer = %d\n", aid,
               connection->recvingSize,
                connection->requestRecvSize, DWCs_GetRecvState(aid),
                gt2GetIncomingBufferFreeSpace(DWCi_GetGT2Connection(aid)));

    if (connection->recvingSize == connection->requestRecvSize) {
        int recvSize = connection->requestRecvSize;

        connection->recvState = DWC_TRANSPORT_RECV_HEADER;
        connection->recvingSize = 0;
        connection->requestRecvSize = 0;
        if (sTransInfo->recvCallback != NULL) {
            sTransInfo->recvCallback(aid, connection->recvBuffer, recvSize, sTransInfo->recvParam);
        }
    }

    if (sTransInfo->recvTimeoutCallback != NULL && connection->recvTimeoutTime != 0) {
        connection->previousRecvTick = DWCi_Np_GetTick();
    }
}

// Reads the data of a message of the library.
static void DWCs_RecvSystemDataBody(u8 aid, void* message, int size) {
    DWCTransportConnection* connection = DWCs_GetTransConnection(aid);

    connection->recvState = connection->lastRecvState;
    switch (connection->lastRecvType) {
        case DWC_SEND_TYPE_MATCH_SYN:
        case DWC_SEND_TYPE_MATCH_SYN_ACK:
        case DWC_SEND_TYPE_MATCH_ACK:
            DWCi_ProcessMatchSynPacket(aid, connection->lastRecvType, message, size);
            break;
    }
}
