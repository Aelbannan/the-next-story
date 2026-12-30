// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#ifndef DWC_MATCH_H
#define DWC_MATCH_H

#include "dwc/dwc.h"
#include "dwc/dwc_account.h"
#include "dwc/dwc_transport.h"

#include "gp.h"
#include "gt2.h"
#include "natneg.h"
#include "qr2.h"
#include "qr2regkeys.h"
#include "sb_serverbrowsing.h"
#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DWC_MATCHING_VERSION 90u
#define DWC_MAX_MATCH_IDX_LIST 64
#define DWC_SB_COMMAND_STRING "\xBBI\xCCM"

// Commands between the consoles
#define DWC_MATCH_COMMAND_RESERVATION 0x01
#define DWC_MATCH_COMMAND_RESV_OK 0x02
#define DWC_MATCH_COMMAND_RESV_DENY 0x03
#define DWC_MATCH_COMMAND_RESV_WAIT 0x04
#define DWC_MATCH_COMMAND_RESV_CANCEL 0x05
#define DWC_MATCH_COMMAND_TELL_ADDR 0x06
#define DWC_MATCH_COMMAND_NEW_PID_AID 0x07
#define DWC_MATCH_COMMAND_LINK_CLS_REQ 0x08
#define DWC_MATCH_COMMAND_LINK_CLS_SUC 0x09
#define DWC_MATCH_COMMAND_LINK_CLS_REP 0x0A
#define DWC_MATCH_COMMAND_CANCEL 0x0C
#define DWC_MATCH_COMMAND_CANCEL_SYN 0x0D
#define DWC_MATCH_COMMAND_CANCEL_SYN_ACK 0x0E
#define DWC_MATCH_COMMAND_CANCEL_ACK 0x0F
#define DWC_MATCH_COMMAND_SC_CLOSE_CL 0x10
#define DWC_MATCH_COMMAND_CL_WAIT_POLL 0x40
#define DWC_MATCH_COMMAND_SV_KA_TO_CL 0x41
#define DWC_MATCH_COMMAND_SVDOWN_QUERY 0x52
#define DWC_MATCH_COMMAND_SVDOWN_ACK 0x53
#define DWC_MATCH_COMMAND_SVDOWN_NAK 0x54
#define DWC_MATCH_COMMAND_SVDOWN_KEEP 0x55
#define DWC_MATCH_COMMAND_RETRY_SB_SEARCH 0x70
#define DWC_MATCH_COMMAND_SUSPEND_MATCH 0x82
#define DWC_MATCH_COMMAND_SERVER_POLL 0x83
#define DWC_MATCH_COMMAND_DUMMY 0xFF

#define DWC_MATCH_RESV_DENY_REASON_SV_FULL 0x10

// Retries, and times in ms
#define DWC_MATCH_CMD_RESEND_INTERVAL_MSEC 3000
#define DWC_MATCH_CMD_RTT_TIMEOUT 6000
#define DWC_MATCH_SB_UPDATE_TIMEOUT 13000
#define DWC_MATCH_CMD_RETRY_MAX 5
#define DWC_MATCH_SYN_ACK_WAIT_TIME DWC_MATCH_CMD_RTT_TIMEOUT
#define DWC_MATCH_CANCEL_SYN_ACK_WAIT_TIME DWC_MATCH_CMD_RTT_TIMEOUT
#define DWC_MATCH_RESV_KEEP_TIME_ANYBODY DWC_MATCH_CMD_RTT_TIMEOUT
#define DWC_MATCH_RESV_KEEP_TIME_FRIEND (DWC_MATCH_CMD_RTT_TIMEOUT + DWC_MATCH_SB_UPDATE_TIMEOUT)
#define DWC_WAIT_NN_RETRY_TIMEOUT 10000
#define DWC_GT2_CONNECT_TIMEOUT 5000
#define DWC_WAIT_GT2_CONNECT_TIMEOUT (DWC_GT2_CONNECT_TIMEOUT * DWC_MATCH_CMD_RETRY_MAX)
#define DWC_MATCH_LINK_CLS_TIMEOUT 30000
#define DWC_MATCH_CL_WAIT_TIMEOUT 30000
#define DWC_MAX_MATCH_NN_RETRY 1
#define DWC_MATCH_NN_FAILURE_MAX 5

