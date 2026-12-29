// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
// Transfer of data between the consoles of a match.
#ifndef DWC_TRANSPORT_H
#define DWC_TRANSPORT_H

#include "dwc/dwc.h"
#include "gt2.h"
#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DWC_MAX_CONNECTIONS 32
#define INVALID_AID 0xFF
#define DWC_MAGIC_STRINGS "DT"
#define DWC_MAGIC_STRINGS_LEN 2
#define DWC_TRANSPORT_SEND_MAX 1465
#define DWC_TRANSPORT_GT2HEADER_SIZE 7

// Kind of the data in a reliable message
enum {
    DWC_SEND_TYPE_INVALID = 0,
    DWC_SEND_TYPE_USERDATA = 1,
    DWC_SEND_TYPE_MATCH_SYN = 2, // last handshake of a match
    DWC_SEND_TYPE_MATCH_SYN_ACK = 3,
    DWC_SEND_TYPE_MATCH_ACK = 4,
    DWC_SEND_TYPE_MAX = 5
};

enum DWCSendState {
    DWC_TRANSPORT_SEND_READY = 0,
    DWC_TRANSPORT_SEND_BUSY = 1
};

enum DWCRecvState {
    DWC_TRANSPORT_RECV_NOBUF = 0,
    DWC_TRANSPORT_RECV_HEADER = 1,       // waits for a header
    DWC_TRANSPORT_RECV_BODY = 2,         // waits for the data
    DWC_TRANSPORT_RECV_SYSTEM_DATA = 3,  // waits for data of the library
    DWC_TRANSPORT_RECV_ERROR = 4         // the data does not fit into the buffer
};

// 0x40 bytes
typedef struct DWCTransportConnection {
    /* 0x00 */ const u8* sendBuffer;
    /* 0x04 */ u8* recvBuffer;
    /* 0x08 */ int recvBufferSize;
    /* 0x0C */ int sendingSize;
    /* 0x10 */ int recvingSize;
    /* 0x14 */ int requestSendSize;
    /* 0x18 */ int requestRecvSize;
    /* 0x1C */ u8 sendState;
    /* 0x1D */ u8 recvState;
    /* 0x1E */ u8 lastRecvState;
    /* 0x20 */ u16 _20;
    /* 0x22 */ u16 lastRecvType;
    /* 0x28 */ s64 previousRecvTick;
    /* 0x30 */ u32 recvTimeoutTime; // ms, 0: no timeout
    /* 0x38 */ s64 lastPacketRecvTick;
} DWCTransportConnection;

// 0x828 bytes
typedef struct DWCTransportInfo {
    /* 0x000 */ DWCTransportConnection connections[DWC_MAX_CONNECTIONS];
    /* 0x800 */ DWCUserSendCallback sendCallback;
    /* 0x804 */ DWCUserRecvCallback recvCallback;
    /* 0x808 */ DWCUserRecvTimeoutCallback recvTimeoutCallback;
    /* 0x80C */ DWCUserPingCallback pingCallback;
    /* 0x810 */ void* sendParam;
    /* 0x814 */ void* recvParam;
    /* 0x818 */ void* recvTimeoutParam;
    /* 0x81C */ void* pingParam;
    /* 0x820 */ u16 sendSplitMax;
    /* 0x824 */ u32 packetRecvTimeout; // ms
} DWCTransportInfo;

BOOL DWCi_IsSendableReliable(u8 aid, u16 type);
BOOL DWCi_SendReliable(u16 type, u8 aid, const void* buffer, int size);
void DWCi_InitTransport(DWCTransportInfo* info);
void DWCi_RecvCallback(GT2Connection connection, GT2Byte* message, int size, GT2Bool reliable);
void DWCi_PingCallback(GT2Connection connection, int latency);
void DWCi_TransportProcess(void);
void DWCi_ClearTransConnection(u8 aid);
void DWCi_ShutdownTransport(void);
void DWCi_ResetLastSomeDataRecvTimeByAid(u8 aid);
void DWCi_SendUnreliable(u8 fromAid, u8 toAid, const void* buffer, int size, BOOL relay);

#ifdef __cplusplus
}
#endif

#endif
