// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "dwc/dwc_main.h"

#include "dwc/dwc_common.h"
#include "dwc/dwc_error.h"
#include "dwc/dwc_friend.h"
#include "dwc/dwc_gamespy.h"
#include "dwc/dwc_login.h"
#include "dwc/dwc_match.h"
#include "dwc/dwc_memfunc.h"
#include "dwc/dwc_nonport.h"
#include "dwc/dwc_report.h"
#include "dwc/dwc_transport.h"

#include <ctype.h>
#include <macros.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEFAULT_BUFFER_SIZE 0x2000
#define PORT_BASE 0xC000
#define PORT_RANGE 0x4000
#define PRODUCT_NAMESPACE 16
#define PRODUCT_PARTNER 11
#define MASTER_SERVER_NUM 20
#define MULTIPLIER -1664117991

// 0x1498 bytes
typedef struct DWCControl {
    /* 0x0000 */ GT2Socket gt2Socket;
    /* 0x0004 */ GT2ConnectionCallbacks gt2Callbacks;
    /* 0x0014 */ int gt2SendBufSize;
    /* 0x0018 */ int gt2RecvBufSize;
    /* 0x001C */ GPConnection gpObj;
    /* 0x0020 */ DWCUserData* userdata;
    /* 0x0024 */ DWCState state;
    /* 0x0028 */ DWCState lastState;
    /* 0x002C */ u8 _02C;
    /* 0x002D */ u8 ownCloseFlag; // this console closes its connections
    /* 0x002E */ u8 _02E[2];
    /* 0x0030 */ wchar_t playerName[DWC_MAX_PLAYER_NAME];
    /* 0x0064 */ int profileID;
    /* 0x0068 */ const char* gameName;
    /* 0x006C */ const char* secretKey;
    /* 0x0070 */ DWCLoginCallback loginCallback;
    /* 0x0074 */ void* loginParam;
    /* 0x0078 */ DWCUpdateServersCallback updateServersCallback;
    /* 0x007C */ void* updateServersParam;
    /* 0x0080 */ DWCMatchedSCCallback matchedCallback;
    /* 0x0084 */ void* matchedParam;
    /* 0x0088 */ DWCConnectionClosedCallback closedCallback;
    /* 0x008C */ void* closedParam;
    /* 0x0090 */ DWCLoginControl logcnt;
    /* 0x02F8 */ DWCFriendControl friendcnt;
    /* 0x0360 */ DWCMatchControl matchcnt;
    /* 0x0C70 */ DWCTransportInfo transinfo;
} DWCControl;

static DWCControl* stpDwcCnt = NULL;
static int stLastSocketError = 0;
static GT2Connection stGt2ConnectionList[DWC_MAX_CONNECTIONS];
static DWCConnectionInfo stConnectionInfoList[DWC_MAX_CONNECTIONS];
static u8 stAidList[DWC_MAX_CONNECTIONS];

static inline void DWCi_CacheDNSQueries(const char* gameName);
static GPResult DWCi_HandleGPError(GPResult result);
static GT2Result DWCi_HandleGT2Error(GT2Result result);
static void DWCi_SetState(DWCState state);
static BOOL DWCi_HasConnectionList(void);
static int DWCi_DeleteNodeAID(u8 aid);
static void DWCi_LoginCallback(int error, int profileId, void* param);
static void DWCi_UpdateServersCallback(int error, BOOL changed, void* param);
static void DWCi_MatchedCallback(int error, BOOL cancel, BOOL self, BOOL isServer, int index, void* param);
static void DWCi_GPErrorCallback(GPConnection* connection, GPErrorArg* arg, void* param);
static void DWCi_GPRecvBuddyMessageCallback(GPConnection* connection, GPRecvBuddyMessageArg* arg, void* param);
static void DWCi_GT2ClosedCallback(GT2Connection connection, GT2CloseReason reason);
static void DWCi_GT2PingCallback(GT2Connection connection, int latency);
static void DWCi_GT2SocketErrorCallback(GT2Socket socket);

static inline void DWCi_PrintNodeInfo(DWCControl* control, int index);
static inline void DWCi_PrintReservationData(DWCControl* control, int index);

static void DWCi_ClearGT2ConnectionList(void) {
    memset(stGt2ConnectionList, 0, sizeof(stGt2ConnectionList));
    memset(stConnectionInfoList, 0, sizeof(stConnectionInfoList));
}

void DWC_InitFriendsMatch(DWCUserData* userData, int productId, const char* secretKey, int sendSize, int recvSize,
                 DWCAccount* list, int listLength) {
    int length;

    DWC_Printf(DWC_REPORTFLAG_DEBUG, "!!DWC_InitFriendsMatch() was called!!\n");

    stpDwcCnt = DWC_Alloc(DWC_ALLOCTYPE_BASE, sizeof(DWCControl));
    memset(stpDwcCnt, 0, sizeof(DWCControl));
    DWC_ClearError();

    stpDwcCnt->gt2Socket = NULL;
    stpDwcCnt->gt2Callbacks.connected = DWCi_GT2ConnectedCallback;
    stpDwcCnt->gt2Callbacks.received = DWCi_GT2ReceivedCallback;
    stpDwcCnt->gt2Callbacks.closed = DWCi_GT2ClosedCallback;
    stpDwcCnt->gt2Callbacks.ping = DWCi_GT2PingCallback;
    stpDwcCnt->gt2SendBufSize = sendSize ? sendSize : DEFAULT_BUFFER_SIZE;
    stpDwcCnt->gt2RecvBufSize = recvSize ? recvSize : DEFAULT_BUFFER_SIZE;
    stpDwcCnt->gpObj = NULL;
    stpDwcCnt->userdata = userData;
    stpDwcCnt->state = DWC_STATE_INIT;
    stpDwcCnt->lastState = DWC_STATE_INIT;
    stpDwcCnt->ownCloseFlag = FALSE;
    stpDwcCnt->profileID = 0;
    stpDwcCnt->gameName = gcd_gamename;
    stpDwcCnt->secretKey = gcd_secret_key;
    stpDwcCnt->loginCallback = NULL;
    stpDwcCnt->loginParam = NULL;
    stpDwcCnt->updateServersCallback = NULL;
    stpDwcCnt->updateServersParam = NULL;
    stpDwcCnt->matchedCallback = NULL;
    stpDwcCnt->matchedParam = NULL;
    stpDwcCnt->closedCallback = NULL;
    stpDwcCnt->closedParam = NULL;
    DWCi_ClearGT2ConnectionList();

    DWCi_LoginInit(&stpDwcCnt->logcnt, userData, &stpDwcCnt->gpObj, productId, userData->mGameCode,
                stpDwcCnt->playerName, DWCi_LoginCallback, NULL);
    DWCi_FriendInit(&stpDwcCnt->friendcnt, &stpDwcCnt->gpObj, stpDwcCnt->playerName, list, listLength);
    DWCi_MatchInit(&stpDwcCnt->matchcnt, &stpDwcCnt->gpObj, &stpDwcCnt->gt2Socket, &stpDwcCnt->gt2Callbacks,
                gcd_gamename, gcd_secret_key, list, listLength);
    DWCi_InitTransport(&stpDwcCnt->transinfo);

    length = strlen(secretKey) < sizeof(gcd_secret_key) ? strlen(secretKey) : sizeof(gcd_secret_key) - 1;
    DWCi_Np_CPUCopyFast(gcd_secret_key, secretKey, length);
    gcd_secret_key[length] = '\0';
}