// Keys that all consoles report to the master server
#define DWC_QR2_PID_KEY NUM_RESERVED_KEYS
#define DWC_QR2_MATCH_TYPE_KEY (NUM_RESERVED_KEYS + 1)
#define DWC_QR2_MATCH_VER_KEY (NUM_RESERVED_KEYS + 2)
#define DWC_QR2_MATCH_EVAL_KEY (NUM_RESERVED_KEYS + 3)
#define DWC_QR2_GROUP_ID_KEY (NUM_RESERVED_KEYS + 4)
#define DWC_QR2_HOST_STATE_KEY (NUM_RESERVED_KEYS + 5)
#define DWC_QR2_SUSPEND_KEY (NUM_RESERVED_KEYS + 6)

#define DWC_QR2_RESERVED_KEYS (100 - NUM_RESERVED_KEYS)
#define DWC_QR2_GAME_RESERVED_KEYS (MAX_REGISTERED_KEYS - NUM_RESERVED_KEYS - DWC_QR2_RESERVED_KEYS)
#define DWC_QR2_GAME_KEY_START 100 // first key of the application

#define DWC_QR2_PID_KEY_STR "dwc_pid"
#define DWC_QR2_MATCH_TYPE_KEY_STR "dwc_mtype"
#define DWC_QR2_GROUP_ID_KEY_STR "dwc_groupid"
#define DWC_QR2_HOST_STATE_KEY_STR "dwc_hoststate"
#define DWC_QR2_SUSPEND_KEY_STR "dwc_suspend"
#define DWC_QR2_MATCH_VER_KEY_STR "dwc_mver"
#define DWC_QR2_MATCH_EVAL_KEY_STR "dwc_eval"

#define DWC_SB_UPDATE_MAX_SERVERS 6

// Header of a command to another console, in little endian order.
typedef struct DWCSBMessageHeader {
    /* 0x00 */ char identifier[4];
    /* 0x04 */ u32 version;
    /* 0x08 */ u8 command;
    /* 0x09 */ u8 size; // of the data
    /* 0x0A */ u16 qr2Port;
    /* 0x0C */ u32 qr2IP;
    /* 0x10 */ int profileID;
} DWCSBMessageHeader;

// 0x94 bytes
typedef struct DWCSBMessage {
    /* 0x00 */ DWCSBMessageHeader header;
    /* 0x14 */ u32 data[DWC_MAX_CONNECTIONS];
} DWCSBMessage;

// Console of a match, 0x30 bytes
typedef struct DWCNodeInfo {
    /* 0x00 */ int profileID;
    /* 0x04 */ u32 publicIP;
    /* 0x08 */ u32 privateIP;
    /* 0x0C */ u16 publicPort;
    /* 0x0E */ u16 privatePort;
    /* 0x10 */ u32 connectionIP; // address that reaches the console
    /* 0x14 */ u16 connectionPort;
    /* 0x16 */ u8 aid;
    /* 0x17 */ u8 hasPrivateAddress;
    /* 0x18 */ int meshRetries; // failed negotiations between two clients
    /* 0x20 */ s64 connectionDeadline;
    /* 0x28 */ u8 reservationData[4]; // of the application
    /* 0x2C */ u32 _2C;
} DWCNodeInfo;

typedef struct DWCNodeInfoList {
    /* 0x000 */ int count;
    /* 0x008 */ DWCNodeInfo nodes[DWC_MAX_CONNECTIONS];
} DWCNodeInfoList;

// How this console takes part in a match
enum DWCMatchType {
    DWC_MATCH_TYPE_ANYBODY = 0,
    DWC_MATCH_TYPE_FRIEND = 1,
    DWC_MATCH_TYPE_SC_SV = 2,
    DWC_MATCH_TYPE_SC_CL = 3,
    DWC_MATCH_TYPE_NUM = 4
};