void DWC_ShutdownFriendsMatch(void) {
    DWC_Printf(DWC_REPORTFLAG_DEBUG, "!!DWC_ShutdownFriendsMatch() was called!! stpDwcCnt = 0x%x\n", stpDwcCnt);

    if (stpDwcCnt == NULL) {
        return;
    }

    if (stpDwcCnt->matchcnt.qr2Obj != NULL) {
        qr2_shutdown(stpDwcCnt->matchcnt.qr2Obj);
        stpDwcCnt->matchcnt.qr2Obj = NULL;
    }
    stpDwcCnt->matchcnt.qr2ShutdownFlag = FALSE;

    if (stpDwcCnt->matchcnt.sbObj != NULL) {
        ServerBrowserFree(stpDwcCnt->matchcnt.sbObj);
        stpDwcCnt->matchcnt.sbObj = NULL;
    }
    DWCi_FreeNegotiateList();
    DWCi_BeginCloseStatsConnection();
    CloseStatsConnection();
    DWCi_EndCloseStatsConnection();

    if (stpDwcCnt->gpObj != NULL) {
        gpSetCallback(&stpDwcCnt->gpObj, GP_ERROR, NULL, NULL);
        gpSetCallback(&stpDwcCnt->gpObj, GP_RECV_BUDDY_MESSAGE, NULL, NULL);
        gpSetCallback(&stpDwcCnt->gpObj, GP_RECV_BUDDY_REQUEST, NULL, NULL);
        gpSetCallback(&stpDwcCnt->gpObj, GP_RECV_BUDDY_STATUS, NULL, NULL);
        gpProcess(&stpDwcCnt->gpObj);
        gpDestroy(&stpDwcCnt->gpObj);
        stpDwcCnt->gpObj = NULL;
    }

    DWCi_ShutdownLogin();
    DWCi_ShutdownFriend();
    DWCi_ShutdownMatch();
    DWCi_ShutdownTransport();

    if (stpDwcCnt->gt2Socket != NULL) {
        gt2CloseSocket(stpDwcCnt->gt2Socket);
        stpDwcCnt->gt2Socket = NULL;
    }

    DWC_Free(DWC_ALLOCTYPE_BASE, stpDwcCnt, 0);
    stpDwcCnt = NULL;
}

void DWC_ProcessFriendsMatch(void) {
    if (stpDwcCnt == NULL || stpDwcCnt->state == DWC_STATE_INIT || DWCi_IsError()) {
        return;
    }

    switch (stpDwcCnt->state) {
        case DWC_STATE_AVAILABLE_CHECK:
            switch (GSIAvailableCheckThink()) {
                case GSIACAvailable:
                    DWC_Printf(DWC_REPORTFLAG_ACHECK, "Confirmed the backend of GameSpy server.\n");
                    if (DWCi_HandleGPError(gpInitialize(&stpDwcCnt->gpObj, stpDwcCnt->logcnt.productID,
                                                PRODUCT_NAMESPACE, PRODUCT_PARTNER))) {
                        return;
                    }
                    if (DWCi_HandleGPError(gpSetCallback(&stpDwcCnt->gpObj, GP_ERROR, (GPCallback)DWCi_GPErrorCallback,
                                                         NULL))) {
                        return;
                    }
                    if (DWCi_HandleGPError(gpSetCallback(&stpDwcCnt->gpObj, GP_RECV_BUDDY_MESSAGE,
                                                  (GPCallback)DWCi_GPRecvBuddyMessageCallback, NULL))) {
                        return;
                    }
                    if (DWCi_HandleGPError(gpSetCallback(&stpDwcCnt->gpObj, GP_RECV_BUDDY_AUTH,
                                                  (GPCallback)DWCi_GPRecvBuddyAuthCallback, NULL))) {
                        return;
                    }
                    if (DWCi_HandleGPError(gpSetCallback(&stpDwcCnt->gpObj, GP_RECV_BUDDY_REQUEST,
                                                  (GPCallback)DWCi_GPRecvBuddyRequestCallback, NULL))) {
                        return;
                    }
                    if (DWCi_HandleGPError(gpSetCallback(&stpDwcCnt->gpObj, GP_RECV_BUDDY_STATUS,
                                                  (GPCallback)DWCi_GPRecvBuddyStatusCallback, NULL))) {
                        return;
                    }

                    DWCi_SetState(DWC_STATE_LOGIN);
                    if (!DWCi_LoginAsync()) {
                        DWCi_StopLogin(DWC_ERROR_AUTH_ANY, -20100);
                    }
                    break;
                case GSIACUnavailable:
                    DWCi_StopLogin(DWC_ERROR_AUTH_OUT_OF_SERVICE, -20110);
                    return;
                case GSIACTemporarilyUnavailable:
                    DWCi_StopLogin(DWC_ERROR_AUTH_STOP_SERVICE, -20101);
                    return;
            }
            break;
        case DWC_STATE_LOGIN:
            DWCi_LoginProcess();
            break;
        case DWC_STATE_ONLINE:
            DWCi_FriendProcess();
            DWCi_MatchProcess(FALSE);
            break;
        case DWC_STATE_MATCHING:
            DWCi_MatchProcess(TRUE);
            DWCi_FriendProcess();
            break;
        case DWC_STATE_CONNECTED:
            DWCi_TransportProcess();
            DWCi_FriendProcess();
            if (stpDwcCnt->matchcnt.matchType == DWC_MATCH_TYPE_SC_SV ||
                stpDwcCnt->matchcnt.matchType == DWC_MATCH_TYPE_SC_CL) {
                DWCi_MatchProcess(TRUE);
            } else if (stpDwcCnt->gt2Socket != NULL) {
                DWCi_MatchProcess(FALSE);
            }
            break;
    }

    if (stpDwcCnt->matchcnt.qr2ShutdownFlag == TRUE) {
        if (stpDwcCnt->matchcnt.qr2Obj != NULL) {
            qr2_shutdown(stpDwcCnt->matchcnt.qr2Obj);
            stpDwcCnt->matchcnt.qr2Obj = NULL;
        }
        stpDwcCnt->matchcnt.qr2ShutdownFlag = FALSE;
    }
}

BOOL DWC_LoginAsync(const wchar_t* playerName, const char* reserved, DWCLoginCallback callback, void* param) {
    int length;

    DWC_Printf(DWC_REPORTFLAG_DEBUG, "!!DWC_LoginAsync() was called!!\n");

    if (playerName == NULL) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "ingamesn is NULL!!\n");
        return FALSE;
    }

    if (DWCi_IsError() || stpDwcCnt->state != DWC_STATE_INIT) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "But ignored.\n");
        return FALSE;
    }

    stpDwcCnt->loginCallback = callback;
    stpDwcCnt->loginParam = param;

    if (playerName == NULL || playerName[0] == L'\0') {
        length = 0;
    } else {
        memset(stpDwcCnt->playerName, 0, sizeof(stpDwcCnt->playerName));
        length = _StrLenW(playerName) <= DWC_MAX_PLAYER_NAME - 1 ? _StrLenW(playerName) : DWC_MAX_PLAYER_NAME - 1;
        DWCi_Np_CPUCopyFast(stpDwcCnt->playerName, playerName, length * sizeof(wchar_t));
    }
    stpDwcCnt->playerName[length] = L'\0';

    DWCi_CacheDNSQueries(gcd_gamename);

    DWCi_SetState(DWC_STATE_AVAILABLE_CHECK);
    GSIStartAvailableCheck(stpDwcCnt->gameName);
    return TRUE;
}

// The server browser of GameSpy chooses the master server with the same function.
static int StringHash(const char* s, int numbuckets) {
    goa_uint32 hashcode = 0;

    while (*s != 0) {
        hashcode = (goa_uint32)((int)hashcode * MULTIPLIER + tolower(*s));
        s++;
    }
    return (int)(hashcode % numbuckets);
}

static int DWCi_GetMasterServerIndex(const char* gameName) {
    return StringHash(gameName, MASTER_SERVER_NUM);
}