// Role of this console while the consoles connect
enum DWCMatchRole {
    DWC_MATCH_ROLE_NONE = 0,
    DWC_MATCH_ROLE_CLIENT = 1,
    DWC_MATCH_ROLE_SERVER = 2
};

// The names are those in the log messages.
typedef enum DWCMatchState {
    DWC_MATCH_STATE_INIT = 0,
    DWC_MATCH_STATE_CL_WAITING = 1,
    DWC_MATCH_STATE_CL_SEARCH_HOST = 2,
    DWC_MATCH_STATE_CL_WAIT_RESV = 3,
    DWC_MATCH_STATE_CL_SEARCH_EVAL_HOST = 4,
    DWC_MATCH_STATE_CL_NN = 5,
    DWC_MATCH_STATE_CL_GT2 = 6,
    DWC_MATCH_STATE_CL_CANCEL_SYN = 7,
    DWC_MATCH_STATE_CL_SYN = 8,
    DWC_MATCH_STATE_CL_SVDOWN_1 = 9,
    DWC_MATCH_STATE_CL_SVDOWN_2 = 10,
    DWC_MATCH_STATE_CL_SVDOWN_3 = 11,
    DWC_MATCH_STATE_CL_SEARCH_GROUPID_HOST = 12,
    DWC_MATCH_STATE_SV_WAITING = 13,
    DWC_MATCH_STATE_SV_OWN_NN = 14,
    DWC_MATCH_STATE_SV_OWN_GT2 = 15,
    DWC_MATCH_STATE_SV_WAIT_CL_LINK = 16,
    DWC_MATCH_STATE_SV_CANCEL_SYN = 17,
    DWC_MATCH_STATE_SV_CANCEL_SYN_WAIT = 18,
    DWC_MATCH_STATE_SV_SYN = 19,
    DWC_MATCH_STATE_SV_SYN_WAIT = 20,
    DWC_MATCH_STATE_WAIT_CLOSE = 21,
    DWC_MATCH_STATE_SEARCH_OWN = 22,
    DWC_MATCH_STATE_SV_SYN_CLOSE_WAIT = 23,
    DWC_MATCH_STATE_NUM = 24
} DWCMatchState;

// What is cleared before the search starts again
typedef enum DWCMatchResetLevel {
    DWC_MATCH_RESET_ALL = 0,
    DWC_MATCH_RESET_RESTART = 1,
    DWC_MATCH_RESET_CONTINUE = 2, // keeps the match
    DWC_MATCH_RESET_NUM = 3
} DWCMatchResetLevel;

// Step after which DWCi_PostProcessConnection continues
typedef enum DWCPostProcessConnection {
    DWC_PP_CONNECTION_SV_CONNECT = 0,
    DWC_PP_CONNECTION_CL_GT2_CONNECT = 1,
    DWC_PP_CONNECTION_CL_GT2_ACCEPT = 2,
    DWC_PP_CONNECTION_SYN_FINISH = 3,
    DWC_PP_CONNECTION_NUM = 4
} DWCPostProcessConnection;

// NAT negotiation in progress, 0xC bytes
typedef struct DWCNNInfo {
    /* 0x0 */ u8 isQR2;
    /* 0x1 */ u8 retryCount;
    /* 0x2 */ u16 port;
    /* 0x4 */ u32 ip;
    /* 0x8 */ int cookie; // 0: no negotiation
} DWCNNInfo;

// Last command that may have to be sent again, 0x98 bytes
typedef struct DWCMatchCommandControl {
    /* 0x00 */ u8 command;
    /* 0x01 */ u8 count;
    /* 0x02 */ u16 port;
    /* 0x04 */ u32 ip;
    /* 0x08 */ u32 data[DWC_MAX_CONNECTIONS];
    /* 0x88 */ int profileID;
    /* 0x8C */ int len;
    /* 0x90 */ s64 sendTime;
} DWCMatchCommandControl;

// 0x910 bytes. volatile shows in the code of 0x806B5860 (matchType), 0x806C5C10 (qr2MatchType),
// 0x806BB6C0 (hostState), 0x806C3670 (qr2Reservation) and 0x806B4940 (profileID), among others.
typedef struct DWCMatchControl {
    /* 0x000 */ GPConnection* pGpObj;
    /* 0x004 */ GT2Socket* pGt2Socket;
    /* 0x008 */ GT2ConnectionCallbacks* gt2Callbacks;
    /* 0x00C */ u8 gt2ConnectCount;
    /* 0x00D */ u8 matchingComplete;
    /* 0x010 */ qr2_t qr2Obj;
    /* 0x014 */ volatile u8 matchType;    // 2: server, 3: client, 0: neither
    /* 0x015 */ volatile u8 qr2MatchType; // DWCMatchType
    /* 0x016 */ volatile u8 hostState;      // DWCMatchRole
    /* 0x017 */ u8 qr2NumEntry;         // without this console
    /* 0x018 */ u8 qr2IsReserved;
    /* 0x019 */ u8 _019;
    /* 0x01C */ u32 suspendAIDBitmap; // consoles that wait
    /* 0x020 */ s64 lastSuspendRequestTick;
    /* 0x028 */ BOOL matchingSuspended;
    /* 0x02C */ int requestedSuspendState; // 0xFF: none
    /* 0x030 */ u8 suspendRequestAcknowledged;
    /* 0x034 */ DWCSuspendCallback suspendCallback;
    /* 0x038 */ void* suspendParam;
    /* 0x040 */ s64 suspendStartTick;
    /* 0x048 */ BOOL restartSuspendRequest;
    /* 0x04C */ BOOL suspendRequestPending;
    /* 0x050 */ u8 qr2ShutdownFlag;
    /* 0x058 */ DWCNodeInfoList nodeList;
    /* 0x660 */ DWCNodeInfo serverNode;
    /* 0x690 */ DWCNodeInfo newClientNode;
    /* 0x6C0 */ BOOL meshConnecting;
    /* 0x6C4 */ DWCMatchState meshState;
    /* 0x6C8 */ DWCNodeInfo meshNode;
    /* 0x6F8 */ u16 qr2Port;
    /* 0x6FC */ u32 qr2IP;
    /* 0x700 */ volatile int qr2Reservation;
    /* 0x704 */ ServerBrowser sbObj;
    /* 0x708 */ int sbUpdateFlag; // 0: no search is due, 1: soon, 2: after a failed search
    /* 0x710 */ s64 sbUpdateTick;
    /* 0x718 */ s64 sbUpdateRequestTick;
    /* 0x720 */ u8 nnRecvCount;
    /* 0x721 */ u8 nnFailureCount;
    /* 0x722 */ u16 nnCookieRand;
    /* 0x724 */ int nnLastCookie;
    /* 0x728 */ s64 nnFailedTime;
    /* 0x730 */ s64 nnFinishTime;
    /* 0x738 */ DWCNNInfo nnInfo;
    /* 0x744 */ DWCMatchState state;
    /* 0x748 */ u8 clLinkProgress;
    /* 0x749 */ u8 friendCount;
    /* 0x74A */ u8 _74A[6];
    /* 0x750 */ u8 resvWaitCount;
    /* 0x751 */ u8 closeState; // no reaction to closed connections
    /* 0x752 */ u8 cancelState;
    /* 0x753 */ u8 scResvRetryCount;
    /* 0x754 */ u8 synResendCount;
    /* 0x755 */ u8 cancelSynResendCount;
    /* 0x756 */ u8 clWaitTimeoutCount;
    /* 0x757 */ u8 clientLinkPending;
    /* 0x758 */ u16 baseLatency;
    /* 0x75A */ u16 cancelBaseLatency;
    /* 0x75C */ int reservationRequestID;
    /* 0x760 */ BOOL cmdResendFlag;
    /* 0x768 */ s64 cmdResendTick;
    /* 0x770 */ u32 cmdTimeoutTime; // ms
    /* 0x778 */ s64 cmdTimeoutStartTick;
    /* 0x780 */ int synAckBit;
    /* 0x784 */ int cancelSynAckBit;
    /* 0x788 */ s64 lastSynSent;
    /* 0x790 */ s64 lastCancelSynSent;
    /* 0x798 */ s64 closedTime;
    /* 0x7A0 */ s64 clWaitTime;
    /* 0x7A8 */ volatile int profileID; // of this console
    /* 0x7AC */ int reqProfileID;   // server that got the reservation
    /* 0x7B0 */ int cbEventPid; // console that joined last, 0: this one
    /* 0x7B4 */ const char* gameName;
    /* 0x7B8 */ const char* secretKey;
    /* 0x7BC */ DWCAccount* friendList;
    /* 0x7C0 */ int friendListLen;
    /* 0x7C4 */ u8 friendIdxList[DWC_MAX_MATCH_IDX_LIST];
    /* 0x804 */ int friendIdxListLen;
    /* 0x808 */ DWCMatchCommandControl cmdCnt;
    /* 0x8A0 */ DWCMatchedSCCallback matchedCallback;
    /* 0x8A4 */ void* matchedParam;
    /* 0x8A8 */ DWCNewClientCallback newClientCallback;
    /* 0x8AC */ void* newClientParam;
    /* 0x8B0 */ DWCEvalPlayerCallback evalCallback;
    /* 0x8B4 */ void* evalParam;
    /* 0x8B8 */ u32 serverDownAckBitmap; // one bit for each console
    /* 0x8BC */ u32 serverDownBaseBitmap;
    /* 0x8C0 */ u32 groupID;
    /* 0x8C4 */ u8 groupSearchRetryCount;
    /* 0x8C8 */ BOOL groupReconnect;
    /* 0x8CC */ u8 backupRetryCount;
    /* 0x8CD */ u8 serverDownNakCount;
    /* 0x8D0 */ s64 lastServerPollTick;
    /* 0x8D8 */ u8 searchServerNext;
    /* 0x8DC */ u32 serverSearchCount;
    /* 0x8E0 */ int topology;
    /* 0x8E4 */ u8 reservationDenyReason; // of the last reservation
    /* 0x8E5 */ u8 closeAllRequested;
    /* 0x8E6 */ u8 serverReservationRetryLimit;
    /* 0x8E8 */ DWCReservationCallback reservationCallback;
    /* 0x8EC */ u8 reservationData[4];
    /* 0x8F0 */ void* reservationParam;
    /* 0x8F4 */ BOOL acceptNewClients;
    /* 0x8F8 */ u32 serverPollingUID;
    /* 0x900 */ s64 suspendRetryInterval; // ms
    /* 0x908 */ BOOL matchLockEnabled;
} DWCMatchControl;