// Asks for the addresses of all servers, so that later calls do not block.
static inline void DWCi_CacheDNSQueries(const char* gameName) {
    char host[256];

    do {
        if (gethostbyname("gpcm.gs.nintendowifi.net") == NULL) {
            break;
        }
        if (gethostbyname("gpsp.gs.nintendowifi.net") == NULL) {
            break;
        }
        if (gethostbyname("gamestats.gs.nintendowifi.net") == NULL) {
            break;
        }
        if (gethostbyname("gamestats2.gs.nintendowifi.net") == NULL) {
            break;
        }
        if (gameName == NULL) {
            return;
        }

        sprintf(host, "%s.available.gs.nintendowifi.net", gameName);
        if (gethostbyname(host) == NULL) {
            break;
        }
        sprintf(host, "%s.natneg1.gs.nintendowifi.net", gameName);
        if (gethostbyname(host) == NULL) {
            break;
        }
        sprintf(host, "%s.natneg2.gs.nintendowifi.net", gameName);
        if (gethostbyname(host) == NULL) {
            break;
        }
        sprintf(host, "%s.natneg3.gs.nintendowifi.net", gameName);
        if (gethostbyname(host) == NULL) {
            break;
        }
        sprintf(host, "%s.master.gs.nintendowifi.net", gameName);
        if (gethostbyname(host) == NULL) {
            break;
        }
        sprintf(host, "%s.gamestats.gs.nintendowifi.net", gameName);
        if (gethostbyname(host) == NULL) {
            break;
        }
        sprintf(host, "%s.gamestats2.gs.nintendowifi.net", gameName);
        if (gethostbyname(host) == NULL) {
            break;
        }

        sprintf(host, "%s.ms%d.gs.nintendowifi.net", gameName, DWCi_GetMasterServerIndex(gameName));
        if (gethostbyname(host) == NULL) {
            break;
        }

        return;
    } while (FALSE);

    DWC_Printf(DWC_REPORTFLAG_WARNING, "Failed to cache DNS query.\n");
}

BOOL DWC_UpdateServersAsync(const wchar_t* reserved, DWCUpdateServersCallback updateCallback, void* updateParam,
                 DWCFriendStatusCallback statusCallback, void* statusParam, DWCDeleteFriendListCallback deleteCallback,
                 void* deleteParam) {
    DWC_Printf(DWC_REPORTFLAG_DEBUG, "!!DWC_UpdateServersAsync() was called!!\n");

    if (DWCi_IsError() || stpDwcCnt->state < DWC_STATE_ONLINE || DWCi_IsUpdatingServers()) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "But ignored.\n");
        return FALSE;
    }

    stpDwcCnt->updateServersCallback = updateCallback;
    stpDwcCnt->updateServersParam = updateParam;
    DWCi_UpdateServersAsync(stpDwcCnt->logcnt.authToken, stpDwcCnt->logcnt.partnerChallenge, DWCi_UpdateServersCallback,
                            NULL, statusCallback,
                statusParam, deleteCallback, deleteParam);
    return TRUE;
}

BOOL DWC_ConnectToAnybodyAsync(int type, u8 playerNum, const char* filter, DWCMatchedSCCallback callback, void* param,
                 DWCNewClientCallback newClientCallback, void* newClientParam,
                 DWCEvalPlayerCallback evalCallback, void* evalParam,
                 DWCReservationCallback attemptCallback, const u8* userData, void* attemptParam) {
    DWC_Printf(DWC_REPORTFLAG_DEBUG, "!!DWC_ConnectToAnybodyAsync() was called!!\n");

    if (DWCi_IsError() || stpDwcCnt->state != DWC_STATE_ONLINE) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "But ignored.\n");
        return FALSE;
    }

    DWCi_ClearGT2ConnectionList();
    stpDwcCnt->matchedCallback = callback;
    stpDwcCnt->matchedParam = param;
    DWCi_SetState(DWC_STATE_MATCHING);
    stpDwcCnt->matchcnt.qr2MatchType = DWC_MATCH_TYPE_ANYBODY;
    stpDwcCnt->matchcnt.groupReconnect = 0;
    DWCi_ConnectToAnybodyAsync(type, playerNum - 1, filter, DWCi_MatchedCallback, NULL, newClientCallback, newClientParam, evalCallback,
                evalParam, attemptCallback, userData, attemptParam);
    return TRUE;
}

// Removed by the linker. Reconstructed from the text at 0x807BDFB8; the name and body are not proven.
BOOL DWC_ConnectToFriendsAsync(int type, const u8* friendIndices, int friendNum, u8 playerNum,
                               DWCMatchedSCCallback callback, void* param, DWCNewClientCallback newClientCallback,
                               void* newClientParam, DWCEvalPlayerCallback evalCallback, void* evalParam,
                               DWCReservationCallback attemptCallback, const u8* userData, void* attemptParam) {
    DWC_Printf(DWC_REPORTFLAG_DEBUG, "!!DWC_ConnectToFriendsAsync() was called!!\n");

    if (DWCi_IsError() || stpDwcCnt->state != DWC_STATE_ONLINE) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "But ignored.\n");
        return FALSE;
    }

    DWCi_ClearGT2ConnectionList();
    stpDwcCnt->matchedCallback = callback;
    stpDwcCnt->matchedParam = param;
    DWCi_SetState(DWC_STATE_MATCHING);
    stpDwcCnt->matchcnt.qr2MatchType = DWC_MATCH_TYPE_FRIEND;
    stpDwcCnt->matchcnt.groupReconnect = 0;
    DWCi_ConnectToFriendsAsync(type, friendIndices, friendNum, playerNum - 1, DWCi_MatchedCallback, NULL, newClientCallback,
                               newClientParam, evalCallback, evalParam, attemptCallback, userData, attemptParam);
    return TRUE;
}

BOOL DWC_SetupGameServer(int type, u8 playerNum, DWCMatchedSCCallback callback, void* param,
                 DWCNewClientCallback newClientCallback, void* newClientParam,
                 DWCReservationCallback attemptCallback, const u8* userData, void* attemptParam) {
    DWC_Printf(DWC_REPORTFLAG_DEBUG, "!!DWC_SetupGameServer() was called!!\n");

    if (DWCi_IsError() || stpDwcCnt->state != DWC_STATE_ONLINE) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "But ignored.\n");
        return FALSE;
    }

    DWCi_ClearGT2ConnectionList();
    stpDwcCnt->matchedCallback = callback;
    stpDwcCnt->matchedParam = param;
    DWCi_SetState(DWC_STATE_MATCHING);
    stpDwcCnt->matchcnt.qr2MatchType = DWC_MATCH_TYPE_SC_SV;
    stpDwcCnt->matchcnt.groupReconnect = 0;
    DWCi_SetupGameServer(type, playerNum - 1, DWCi_MatchedCallback, NULL, newClientCallback, newClientParam, attemptCallback,
                userData, attemptParam);
    return TRUE;
}