BOOL DWC_CancelMatching(void); // cancels the matching

void DWCi_MatchInit(DWCMatchControl* control, GPConnection* connection, GT2Socket* socket,
                 GT2ConnectionCallbacks* callbacks, const char* gameName, const char* secretKey, DWCAccount* list,
                 int listLength);

// Start a match with anybody, as a server, and as a client of a server
void DWCi_ConnectToAnybodyAsync(int type, u8 maxNodeNum, const char* filter, DWCMatchedSCCallback callback, void* param,
                 DWCNewClientCallback newClientCallback, void* newClientParam, DWCEvalPlayerCallback evalCallback,
                 void* evalParam, DWCReservationCallback attemptCallback, const u8* userData, void* attemptParam);
void DWCi_ConnectToFriendsAsync(int type, const u8* friendIndices, int friendNum, u8 maxNodeNum,
                                DWCMatchedSCCallback callback, void* param, DWCNewClientCallback newClientCallback,
                                void* newClientParam, DWCEvalPlayerCallback evalCallback, void* evalParam,
                                DWCReservationCallback attemptCallback, const u8* userData, void* attemptParam);
void DWCi_ConnectToGameServerByGroupID(int type, u32 groupId, DWCMatchedSCCallback callback, void* param,
                                       DWCNewClientCallback newClientCallback, void* newClientParam,
                                       DWCReservationCallback attemptCallback, const u8* userData, void* attemptParam);
void DWCi_SetupGameServer(int type, u8 maxNodeNum, DWCMatchedSCCallback callback, void* param,
                 DWCNewClientCallback newClientCallback, void* newClientParam, DWCReservationCallback attemptCallback,
                 const u8* userData, void* attemptParam);