BOOL DWC_ConnectToGameServerAsync(int type, int serverIndex, DWCMatchedSCCallback callback, void* param,
                 DWCNewClientCallback newClientCallback, void* newClientParam,
                 DWCReservationCallback attemptCallback, const u8* userData, void* attemptParam) {
    GPBuddyStatus status;
    int buddyIndex = -1;
    char number[4] = { 0 };
    int profileId;
    int error;

    DWC_Printf(DWC_REPORTFLAG_DEBUG, "!!DWC_ConnectToGameServerAsync() was called!!\n");

    if (DWCi_IsError() || stpDwcCnt->state != DWC_STATE_ONLINE) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "But ignored.\n");
        return FALSE;
    }

    DWCi_ClearGT2ConnectionList();
    stpDwcCnt->matchedCallback = callback;
    stpDwcCnt->matchedParam = param;
    DWCi_SetState(DWC_STATE_MATCHING);

    profileId = DWCi_GetProfileIDFromList(serverIndex);
    if (profileId == 0 || !gpIsBuddy(&stpDwcCnt->gpObj, profileId)) {
        DWC_Printf(DWC_REPORTFLAG_ERROR, "pid %d is not buddy.\n", profileId);
        error = DWC_ERROR_NOT_FRIEND_SERVER;
    } else {
        gpGetBuddyIndex(&stpDwcCnt->gpObj, profileId, &buddyIndex);
        gpGetBuddyStatus(&stpDwcCnt->gpObj, buddyIndex, &status);

        if (status.status != DWC_STATUS_MATCH_SC_SV) {
            DWC_Printf(DWC_REPORTFLAG_ERROR, "pid %d is not game server.\n", profileId);
            error = DWC_ERROR_NOT_FRIEND_SERVER;
        } else {
            number[0] = '0';
            if (DWCi_IsLockedBuddyStatus(&status)) {
                DWC_Printf(DWC_REPORTFLAG_ERROR, "pid %d is locked.\n", profileId);
                error = 24;
            } else {
                u8 maxNum;
                u8 num;

                DWC_GetCommonValueString(DWC_GP_SSTR_KEY_MATCH_SC_MAX, number, sizeof(number), status.statusString, '/');
                maxNum = strtoul(number, NULL, 10);
                DWC_GetCommonValueString(DWC_GP_SSTR_KEY_MATCH_SC_NUM, number, sizeof(number), status.statusString, '/');
                num = strtoul(number, NULL, 10);
                if (num == maxNum) {
                    DWC_Printf(DWC_REPORTFLAG_ERROR, "pid %d is fully occupied.\n", profileId);
                    error = DWC_ERROR_SERVER_FULL;
                } else {
                    stpDwcCnt->matchcnt.qr2MatchType = DWC_MATCH_TYPE_SC_CL;
                    stpDwcCnt->matchcnt.groupReconnect = 0;
                    DWCi_ConnectToGameServerAsync(type, profileId, DWCi_MatchedCallback, NULL, newClientCallback, newClientParam,
                                attemptCallback, userData, attemptParam);
                    return TRUE;
                }
            }
        }
    }

    DWCi_SetError(error, 0);
    stpDwcCnt->matchedCallback(error, FALSE, TRUE, FALSE, 0, stpDwcCnt->matchedParam);
    if (stpDwcCnt != NULL && stpDwcCnt->state == DWC_STATE_MATCHING) {
        DWCi_SetState(DWC_STATE_ONLINE);
        DWCi_GPSetServerStatus(DWC_STATUS_ONLINE);
    }
    return TRUE;
}

// Removed by the linker. Reconstructed from the text at 0x807BE0A8; the name and body are not proven.
BOOL DWC_ConnectToGameServerByGroupID(int type, u32 groupId, DWCMatchedSCCallback callback, void* param,
                                      DWCNewClientCallback newClientCallback, void* newClientParam,
                                      DWCReservationCallback attemptCallback, const u8* userData, void* attemptParam) {
    DWC_Printf(DWC_REPORTFLAG_DEBUG, "!!DWC_ConnectToGameServerByGroupID() was called!!\n");

    if (DWCi_IsError() || stpDwcCnt->state != DWC_STATE_ONLINE) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "But ignored.\n");
        return FALSE;
    }

    DWCi_ClearGT2ConnectionList();
    stpDwcCnt->matchedCallback = callback;
    stpDwcCnt->matchedParam = param;
    DWCi_SetState(DWC_STATE_MATCHING);
    stpDwcCnt->matchcnt.qr2MatchType = DWC_MATCH_TYPE_SC_CL;
    DWCi_ConnectToGameServerByGroupID(type, groupId, DWCi_MatchedCallback, NULL, newClientCallback, newClientParam,
                                      attemptCallback, userData, attemptParam);
    return TRUE;
}

BOOL DWC_SetConnectionClosedCallback(DWCConnectionClosedCallback callback, void* param) {
    if (stpDwcCnt == NULL) {
        return FALSE;
    }

    stpDwcCnt->closedCallback = callback;
    stpDwcCnt->closedParam = param;
    return TRUE;
}

int DWC_CloseAllConnectionsHard(void) {
    BOOL isConnected = FALSE;
    int i;

    DWC_Printf(DWC_REPORTFLAG_DEBUG, "!!DWC_CloseAllConnectionsHard() was called!!\n");

    stpDwcCnt->matchcnt.closeAllRequested = TRUE;
    if (DWC_CancelMatching()) {
        return 1;
    }

    if (stpDwcCnt == NULL || DWCi_IsError() ||
        (stpDwcCnt->state != DWC_STATE_MATCHING && stpDwcCnt->state != DWC_STATE_CONNECTED)) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "But ignored.\n");
        return -1;
    }

    for (i = 0; i < DWC_MAX_CONNECTIONS; i++) {
        if (stGt2ConnectionList[i] != NULL) {
            isConnected = TRUE;
            break;
        }
    }

    if (!isConnected) {
        DWCi_NodeInfoList_GetCount();
        DWC_Printf(DWC_REPORTFLAG_TRANSPORT, "Closed 0 connection.\n");
        DWCi_GPSetServerStatus(DWC_STATUS_ONLINE);
        DWCi_FreeNegotiateList();
        DWCi_SetState(DWC_STATE_ONLINE);
        DWCi_ClearQR2Key();
        DWCi_NodeInfoList_Clear();
        DWCi_SetMatchStatus(DWC_MATCH_STATE_INIT);
        DWCi_CloseMatch();
        return 1;
    }

    stpDwcCnt->ownCloseFlag = TRUE;
    gt2CloseAllConnectionsHard(stpDwcCnt->gt2Socket);

    // consoles without a connection to this one
    while (DWCi_NodeInfoList_GetCount() > 1) {
        for (i = 0; i < DWCi_NodeInfoList_GetCount(); i++) {
            DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForIndex(i);

            if (node->profileID != stpDwcCnt->profileID) {
                DWCi_GT2ClosedProcess(NULL, GT2LocalClose, TRUE, node->aid);
            }
        }
    }

    stpDwcCnt->ownCloseFlag = FALSE;
    DWCi_NodeInfoList_Clear();
    DWCi_SetMatchStatus(DWC_MATCH_STATE_INIT);
    DWCi_CloseMatch();
    if (DWC_GetState() != DWC_STATE_ONLINE) {
        DWCi_FreeNegotiateList();
        DWCi_SetState(DWC_STATE_ONLINE);
        DWCi_ClearQR2Key();
    }
    return 0;
}

int DWC_CloseConnectionHard(u8 aid) {
    if (DWC_IsServerMyself()) {
        return DWCi_CloseConnectionHard(aid);
    }

    return -3;
}

int DWC_GetNumConnectionHost(void) {
    if (stpDwcCnt == NULL || !DWCi_HasConnectionList()) {
        return 0;
    }

    return DWCi_NodeInfoList_GetCount();
}

u8 DWC_GetMyAID(void) {
    DWCNodeInfo* node;

    if (stpDwcCnt == NULL || !DWCi_HasConnectionList()) {
        return INVALID_AID;
    }

    node = DWCi_NodeInfoList_GetNodeInfoForProfileID(stpDwcCnt->profileID);
    if (node == NULL) {
        return INVALID_AID;
    }
    return node->aid;
}

int DWC_GetAIDList(u8** aids) {
    int i;

    if (stpDwcCnt == NULL || !DWCi_HasConnectionList()) {
        return 0;
    }

    memset(stAidList, 0, sizeof(stAidList));
    for (i = 0; i < DWCi_NodeInfoList_GetCount(); i++) {
        stAidList[i] = DWCi_NodeInfoList_GetNodeInfoForIndex(i)->aid;
    }

    *aids = stAidList;
    return DWCi_NodeInfoList_GetCount();
}

// The name is descriptive.
static u32 DWCi_GetAIDBitmapFromList(const u8* aids, int count) {
    u32 bitmap = 0;
    int i;

    for (i = 0; i < count; i++) {
        bitmap |= 1 << aids[i];
    }

    return bitmap;
}

u32 DWC_GetAIDBitmap(void) {
    u8* aids;
    int count;

    if (stpDwcCnt == NULL || !DWCi_HasConnectionList()) {
        return 0;
    }

    count = DWC_GetAIDList(&aids);
    return DWCi_GetAIDBitmapFromList(aids, count);
}

BOOL DWC_IsValidAID(u8 aid) {
    if (stpDwcCnt == NULL) {
        return FALSE;
    }
    if (aid == DWC_GetMyAID()) {
        return FALSE;
    }

    return DWCi_NodeInfoList_GetNodeInfoForAID(aid) != NULL;
}

DWCState DWC_GetState(void) {
    if (stpDwcCnt != NULL) {
        return stpDwcCnt->state;
    }

    return DWC_STATE_INIT;
}

u8 DWC_GetServerAID(void) {
    DWCNodeInfo* node;

    if (stpDwcCnt == NULL || stpDwcCnt->matchcnt.state == DWC_MATCH_STATE_CL_SVDOWN_1 ||
        stpDwcCnt->matchcnt.state == DWC_MATCH_STATE_CL_SVDOWN_2 ||
            stpDwcCnt->matchcnt.state == DWC_MATCH_STATE_CL_SVDOWN_3 ||
        stpDwcCnt->matchcnt.state == DWC_MATCH_STATE_INIT || !stpDwcCnt->matchcnt.matchingComplete ||
            stpDwcCnt->matchcnt.hostState == 0) {
        return INVALID_AID;
    }

    node = DWCi_NodeInfoList_GetNodeInfoForIndex(0);
    if (node == NULL) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "*** DWC_GetServerAID first node is NULL!!! ***\n");
        return INVALID_AID;
    }
    return node->aid;
}

BOOL DWC_IsServerMyself(void) {
    if (stpDwcCnt == NULL) {
        return FALSE;
    }
    if (DWC_GetServerAID() == INVALID_AID) {
        return FALSE;
    }

    return stpDwcCnt->matchcnt.hostState == 2;
}

GT2Result DWCi_GT2Startup(void) {
    u16 port;
    GT2Result result;

    if (stpDwcCnt->gt2Socket != NULL) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "gt2Socket is already made.\n");
        return GT2Success;
    }

    port = DWCi_GetMathRand32(PORT_RANGE) + PORT_BASE;
    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "--- Private port = %d ---\n", port);

    result = gt2CreateSocket(&stpDwcCnt->gt2Socket, gt2AddressToString(0, port, NULL), stpDwcCnt->gt2SendBufSize,
                             stpDwcCnt->gt2RecvBufSize, DWCi_GT2SocketErrorCallback);
    if (DWCi_HandleGT2Error(result)) {
        return result;
    }

    gt2Listen(stpDwcCnt->gt2Socket, DWCi_GT2ConnectAttemptCallback);
    gt2SetUnrecognizedMessageCallback(stpDwcCnt->gt2Socket, DWCi_GT2UnrecognizedMessageCallback);
    return result;
}

GT2Connection DWCi_GetGT2Connection(u8 aid) {
    int i;

    if (stpDwcCnt == NULL) {
        return NULL;
    }

    for (i = 0; i < DWC_MAX_CONNECTIONS; i++) {
        if (stGt2ConnectionList[i] != NULL &&
            ((DWCConnectionInfo*)gt2GetConnectionData(stGt2ConnectionList[i]))->aid == aid) {
            return stGt2ConnectionList[i];
        }
    }

    return NULL;
}

u8 DWCi_GetConnectionAID(GT2Connection connection) {
    DWCConnectionInfo* info = gt2GetConnectionData(connection);

    if (info != NULL) {
        return info->aid;
    }

    return INVALID_AID;
}

int DWCi_GT2GetConnectionListIdx(void) {
    int i;

    for (i = 0; i < DWC_MAX_CONNECTIONS; i++) {
        if (stGt2ConnectionList[i] == NULL) {
            return i;
        }
    }

    return -1;
}

GT2Connection* DWCi_GetGT2ConnectionByIdx(int index) {
    return &stGt2ConnectionList[index];
}

GT2Connection* DWCi_GetGT2ConnectionByProfileID(int profileId, int numHost) {
    int i;

    for (i = 0; i < DWC_MAX_CONNECTIONS; i++) {
        if (stGt2ConnectionList[i] != NULL &&
            ((DWCConnectionInfo*)gt2GetConnectionData(stGt2ConnectionList[i]))->profileID == profileId) {
            return &stGt2ConnectionList[i];
        }
    }

    return NULL;
}

DWCConnectionInfo* DWCi_GetConnectionInfoByIdx(int index) {
    return &stConnectionInfoList[index];
}

BOOL DWCi_IsValidAID(u8 aid) {
    int i;

    for (i = 0; i < DWC_MAX_CONNECTIONS; i++) {
        if (stGt2ConnectionList[i] != NULL &&
            ((DWCConnectionInfo*)gt2GetConnectionData(stGt2ConnectionList[i]))->aid == aid) {
            return TRUE;
        }
    }

    return FALSE;
}

static void DWCi_SetState(DWCState state) {
    const char* names[] = { "DWC_STATE_INIT",   "DWC_STATE_AVAILABLE_CHECK", "DWC_STATE_LOGIN",
                            "DWC_STATE_ONLINE", "DWC_STATE_MATCHING",        "DWC_STATE_CONNECTED" };

    DWC_Printf(DWC_REPORTFLAG_DEBUG, "dwc state changed %s -> %s\n", names[stpDwcCnt->state], names[state]);
    stpDwcCnt->lastState = stpDwcCnt->state;
    stpDwcCnt->state = state;
}

static GPResult DWCi_HandleGPError(GPResult result) {
    int code;
    int error;

    if (result == GP_NO_ERROR) {
        return GP_NO_ERROR;
    }

    DWC_Printf(DWC_REPORTFLAG_ERROR, "Main, GP error %d\n", result);

    switch (result) {
        case GP_MEMORY_ERROR:
            error = DWC_ERROR_FATAL;
            code = DWC_ECODE_TYPE_ALLOC;
            break;
        case GP_PARAMETER_ERROR:
            error = DWC_ERROR_FATAL;
            code = DWC_ECODE_TYPE_PARAM;
            break;
        case GP_NETWORK_ERROR:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_NETWORK;
            break;
        case GP_SERVER_ERROR:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_SERVER;
            break;
    }

    switch (stpDwcCnt->state) {
        case DWC_STATE_AVAILABLE_CHECK:
            code += DWC_ECODE_SEQ_LOGIN + DWC_ECODE_GS_GP;
            DWCi_StopLogin(error, code);
            break;
        case DWC_STATE_LOGIN:
            code += DWC_ECODE_SEQ_LOGIN + DWC_ECODE_GS_GP;
            if (stpDwcCnt->logcnt.state < DWC_LOGIN_STATE_REMOTE_AUTH) {
                DWCi_StopLogin(error, code);
            } else {
                DWC_Printf(DWC_REPORTFLAG_ERROR, "Not handle an error here.\n");
            }
            break;
        case DWC_STATE_MATCHING:
            code += DWC_ECODE_SEQ_MATCH + DWC_ECODE_GS_GP;
            DWCi_StopMatching(error, code);
            break;
        default:
            code += DWC_ECODE_SEQ_ETC + DWC_ECODE_GS_GP;
            break;
    }

    DWCi_StopFriendProcess(error, code);
    return result;
}

static GT2Result DWCi_HandleGT2Error(GT2Result result) {
    int error;
    int code;

    if (result == GT2Success) {
        return GT2Success;
    }

    DWC_Printf(DWC_REPORTFLAG_ERROR, "Main, GT2 error %d\n", result);

    switch (result) {
        case GT2OutOfMemory:
            error = DWC_ERROR_FATAL;
            code = DWC_ECODE_TYPE_ALLOC;
            break;
        case GT2Rejected:
        case GT2DuplicateAddress:
            error = DWC_ERROR_NONE;
            code = 0;
            result = GT2Success;
            break;
        case GT2NetworkError:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_NETWORK;
            break;
        case GT2AddressError:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_DNS;
            break;
        case GT2TimedOut:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_TIMEOUT;
            break;
        case GT2NegotiationError:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_PEER;
            break;
    }

    if (error != DWC_ERROR_NONE) {
        DWCi_StopLogin(error, code + DWC_ECODE_SEQ_LOGIN + DWC_ECODE_GS_GT2);
    }
    return result;
}