void DWCi_ConnectToGameServerAsync(int type, int serverProfileId, DWCMatchedSCCallback callback, void* param,
                 DWCNewClientCallback newClientCallback, void* newClientParam, DWCReservationCallback attemptCallback,
                 const u8* userData, void* attemptParam);
void DWCi_MatchProcess(BOOL isMatching); // process

// Callbacks of the GT2 socket
GT2Bool DWCi_GT2UnrecognizedMessageCallback(GT2Socket socket, unsigned int ip, unsigned short port, GT2Byte* message, int size);
void DWCi_GT2ConnectAttemptCallback(GT2Socket socket, GT2Connection connection, unsigned int ip, unsigned short port, int latency,
                 GT2Byte* message, int size);
void DWCi_GT2ConnectedCallback(GT2Connection connection, GT2Result result, GT2Byte* message, int size);

void DWCi_MatchGPRecvBuddyMsgCallback(GPConnection* connection, int profileId, char* message);
void DWCi_StopMatching(int error, int code);
void DWCi_ClearQR2Key(void); // clears the keys of the reporting library

BOOL DWCi_ProcessMatchClosing(int error, int code, int profileId);
// Sends the state of the matching as the status of the player.
GPResult DWCi_GPSetServerStatus(int status);

void DWCi_ProcessMatchSCClosing(int profileId);
void DWCi_ShutdownMatch(void); // end of the module
BOOL DWCi_IsShutdownMatch(void); // TRUE if the module is not initialised
void DWCi_CloseMatch(void);

// TRUE if the matching of a friend is locked.
BOOL DWCi_IsLockedBuddyStatus(const GPBuddyStatus* status);

// Data and unreliable commands of the library from another console
void DWCi_ProcessMatchSynPacket(u8 aid, u16 type, const void* message, int size);
void DWCi_ProcessMatchSynPacketSub_Hybrid(u8 aid, u16 type, const u32* message, int wordNum);
void DWCi_HandleGT2UnreliableMatchCommandMessage(const u8* message, u32 size);

BOOL DWCi_IsBackupMine(void); // TRUE if this console is the backup of the server
int DWCi_SendServerPolling(BOOL isForced); // tells the clients which consoles are alive
BOOL DWCi_IsServerChanging(void);
void DWCi_SetMatchStatus(DWCMatchState state);
BOOL DWCi_IsServerChangeEnabled(void);
void DWCi_NodeInfoList_Clear(void); // forgets all consoles
int DWCi_NodeInfoList_GetCount(void); // number of consoles
BOOL DWCi_NodeInfoList_RemoveAID(u8 aid); // forgets a console
DWCNodeInfo* DWCi_NodeInfoList_GetServerNodeInfo(void); // the server
DWCNodeInfo* DWCi_NodeInfoList_GetNodeInfoForIndex(int index);
DWCNodeInfo* DWCi_NodeInfoList_GetNodeInfoForProfileID(int profileId);
DWCNodeInfo* DWCi_NodeInfoList_GetNodeInfoForAID(u8 aid);
int DWCi_StopMeshMaking(void);
BOOL DWCi_IsFullMesh(void);
void DWCi_FreeNegotiateList(void);

int DWCi_QR2Startup(int profileId); // starts the reporting library
void DWCi_ProcessMatchPollingPacket(const u32* data);
void DWCi_ResetMatchParam(DWCMatchResetLevel level);
void DWCi_SetMatchCommonParam(u8 matchType, u8 maxNodeNum, DWCMatchedSCCallback callback, void* param);
SBError DWCi_SBUpdateAsync(int profileId);
NegotiateError DWCi_NNStartupAsync(BOOL isChild, int cookie, DWCNodeInfo* node);

// Commands to and from the other consoles
int DWCi_SendMatchCommand(u8 command, int profileId, u32 ip, u16 port, const u32* data, int dataNum);
BOOL DWCi_ProcessRecvMatchCommand(u8 command, int profileId, u32 ip, u16 port, const u32* data, int dataNum);

// Answer to a console that wants to connect
u8 DWCi_CheckResvCommand(int profileId, u32 qr2Ip, u32 qr2Port, u32 matchType, BOOL isGroupId, u32 connectionType,
               u8* userData, BOOL isMesh);
u8 DWCi_CheckResvCommand_Sub(int profileId, u32 qr2Ip, u32 qr2Port, u32 matchType, BOOL isGroupId, u32 connectionType,
               u8* userData, BOOL isMesh);
int DWCi_ProcessResvOK(int profileId, u32 ip, u16 port);
int DWCi_SendResvCommand(int profileId, BOOL isDelayed);
int DWCi_SendResvCommandToFriend(BOOL isDelayed, BOOL keepIndex, int lastProfileId);
BOOL DWCi_RetryReserving(int lastProfileId);
BOOL DWCi_CancelPreConnectedServerProcessWithResetLevel(int profileId, int level);
BOOL DWCi_CancelPreConnectedClientProcess(int profileId);
void DWCi_PostProcessConnection(DWCPostProcessConnection type);
void DWCi_CommitConnectedNode(void);
BOOL DWCi_PostProcessSVConnectionHybrid(void);
BOOL DWCi_PostProcessSVConnectionFullmesh(void);
void DWCi_DoCancelMatch(void);
void DWCi_RestartFromCancel(DWCMatchResetLevel level);
BOOL DWCi_CloseShutdownClientSC(u32 bitmap);
void DWCi_SendMatchSynPacket(u8 aid, u16 type);
BOOL DWCi_ProcessMatchSynTimeout(void);
BOOL DWCi_ProcessCancelMatchSynCommand(int profileId, int command, int clientProfileId);
BOOL DWCi_ProcessCancelMatchSynTimeout(void);

// Errors of the GameSpy SDK; they return the error, or 0 if the matching can go on.
int DWCi_HandleSBError(int result); // server browsing
int DWCi_HandleQR2Error(int result); // query and reporting

void DWCi_SBCallback(ServerBrowser browser, SBCallbackReason reason, SBServer server, void* param);
void DWCi_SBPrintServerData(SBServer server); // logs the server
BOOL DWCi_EvaluateServers(BOOL mustSort);   // evaluates the servers, FALSE if none is left
void DWCi_RandomizeServers(void);

// Callbacks of the reporting library
void DWCi_QR2ServerKeyCallback(int key, qr2_buffer_t buffer, void* param);
void DWCi_QR2PlayerKeyCallback(int key, int index, qr2_buffer_t buffer, void* param);
void DWCi_QR2TeamKeyCallback(int key, int index, qr2_buffer_t buffer, void* param);
void DWCi_QR2KeyListCallback(qr2_key_type type, qr2_keybuffer_t buffer, void* param);
int DWCi_QR2CountCallback(qr2_key_type type, void* param);
void DWCi_QR2AddErrorCallback(qr2_error_t error, char* message, void* param);
void DWCi_QR2PublicAddrCallback(unsigned int ip, unsigned short port, void* param);
void DWCi_QR2NatnegCallback(int cookie, void* param);
void DWCi_QR2ClientMsgCallback(char* message, int length, void* param);

// Callbacks of the NAT negotiation
void DWCi_NNProgressCallback(NegotiateState state, void* param);
void DWCi_NNCompletedCallback(NegotiateResult result, SOCKET socket, struct sockaddr_in* address, void* param);

BOOL DWCi_SendServerDownQuery(void);
void DWCi_SetupGameServer_InterChange(BOOL isNewGroup);
BOOL DWCi_ProcessRequestMatch(u8 aid, BOOL suspend, int reply);
BOOL DWCi_StartMatch(void);
BOOL DWCi_RequestSuspendMatchAsync(BOOL suspend, DWCSuspendCallback callback, void* param);
BOOL DWCi_RequestSuspendMatchProcess(void);
BOOL DWCi_RequestSuspendMatch(BOOL suspend);
BOOL DWCi_NodeInfoList_RemoveProfileID(int profileId); // forgets a console
s64 DWCi_GetNextMeshMakeTryTick(void);

void DWCi_SetMatchProfileID(int profileId);
void DWCi_RegisterMatchQR2Keys(void);

#ifdef __cplusplus
}
#endif

#endif