int DWCi_CloseConnectionHard(u8 aid) {
    GT2Connection connection;

    DWC_Printf(DWC_REPORTFLAG_DEBUG, "!!DWCi_CloseConnectionHard() was called!! aid = %d.\n", aid);

    if (stpDwcCnt == NULL || DWCi_IsError() ||
        (stpDwcCnt->state != DWC_STATE_MATCHING && stpDwcCnt->state != DWC_STATE_CONNECTED)) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "But ignored.\n");
        return -1;
    }

    connection = DWCi_GetGT2Connection(aid);
    if (connection == NULL) {
        DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForAID(aid);

        if (node == NULL) {
            DWC_Printf(DWC_REPORTFLAG_DEBUG, "No connection!\n");
            return -2;
        }
        DWCi_GT2ClosedProcess(NULL, GT2LocalClose, TRUE, node->aid);
        return 0;
    }

    gt2CloseConnectionHard(connection);
    return 0;
}

// Removed by the linker. Reconstructed from the text at 0x807BE298; the name and body are not proven.
int DWCi_CloseConnectionHardBitmap(u32 bitmap) {
    u8 i;

    DWC_Printf(DWC_REPORTFLAG_DEBUG, "!!DWCi_CloseConnectionHardBitmap() was called!! AID bitmap = 0x%x\n", bitmap);

    if (stpDwcCnt == NULL || DWCi_IsError() ||
        (stpDwcCnt->state != DWC_STATE_MATCHING && stpDwcCnt->state != DWC_STATE_CONNECTED)) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "But ignored.\n");
        return -1;
    }

    for (i = 0; i < DWC_MAX_CONNECTIONS; i++) {
        if (bitmap & (1 << i)) {
            DWCi_CloseConnectionHard(i);
        }
    }
    return 0;
}

// TRUE if the consoles have their ids
static BOOL DWCi_HasConnectionList(void) {
    return stpDwcCnt->matchcnt.qr2MatchType == DWC_MATCH_TYPE_SC_SV || stpDwcCnt->matchcnt.matchingComplete;
}

static void DWCi_LoginCallback(int error, int profileId, void* param) {
    if (error == DWC_ERROR_NONE) {
        stpDwcCnt->profileID = profileId;
        DWCi_SetState(DWC_STATE_ONLINE);
        DWCi_InitGPProcessCount();
    } else {
        DWCi_SetState(DWC_STATE_INIT);
    }

    if (stpDwcCnt->loginCallback != NULL) {
        stpDwcCnt->loginCallback(error, profileId, stpDwcCnt->loginParam);
    }
}

static void DWCi_UpdateServersCallback(int error, BOOL changed, void* param) {
    stpDwcCnt->updateServersCallback(error, changed, stpDwcCnt->updateServersParam);
}

static void DWCi_MatchedCallback(int error, BOOL cancel, BOOL self, BOOL isServer, int index, void* param) {
    int i;

    if (error == DWC_ERROR_NONE && cancel) {
        if (stpDwcCnt->matchcnt.state == DWC_MATCH_STATE_INIT) {
            DWCi_SetState(DWC_STATE_ONLINE);
            DWCi_ClearQR2Key();
        }
    } else if (error == DWC_ERROR_NONE) {
        DWCi_SetState(DWC_STATE_CONNECTED);
    }

    if (error == DWC_ERROR_NONE) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "[**node info]\n");
        for (i = 0; i < stpDwcCnt->matchcnt.nodeList.count; i++) {
            DWCi_PrintNodeInfo(stpDwcCnt, i);
        }

        DWC_Printf(DWC_REPORTFLAG_DEBUG, "[**user data]\n");
        for (i = 0; i < stpDwcCnt->matchcnt.nodeList.count; i++) {
            DWCi_PrintReservationData(stpDwcCnt, i);
        }
    }

    if (!stpDwcCnt->matchcnt.closeAllRequested) {
        stpDwcCnt->matchedCallback(error, cancel, self, isServer, index, stpDwcCnt->matchedParam);
    }

    if (error != DWC_ERROR_NONE && stpDwcCnt != NULL &&
        (stpDwcCnt->state == DWC_STATE_MATCHING || stpDwcCnt->state == DWC_STATE_CONNECTED)) {
        DWCi_SetState(DWC_STATE_ONLINE);
    }
}

static void DWCi_GPErrorCallback(GPConnection* connection, GPErrorArg* arg, void* param) {
    const char* codeText;
    const char* resultText;

    if (arg->errorCode == GP_ADDBUDDY_ALREADY_BUDDY || arg->errorCode == GP_BM_NOT_BUDDY ||
        arg->errorCode == GP_DELBUDDY_NOT_BUDDY) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "Ignore GP ALLREADY_BUDDY or NOT_BUDDY %d.\n", arg->errorCode);
        return;
    }

    switch (arg->result) {
        case GP_NO_ERROR:
            resultText = "GP_NO_ERROR";
            break;
        case GP_MEMORY_ERROR:
            resultText = "GP_MEMORY_ERROR";
            break;
        case GP_PARAMETER_ERROR:
            resultText = "GP_PARAMETER_ERROR";
            break;
        case GP_NETWORK_ERROR:
            resultText = "GP_NETWORK_ERROR";
            break;
        case GP_SERVER_ERROR:
            resultText = "GP_SERVER_ERROR";
            break;
        default:
            resultText = "Unknown result!\n";
            break;
    }

    switch (arg->errorCode) {
        case GP_GENERAL:
            codeText = "GP_GENERAL";
            break;
        case GP_PARSE:
            codeText = "GP_PARSE";
            break;
        case GP_NOT_LOGGED_IN:
            codeText = "GP_NOT_LOGGED_IN";
            break;
        case GP_BAD_SESSKEY:
            codeText = "GP_BAD_SESSKEY";
            break;
        case GP_DATABASE:
            codeText = "GP_DATABASE";
            break;
        case GP_NETWORK:
            codeText = "GP_NETWORK";
            break;
        case GP_FORCED_DISCONNECT:
            codeText = "GP_FORCED_DISCONNECT";
            break;
        case GP_CONNECTION_CLOSED:
            codeText = "GP_CONNECTION_CLOSED";
            break;
        case GP_LOGIN:
            codeText = "GP_LOGIN";
            break;
        case GP_LOGIN_TIMEOUT:
            codeText = "GP_LOGIN_TIMEOUT";
            break;
        case GP_LOGIN_BAD_NICK:
            codeText = "GP_LOGIN_BAD_NICK";
            break;
        case GP_LOGIN_BAD_EMAIL:
            codeText = "GP_LOGIN_BAD_EMAIL";
            break;
        case GP_LOGIN_BAD_PASSWORD:
            codeText = "GP_LOGIN_BAD_PASSWORD";
            break;
        case GP_LOGIN_BAD_PROFILE:
            codeText = "GP_LOGIN_BAD_PROFILE";
            break;
        case GP_LOGIN_PROFILE_DELETED:
            codeText = "GP_LOGIN_PROFILE_DELETED";
            break;
        case GP_LOGIN_CONNECTION_FAILED:
            codeText = "GP_LOGIN_CONNECTION_FAILED";
            break;
        case GP_LOGIN_SERVER_AUTH_FAILED:
            codeText = "GP_LOGIN_SERVER_AUTH_FAILED";
            break;
        case GP_NEWUSER:
            codeText = "GP_NEWUSER";
            break;
        case GP_NEWUSER_BAD_NICK:
            codeText = "GP_NEWUSER_BAD_NICK";
            break;
        case GP_NEWUSER_BAD_PASSWORD:
            codeText = "GP_NEWUSER_BAD_PASSWORD";
            break;
        case GP_UPDATEUI:
            codeText = "GP_UPDATEUI";
            break;
        case GP_UPDATEUI_BAD_EMAIL:
            codeText = "GP_UPDATEUI_BAD_EMAIL";
            break;
        case GP_NEWPROFILE:
            codeText = "GP_NEWPROFILE";
            break;
        case GP_NEWPROFILE_BAD_NICK:
            codeText = "GP_NEWPROFILE_BAD_NICK";
            break;
        case GP_NEWPROFILE_BAD_OLD_NICK:
            codeText = "GP_NEWPROFILE_BAD_OLD_NICK";
            break;
        case GP_UPDATEPRO:
            codeText = "GP_UPDATEPRO";
            break;
        case GP_UPDATEPRO_BAD_NICK:
            codeText = "GP_UPDATEPRO_BAD_NICK";
            break;
        case GP_ADDBUDDY:
            codeText = "GP_ADDBUDDY";
            break;
        case GP_ADDBUDDY_BAD_FROM:
            codeText = "GP_ADDBUDDY_BAD_FROM";
            break;
        case GP_ADDBUDDY_BAD_NEW:
            codeText = "GP_ADDBUDDY_BAD_NEW";
            break;
        case GP_ADDBUDDY_ALREADY_BUDDY:
            codeText = "GP_ADDBUDDY_ALREADY_BUDDY";
            break;
        case GP_AUTHADD:
            codeText = "GP_AUTHADD";
            break;
        case GP_AUTHADD_BAD_FROM:
            codeText = "GP_AUTHADD_BAD_FROM";
            break;
        case GP_AUTHADD_BAD_SIG:
            codeText = "GP_AUTHADD_BAD_SIG";
            break;
        case GP_STATUS:
            codeText = "GP_STATUS";
            break;
        case GP_BM:
            codeText = "GP_BM";
            break;
        case GP_BM_NOT_BUDDY:
            codeText = "GP_BM_NOT_BUDDY";
            break;
        case GP_GETPROFILE:
            codeText = "GP_GETPROFILE";
            break;
        case GP_GETPROFILE_BAD_PROFILE:
            codeText = "GP_GETPROFILE_BAD_PROFILE";
            break;
        case GP_DELBUDDY:
            codeText = "GP_DELBUDDY";
            break;
        case GP_DELBUDDY_NOT_BUDDY:
            codeText = "GP_DELBUDDY_NOT_BUDDY";
            break;
        case GP_DELPROFILE:
            codeText = "GP_DELPROFILE";
            break;
        case GP_DELPROFILE_LAST_PROFILE:
            codeText = "GP_DELPROFILE_LAST_PROFILE";
            break;
        case GP_SEARCH:
            codeText = "GP_SEARCH";
            break;
        case GP_SEARCH_CONNECTION_FAILED:
            codeText = "GP_SEARCH_CONNECTION_FAILED";
            break;
        default:
            codeText = "Unknown error code!\n";
            break;
    }

    if (arg->fatal) {
        DWC_Printf(DWC_REPORTFLAG_ERROR, "FATAL ERROR\n");
    } else {
        DWC_Printf(DWC_REPORTFLAG_ERROR, "ERROR\n");
    }
    DWC_Printf(DWC_REPORTFLAG_ERROR, "RESULT: %s (%d)\n", resultText, arg->result);
    DWC_Printf(DWC_REPORTFLAG_ERROR, "ERROR CODE: %s (0x%X)\n", codeText, arg->errorCode);
    DWC_Printf(DWC_REPORTFLAG_ERROR, "ERROR STRING: %s\n", arg->errorString);
    DWCi_HandleGPError(GP_NETWORK_ERROR);
}

static void DWCi_GPRecvBuddyMessageCallback(GPConnection* connection, GPRecvBuddyMessageArg* arg, void* param) {
    char version[12] = { 0 };
    char* message = arg->message;
    const char* versionEnd;
    u32 length;

    if (strncmp(message, DWC_GP_COMMAND_STRING, strlen(DWC_GP_COMMAND_STRING)) != 0) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "Received undefined buddy message. '%s'\n", message);
        return;
    }

    message += strlen(DWC_GP_COMMAND_STRING);
    versionEnd = strchr(message, 'v');
    length = versionEnd != NULL ? versionEnd - message : 0;
    if (versionEnd != NULL && length <= 10) {
        strncpy(version, message, length);
    }
    if (versionEnd == NULL || length > 10 || strtoul(version, NULL, 10) != DWC_MATCHING_VERSION) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "Received different version buddy message command. '%s'\n", message);
        return;
    }

    message += length + 1;
    if (strncmp(message, DWC_GP_COMMAND_MATCH_STRING, strlen(DWC_GP_COMMAND_MATCH_STRING)) == 0) {
        if (stpDwcCnt->state == DWC_STATE_MATCHING ||
            (stpDwcCnt->state == DWC_STATE_CONNECTED &&
             (stpDwcCnt->matchcnt.matchType == DWC_MATCH_TYPE_SC_SV ||
              stpDwcCnt->matchcnt.matchType == DWC_MATCH_TYPE_SC_CL))) {
            message += strlen(DWC_GP_COMMAND_MATCH_STRING);
            DWCi_MatchGPRecvBuddyMsgCallback(connection, arg->profile, message);
        } else {
            DWC_Printf(DWC_REPORTFLAG_DEBUG, "Ignore delayed GP matching command.\n");
        }
    }
}

void DWCi_GT2ReceivedCallback(GT2Connection connection, GT2Byte* message, int size, GT2Bool reliable) {
    DWCi_RecvCallback(connection, message, size, reliable);
}


void DWCi_GT2ClosedProcess(GT2Connection connection, GT2CloseReason reason, BOOL pseud, u8 pseudAID) {
    u8 aid;
    int profileId = 0;
    int code;
    int i;
    BOOL isServer = FALSE;
    BOOL isValid;
    DWCConnectionInfo* info;
    int error;

    if (DWCi_IsShutdownMatch()) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "Called DWC_ShutdownFriendsMatch() with unexpected status.\n");
        return;
    }

    switch (reason) {
        case GT2LocalClose:
        case GT2RemoteClose:
            error = DWC_ERROR_NONE;
            code = 0;
            break;
        case GT2CommunicationError:
        case GT2SocketError:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_GS_GT2 + DWC_ECODE_TYPE_CLOSE;
            break;
        case GT2NotEnoughMemory:
            error = DWC_ERROR_FATAL;
            code = DWC_ECODE_GS_GT2 + DWC_ECODE_TYPE_CLOSE + DWC_ECODE_TYPE_ALLOC;
            break;
    }

    DWC_Printf(DWC_REPORTFLAG_DEBUG, "Connection was closed (reason %d) pseud(%d).\n", reason, pseud);

    if (error == DWC_ERROR_NONE) {
        if (!pseud) {
            info = gt2GetConnectionData(connection);
            if (info == NULL) {
                return;
            }
            aid = info->aid;
        } else {
            aid = pseudAID;
        }

        isValid = DWCi_NodeInfoList_GetNodeInfoForAID(aid) != NULL;
        if (!pseud) {
            DWCi_ClearTransConnection(aid);
        }
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "aid = %d (validity %d).\n", aid, isValid);

        if (DWCi_NodeInfoList_GetServerNodeInfo() != NULL && aid == DWCi_NodeInfoList_GetServerNodeInfo()->aid) {
            isServer = TRUE;
            DWC_Printf(DWC_REPORTFLAG_DEBUG, "**** SC server was dead....****\n");
        }

        profileId = DWCi_DeleteNodeAID(aid);
        stpDwcCnt->matchcnt.suspendAIDBitmap &= ~(1 << aid);
        if (stpDwcCnt->matchcnt.suspendRequestPending != 0 && isServer && !DWCi_IsBackupMine()) {
            stpDwcCnt->matchcnt.restartSuspendRequest = 1;
        }

        if (profileId == 0) {
            profileId = pseud ? 0 : info->profileID;
            DWC_Printf(DWC_REPORTFLAG_DEBUG, "**** pid(%u) is not in node info.****\n", profileId);
        }

        if (!pseud) {
            stGt2ConnectionList[info->index] = NULL;
        }
    }

    if (stpDwcCnt->matchcnt.acceptNewClients == TRUE && DWC_IsServerMyself()) {
        stpDwcCnt->matchcnt.acceptNewClients = TRUE;
    } else if (stpDwcCnt->matchcnt.qr2MatchType == DWC_MATCH_TYPE_SC_CL ||
               stpDwcCnt->matchcnt.qr2MatchType == DWC_MATCH_TYPE_SC_SV) {
        stpDwcCnt->matchcnt.acceptNewClients = FALSE;
    } else if (DWC_GetNumConnectionHost() == 1) {
        stpDwcCnt->matchcnt.acceptNewClients = TRUE;
    } else {
        stpDwcCnt->matchcnt.acceptNewClients = FALSE;
    }

    if (DWCi_IsBackupMine()) {
        // the server is gone, and this console takes its place
        stpDwcCnt->matchcnt.serverDownBaseBitmap = 0;
        i = 0;
        while (i < DWCi_NodeInfoList_GetCount()) {
            DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForIndex(i);

            if (node->profileID != stpDwcCnt->matchcnt.profileID && DWCi_GetGT2Connection(node->aid) == NULL) {
                if (stpDwcCnt->closedCallback != NULL) {
                    stpDwcCnt->closedCallback(error, reason == GT2LocalClose ? TRUE : FALSE, isServer, node->aid,
                                              DWCi_GetFriendListIndex(node->profileID), stpDwcCnt->closedParam);
                }
                DWCi_DeleteNodeAID(node->aid);
            } else {
                stpDwcCnt->matchcnt.serverDownBaseBitmap |= 1 << DWCi_NodeInfoList_GetNodeInfoForIndex(i)->aid;
                i++;
            }
        }
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "[next server] serverDownBase bitmap = 0x%x\n",
                   stpDwcCnt->matchcnt.serverDownBaseBitmap);
    }

    if (reason != GT2LocalClose && DWC_IsServerMyself() == TRUE) {
        stpDwcCnt->matchcnt.lastServerPollTick = 0;
        if (DWCi_IsFullMesh() && stpDwcCnt->matchcnt.state == DWC_MATCH_STATE_SV_WAIT_CL_LINK &&
            stpDwcCnt->matchcnt.cmdCnt.command == DWC_MATCH_COMMAND_LINK_CLS_REQ) {
            stpDwcCnt->matchcnt.cmdCnt.sendTime = 0;
        }
    }

    if (!stpDwcCnt->ownCloseFlag && stpDwcCnt->state == DWC_STATE_CONNECTED && !isValid) {
        if (stpDwcCnt->matchcnt.matchType == DWC_MATCH_TYPE_SC_SV && error == DWC_ERROR_NONE) {
            DWCi_GPSetServerStatus(DWC_GP_STATUS_NO_CHANGE);
            DWCi_ProcessMatchSCClosing(profileId);
        }
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "Closing process by matching SC.\n");
        return;
    }

    if (DWCi_ProcessMatchClosing(error, code, profileId)) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "Closing process by matching.\n");
        return;
    }

    if (error != DWC_ERROR_NONE) {
        DWCi_SetError(error, code + DWC_ECODE_SEQ_MATCH);
        return;
    }

    if (stpDwcCnt->matchcnt.matchType == DWC_MATCH_TYPE_SC_SV) {
        if (!stpDwcCnt->ownCloseFlag) {
            DWCi_GPSetServerStatus(DWC_GP_STATUS_NO_CHANGE);
        } else if (DWCi_NodeInfoList_GetCount() == 1) {
            DWCi_GPSetServerStatus(DWC_STATUS_ONLINE);
        }
    } else if (DWCi_NodeInfoList_GetCount() == 1) {
        DWCi_GPSetServerStatus(DWC_STATUS_ONLINE);
    }

    DWC_Printf(DWC_REPORTFLAG_DEBUG, "[**node info]\n");
    for (i = 0; i < stpDwcCnt->matchcnt.nodeList.count; i++) {
        DWCi_PrintNodeInfo(stpDwcCnt, i);
    }

    DWC_Printf(DWC_REPORTFLAG_DEBUG, "[**user data]\n");
    for (i = 0; i < stpDwcCnt->matchcnt.nodeList.count; i++) {
        DWCi_PrintReservationData(stpDwcCnt, i);
    }
    if (stpDwcCnt->matchcnt.hostState == 2) {
        qr2_send_statechanged(stpDwcCnt->matchcnt.qr2Obj);
    }

    if (stpDwcCnt->closedCallback != NULL && isValid) {
        stpDwcCnt->closedCallback(error, reason == GT2LocalClose ? TRUE : FALSE, isServer, aid,
                                  DWCi_GetFriendListIndex(profileId),
                                  stpDwcCnt->closedParam);
    }

    if (!stpDwcCnt->ownCloseFlag && stpDwcCnt->matchcnt.matchType == DWC_MATCH_TYPE_SC_SV) {
        return;
    }

    if (DWCi_StopMeshMaking() == 1) {
        DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAITING);
    }

    if (DWCi_NodeInfoList_GetCount() == 1) {
        if (stpDwcCnt->ownCloseFlag) {
            DWCi_FreeNegotiateList();
            DWCi_SetState(DWC_STATE_ONLINE);
            DWCi_ClearQR2Key();
            stpDwcCnt->matchcnt.hostState = 0;
        } else {
            DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_SVDOWN_3);
        }
    } else if (stpDwcCnt->matchcnt.matchType == DWC_MATCH_TYPE_SC_CL && isServer && DWCi_NodeInfoList_GetCount() >= 1) {
        if (DWCi_NodeInfoList_GetCount() == 1 && DWCi_IsServerChangeEnabled()) {
            DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_SVDOWN_3);
        } else {
            DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_SVDOWN_1);
        }
    }
}

// Returns the profile id, or 0 if the console is not in the match.
static int DWCi_DeleteNodeAID(u8 aid) {
    DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForAID(aid);
    int profileId;

    if (node == NULL) {
        return 0;
    }

    profileId = node->profileID;
    DWCi_NodeInfoList_RemoveAID(aid);
    return profileId;
}

static void DWCi_GT2ClosedCallback(GT2Connection connection, GT2CloseReason reason) {
    DWCi_GT2ClosedProcess(connection, reason, FALSE, INVALID_AID);
}

static void DWCi_GT2PingCallback(GT2Connection connection, int latency) {
    DWC_Printf(DWC_REPORTFLAG_TRANSPORT, "Ping: %dms\n", latency);
    DWCi_PingCallback(connection, latency);
}

static void DWCi_GT2SocketErrorCallback(GT2Socket socket) {
    stLastSocketError = GOAGetLastError(gt2GetSocketSOCKET(socket));
    DWC_Printf(DWC_REPORTFLAG_ERROR, "Socket fatal error! (%d)\n", stLastSocketError);
    DWCi_SetError(DWC_ERROR_FATAL, DWC_ECODE_SEQ_ETC + DWC_ECODE_GS_GT2 + DWC_ECODE_TYPE_SO_SOCKET);
    stpDwcCnt->gt2Socket = NULL;
}

u8 DWCi_GetServerOrSubServerAID(void) {
    u8 aid = DWC_GetServerAID();

    if (aid == INVALID_AID) {
        DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForIndex(0);

        if (node != NULL) {
            aid = node->aid;
        }
    }

    return aid;
}

static inline void DWCi_PrintNodeInfo(DWCControl* control, int index) {
    DWC_Printf(DWC_REPORTFLAG_DEBUG, "[%02d] aid = %d, pid = %u, qr2 pub adr=%s\n", index,
               control->matchcnt.nodeList.nodes[index].aid, control->matchcnt.nodeList.nodes[index].profileID,
               gt2AddressToString(control->matchcnt.nodeList.nodes[index].publicIP,
                                  control->matchcnt.nodeList.nodes[index].publicPort, NULL));
}

static inline void DWCi_PrintReservationData(DWCControl* control, int index) {
    const u8* data = control->matchcnt.nodeList.nodes[index].reservationData;

    DWC_Printf(DWC_REPORTFLAG_DEBUG, "[%02d] aid = %d  buf[ 0=%d 1=%d 2=%d 3=%d ]\n", index,
               control->matchcnt.nodeList.nodes[index].aid, data[0], data[1], data[2], data[3]);
}
