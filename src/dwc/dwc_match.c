// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "dwc/dwc_match.h"

#include "dwc/dwc_base64.h"
#include "dwc/dwc_common.h"
#include "dwc/dwc_error.h"
#include "dwc/dwc_friend.h"
#include "dwc/dwc_gamespy.h"
#include "dwc/dwc_login.h"
#include "dwc/dwc_main.h"
#include "dwc/dwc_memfunc.h"
#include "dwc/dwc_nonport.h"
#include "dwc/dwc_report.h"
#include "dwc/dwc_transport.h"

#include "gsPlatform.h"
#include "gsPlatformSocket.h"
#include "natneg.h"
#include "qr2regkeys.h"
#include "sb_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SUSPEND_NONE 0xFF

#define FILTER_SIZE 511
#define EVAL_MAX 0x7FFFFF
#define SEARCH_RATIO_AUTO -2
#define SEARCH_RATIO_TOGGLE -1
#define LATENCY_MAX 0xFFFF
#define POLLING_INTERVAL 15000 // ms

enum {
    DWC_MATCH_DNS_ERROR_RETRY_MAX = 1,
    DWC_SB_UPDATE_REQUEST_TIMEOUT = 30000, // ms
    DWC_MATCH_COMMAND_ADD_MESSAGE_MAX = 512,
    NODE_PACKET_WORDS = 6, // description of a console, see DWCi_WriteNodePacket
    DWC_NUM_QR2_MATCH_KEY = 9
};

// Reasons to deny a reservation, besides DWC_MATCH_RESV_DENY_REASON_SV_FULL
enum DenyReason {
    DENY_CLOSED = 17,
    DENY_CONDITION = 18,
    DENY_LOCKED = 19,
    DENY_CLIENT = 20,
    DENY_NOT_IN_LIST = 21,
    DENY_REJECTED = 22,
    DENY_OTHER_HOST = 23,
    DENY_MESH = 24
};

// Key of the application, 0xC bytes
typedef struct DWCGameMatchKeyData {
    /* 0x0 */ u8 keyID; // 0: unused
    /* 0x1 */ u8 isStr;
    /* 0x2 */ u16 pad;
    /* 0x4 */ char* keyStr;
    /* 0x8 */ const void* value;
} DWCGameMatchKeyData;

static const char* DWCi_GetMatchStateName(DWCMatchState state);
static GPResult DWCi_HandleGPError(GPResult result);
static GT2Result DWCi_HandleGT2Error(GT2Result result);

static const int stEvalRate[DWC_SB_UPDATE_MAX_SERVERS] = { 3, 3, 2, 2, 1, 1 };

static int dwcMeshRetryLimit = 5;
static int dwcServerSearchRatio = SEARCH_RATIO_AUTO;

static char* stpAddFilter = NULL;
static BOOL s_sbCallbackLevel = FALSE;
static BOOL s_needSbFree = FALSE;
static BOOL s_nnProcessing = FALSE;
static BOOL s_needNNFree = FALSE;
static DWCGameMatchKeyData stGameMatchKeys[DWC_QR2_GAME_RESERVED_KEYS] = { 0 };
static s64 stStateChangedTick = 0;
extern DWCMatchControl* stpMatchCnt;

// The functions of this file reach the control through an inline function: the game loads the pointer before the
// call in "control->x = function()". Its name is descriptive.
static inline DWCMatchControl* DWCi_GetMatchCnt(void) {
    return stpMatchCnt;
}

// Compared as an int in the game. Its name is descriptive.
static inline int DWCi_GetHostState(void) {
    return DWCi_GetMatchCnt()->hostState;
}

// Profile id of this console. Its name is descriptive.
static inline int DWCi_GetProfileId(void) {
    return DWCi_GetMatchCnt()->profileID;
}

static DWCMatchState DWCi_GetMatchStatus(void) {
    if (DWCi_GetMatchCnt() != NULL) {
        return DWCi_GetMatchCnt()->state;
    }
    return DWC_MATCH_STATE_INIT;
}

static BOOL DWCi_PrependNode(const DWCNodeInfo* node);
static inline DWCNodeInfo* DWCi_GetLocalNode(void) {
    return DWCi_NodeInfoList_GetNodeInfoForProfileID(DWCi_GetMatchCnt()->profileID);
}
static BOOL DWCi_CancelPendingServer(int profileId);
static u8 DWCi_GetNodeAIDFromProfileID(int profileId);
static int DWCi_HandleNNError(int result);

static BOOL DWC_IsValidCancelMatching(void) {
    if (DWCi_IsError()) {
        return FALSE;
    }
    if (stpMatchCnt == NULL || DWC_GetState() != DWC_STATE_MATCHING || DWCi_GetMatchCnt()->cancelState) {
        return FALSE;
    }
    return TRUE;
}

// Removed by the linker. Reconstructed from the texts at 0x807BE9D8 and 0x807BEA04; the name and body are not proven.
// Nothing else changes the switch that lets friends see if the match is locked.
BOOL DWC_RegisterMatchStatus(BOOL isRegistered) {
    DWC_Printf(DWC_REPORTFLAG_DEBUG, "!!DWC_RegisterMatchStatus() was called!!\n");

    if (stpMatchCnt == NULL || DWCi_IsError()) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "But ignored.\n");
        return FALSE;
    }

    DWCi_GetMatchCnt()->matchLockEnabled = isRegistered;
    return TRUE;
}

BOOL DWC_CancelMatching(void) {
    BOOL result;

    if (DWC_IsValidCancelMatching()) {
        DWCi_DoCancelMatch();
        result = TRUE;
    } else {
        if (!DWCi_GetMatchCnt()->closeAllRequested) {
            DWC_Printf(DWC_REPORTFLAG_DEBUG, "Now unable to cancel.\n");
        }
        result = FALSE;
    }

    DWCi_GetMatchCnt()->closeAllRequested = FALSE;
    return result;
}

// TRUE if the server does not accept more consoles.
static BOOL DWCi_IsMatchLocked(void) {
    if (!DWCi_GetMatchCnt()->matchLockEnabled) {
        return FALSE;
    }
    if (DWC_IsServerMyself() &&
        (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_FRIEND ||
         DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_CL ||
         DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_SV) &&
        !DWCi_GetMatchCnt()->acceptNewClients) {
        return TRUE;
    }
    return FALSE;
}

static u8 DWCi_GetNewMatchKey(void) {
    u8 i;

    for (i = 0; i < DWC_QR2_GAME_RESERVED_KEYS; i++) {
        if (stGameMatchKeys[i].keyID == 0) {
            return i + DWC_QR2_GAME_KEY_START;
        }
    }
    return 0;
}

u8 DWC_AddMatchKeyInt(u8 id, const char* name, const int* value) {
    if (name == NULL || value == NULL) {
        return 0;
    }

    if (id >= DWC_QR2_GAME_KEY_START && stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyID != 0) {
        if (stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyStr != NULL &&
            strcmp(stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyStr, name) != 0) {
            return 0;
        }
    } else {
        id = DWCi_GetNewMatchKey();
        if (id == 0) {
            return 0;
        }
    }

    stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyID = id;
    stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].isStr = FALSE;
    stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].pad = 0;
    if (stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyStr != NULL) {
        DWC_Free(DWC_ALLOCTYPE_BASE, stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyStr, 0);
    }
    stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyStr = DWC_Alloc(DWC_ALLOCTYPE_BASE, strlen(name) + 1);
    if (stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyStr == NULL) {
        DWCi_StopMatching(DWC_ERROR_FATAL, DWC_ECODE_SEQ_MATCH + DWC_ECODE_TYPE_ALLOC);
        return 0;
    }
    strcpy(stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyStr, name);
    DWC_Printf(DWC_REPORTFLAG_DEBUG, "DWC_AddMatchKeyInt: key='%s', value=%d\n", name, *value);
    stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].value = value;
    qr2_register_keyA(id, stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyStr);
    return id;
}

u8 DWC_AddMatchKeyString(u8 id, const char* name, const char* value) {
    if (name == NULL || value == NULL) {
        return 0;
    }

    if (id >= DWC_QR2_GAME_KEY_START && stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyID != 0) {
        if (stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyStr != NULL &&
            strcmp(stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyStr, name) != 0) {
            return 0;
        }
    } else {
        id = DWCi_GetNewMatchKey();
        if (id == 0) {
            return 0;
        }
    }

    stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyID = id;
    stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].isStr = TRUE;
    stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].pad = 0;
    if (stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyStr != NULL) {
        DWC_Free(DWC_ALLOCTYPE_BASE, stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyStr, 0);
    }
    stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyStr = DWC_Alloc(DWC_ALLOCTYPE_BASE, strlen(name) + 1);
    if (stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyStr == NULL) {
        DWCi_StopMatching(DWC_ERROR_FATAL, DWC_ECODE_SEQ_MATCH + DWC_ECODE_TYPE_ALLOC);
        return 0;
    }
    strcpy(stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyStr, name);
    DWC_Printf(DWC_REPORTFLAG_DEBUG, "DWC_AddMatchKeyString: key='%s' value='%s'\n", name, value);
    stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].value = value;
    qr2_register_keyA(id, stGameMatchKeys[id - DWC_QR2_GAME_KEY_START].keyStr);
    return id;
}

int DWC_GetMatchIntValue(int index, const char* key, int defaultValue) {
    SBServer server;

    if (stpMatchCnt == NULL || DWCi_IsError()) {
        return defaultValue;
    }

    server = ServerBrowserGetServer(DWCi_GetMatchCnt()->sbObj, index);
    if (server != NULL) {
        return SBServerGetIntValueA(server, key, defaultValue);
    }
    return defaultValue;
}

const char* DWC_GetMatchStringValue(int index, const char* key, const char* defaultValue) {
    SBServer server;

    if (stpMatchCnt == NULL || DWCi_IsError()) {
        return defaultValue;
    }

    server = ServerBrowserGetServer(DWCi_GetMatchCnt()->sbObj, index);
    if (server != NULL) {
        return SBServerGetStringValueA(server, key, defaultValue);
    }
    return defaultValue;
}

u32 DWC_GetLastMatchingType(void) {
    if (stpMatchCnt == NULL) {
        return 0;
    }

    return DWCi_GetMatchCnt()->groupID;
}

// All consoles of the list count as alive now. The name is descriptive.
static void DWCi_ResetNodePacketReceiveTicks(void) {
    int i;

    for (i = 0; i < DWCi_GetMatchCnt()->nodeList.count; i++) {
        DWCi_ResetLastSomeDataRecvTimeByAid(DWCi_NodeInfoList_GetNodeInfoForIndex(i)->aid);
    }
}

BOOL DWC_RequestSuspendMatchAsync(BOOL suspend, DWCSuspendCallback callback, void* param) {
    DWC_Printf(DWC_REPORTFLAG_DEBUG, "!!DWC_RequestSuspendMatchAsync(%s) was called!!\n", suspend ? "TRUE" : "FALSE");
    return DWCi_RequestSuspendMatchAsync(suspend, callback, param);
}

// TRUE if this console waits like the others.
static BOOL DWCi_IsReadyToSuspend(void) {
    if (DWC_IsServerMyself()) {
        if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SV_WAITING ||
            DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SEARCH_OWN) {
            return TRUE;
        }
        return FALSE;
    }
    return TRUE;
}

BOOL DWC_GetSuspendMatch(void) {
    int isSuspended = -1;
    u32 bitmap;

    if (stpMatchCnt == NULL) {
        return FALSE;
    }
    if (DWCi_GetHostState() == DWC_MATCH_ROLE_NONE) {
        return FALSE;
    }
    if (DWC_GetNumConnectionHost() == 0) {
        return FALSE;
    }

    bitmap = DWCi_GetMatchCnt()->suspendAIDBitmap;
    bitmap &= DWC_GetAIDBitmap();
    if (!DWCi_IsReadyToSuspend()) {
        bitmap &= ~(1 << DWC_GetMyAID());
    }

    if ((bitmap ^ DWC_GetAIDBitmap()) == 0) {
        isSuspended = TRUE;
    } else if ((bitmap & DWC_GetAIDBitmap()) == 0) {
        isSuspended = FALSE;
    }

    if (isSuspended != -1) {
        DWCi_GetMatchCnt()->matchingSuspended = isSuspended == TRUE;
    }
    return DWCi_GetMatchCnt()->matchingSuspended;
}

static void DWCi_ClearGameMatchKeys(void) {
    int i;

    for (i = 0; i < DWC_QR2_GAME_RESERVED_KEYS; i++) {
        if (stGameMatchKeys[i].keyStr != NULL) {
            DWC_Free(DWC_ALLOCTYPE_BASE, stGameMatchKeys[i].keyStr, 0);
        }
    }
    memset(stGameMatchKeys, 0, sizeof(stGameMatchKeys));
}

void DWCi_MatchInit(DWCMatchControl* control, GPConnection* connection, GT2Socket* socket,
                 GT2ConnectionCallbacks* callbacks, const char* gameName, const char* secretKey, DWCAccount* list,
                 int listLength) {
    stpMatchCnt = control;
    stStateChangedTick = DWCi_Np_GetTick();
    DWCi_GetMatchCnt()->pGpObj = connection;
    DWCi_GetMatchCnt()->pGt2Socket = socket;
    DWCi_GetMatchCnt()->gt2Callbacks = callbacks;
    DWCi_GetMatchCnt()->qr2Obj = NULL;
    DWCi_GetMatchCnt()->qr2IP = 0;
    DWCi_GetMatchCnt()->qr2Port = 0;
    DWCi_GetMatchCnt()->sbObj = NULL;
    DWCi_SetMatchStatus(DWC_MATCH_STATE_INIT);
    DWCi_GetMatchCnt()->_019 = 0;
    DWCi_GetMatchCnt()->profileID = 0;
    DWCi_GetMatchCnt()->gameName = gameName;
    DWCi_GetMatchCnt()->secretKey = secretKey;
    DWCi_GetMatchCnt()->friendList = list;
    DWCi_GetMatchCnt()->friendListLen = listLength;
    memset(DWCi_GetMatchCnt()->friendIdxList, 0, sizeof(DWCi_GetMatchCnt()->friendIdxList));
    DWCi_GetMatchCnt()->friendIdxListLen = 0;
    DWCi_GetMatchCnt()->matchedCallback = NULL;
    DWCi_GetMatchCnt()->matchedParam = NULL;
    DWCi_GetMatchCnt()->evalCallback = NULL;
    DWCi_GetMatchCnt()->evalParam = NULL;
    DWCi_GetMatchCnt()->serverDownAckBitmap = 0;
    DWCi_GetMatchCnt()->serverDownBaseBitmap = 0;
    DWCi_GetMatchCnt()->groupID = 0;
    DWCi_GetMatchCnt()->groupSearchRetryCount = 0;
    DWCi_GetMatchCnt()->groupReconnect = FALSE;
    DWCi_GetMatchCnt()->qr2MatchType = DWC_MATCH_TYPE_ANYBODY;
    DWCi_GetMatchCnt()->hostState = DWC_MATCH_ROLE_NONE;
    DWCi_GetMatchCnt()->sbUpdateRequestTick = 0;
    DWCi_GetMatchCnt()->serverPollingUID = 0;
    DWCi_GetMatchCnt()->matchLockEnabled = TRUE;
    DWCi_GetMatchCnt()->closeAllRequested = FALSE;
    DWCi_GetMatchCnt()->serverReservationRetryLimit = 0;
    DWC_Printf(DWC_REPORTFLAG_DEBUG, "ServerBrowserLimitUpdate timeout reset.(%s)\n", __FUNCTION__);
    DWCi_GetMatchCnt()->topology = 0;
    memset(&DWCi_GetMatchCnt()->nodeList, 0, sizeof(DWCi_GetMatchCnt()->nodeList));
    memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
    DWCi_ClearGameMatchKeys();
    DWCi_ResetMatchParam(DWC_MATCH_RESET_ALL);
}

int DWCi_QR2Startup(int profileId) {
    int error;
    int retry;

    if (DWCi_GetMatchCnt()->qr2Obj != NULL) {
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "QR2 is already set up.\n");
        return 0;
    }

    for (retry = 0; retry < DWC_MATCH_DNS_ERROR_RETRY_MAX; retry++) {
        error = qr2_init_socketA(&DWCi_GetMatchCnt()->qr2Obj, gt2GetSocketSOCKET(*DWCi_GetMatchCnt()->pGt2Socket),
                                 gt2GetLocalPort(*DWCi_GetMatchCnt()->pGt2Socket), DWCi_GetMatchCnt()->gameName,
                                 DWCi_GetMatchCnt()->secretKey, 1, 1, DWCi_QR2ServerKeyCallback,
                                     DWCi_QR2PlayerKeyCallback, DWCi_QR2TeamKeyCallback,
                                 DWCi_QR2KeyListCallback, DWCi_QR2CountCallback, DWCi_QR2AddErrorCallback, NULL);
        if (error == e_qrnoerror) {
            break;
        }
        qr2_shutdown(DWCi_GetMatchCnt()->qr2Obj);
        DWCi_GetMatchCnt()->qr2Obj = NULL;
        if (error != e_qrdnserror || retry == DWC_MATCH_DNS_ERROR_RETRY_MAX - 1) {
            DWCi_HandleQR2Error(error);
            return error;
        }
    }

    DWCi_GetMatchCnt()->qr2IP = 0;
    DWCi_GetMatchCnt()->qr2Port = 0;
    qr2_register_publicaddress_callback(DWCi_GetMatchCnt()->qr2Obj, DWCi_QR2PublicAddrCallback);
    qr2_register_natneg_callback(DWCi_GetMatchCnt()->qr2Obj, DWCi_QR2NatnegCallback);
    qr2_register_clientmessage_callback(DWCi_GetMatchCnt()->qr2Obj, DWCi_QR2ClientMsgCallback);
    DWCi_RegisterMatchQR2Keys();
    qr2_send_statechanged(DWCi_GetMatchCnt()->qr2Obj);
    return error;
}

static int DWCi_GetDefaultMatchFilter(char* filter, int profileId, u8 maxNodeNum, int matchType, u8 hostState) {
    char hostFilter[FILTER_SIZE];

    if (hostState == 3) {
        snprintf(hostFilter, sizeof(hostFilter), "(%s = %u or %s = %u)", DWC_QR2_HOST_STATE_KEY_STR, 0,
                 DWC_QR2_HOST_STATE_KEY_STR, 2);
    } else {
        snprintf(hostFilter, sizeof(hostFilter), "%s = %u", DWC_QR2_HOST_STATE_KEY_STR, hostState);
    }
    snprintf(filter, FILTER_SIZE,
             "%s = %d and %s != %u and maxplayers = %d and numplayers < %d and %s = %d and %s = %u and %s",
                 DWC_QR2_MATCH_VER_KEY_STR,
             DWC_MATCHING_VERSION, DWC_QR2_PID_KEY_STR, profileId, maxNodeNum, maxNodeNum, DWC_QR2_MATCH_TYPE_KEY_STR,
                 matchType, DWC_QR2_SUSPEND_KEY_STR, 0,
             hostFilter);
    return strlen(filter);
}

static void DWCi_SetHostState(u8 role) {
    DWCi_GetMatchCnt()->hostState = role;
    if (DWCi_GetMatchCnt()->qr2Obj != NULL) {
        qr2_send_statechanged(DWCi_GetMatchCnt()->qr2Obj);
    }
}

// The errors come from the GameSpy SDK that the match type uses.
static int DWCi_HandleMatchCommandError(int error) {
    if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_ANYBODY) {
        return DWCi_HandleSBError((SBError)error);
    }
    return DWCi_HandleGPError((GPResult)error);
}

void DWCi_ConnectToAnybodyAsync(int type, u8 maxNodeNum, const char* filter, DWCMatchedSCCallback callback, void* param,
                 DWCNewClientCallback newClientCallback, void* newClientParam, DWCEvalPlayerCallback evalCallback,
                 void* evalParam, DWCReservationCallback attemptCallback, const u8* userData, void* attemptParam) {
    if (stpAddFilter != NULL) {
        DWC_Free(DWC_ALLOCTYPE_BASE, stpAddFilter, 0);
        stpAddFilter = NULL;
    }

    if (filter != NULL) {
        char searchFilter[FILTER_SIZE];
        u32 size;

        // the longest text that the library adds
        size = FILTER_SIZE - DWCi_GetDefaultMatchFilter(searchFilter, -1, DWC_MAX_CONNECTIONS, DWC_MATCH_TYPE_SC_CL,
                                                        3) -
               strlen(" and ()");
        stpAddFilter = DWC_Alloc(DWC_ALLOCTYPE_BASE, size);
        if (stpAddFilter == NULL) {
            DWCi_StopMatching(DWC_ERROR_FATAL, DWC_ECODE_SEQ_MATCH + DWC_ECODE_TYPE_ALLOC);
            return;
        }
        DWCi_Np_CPUCopyFast(stpAddFilter, filter, size);
        stpAddFilter[size - 1] = '\0';
    }

    DWCi_SetMatchCommonParam(DWC_MATCH_TYPE_ANYBODY, maxNodeNum, callback, param);
    DWCi_GetMatchCnt()->newClientCallback = newClientCallback;
    DWCi_GetMatchCnt()->newClientParam = newClientParam;
    DWCi_GetMatchCnt()->evalCallback = evalCallback;
    DWCi_GetMatchCnt()->evalParam = evalParam;
    DWCi_GetMatchCnt()->topology = type;
    DWCi_GetMatchCnt()->reservationCallback = attemptCallback;
    if (userData != NULL) {
        memcpy(DWCi_GetMatchCnt()->reservationData, userData, sizeof(DWCi_GetMatchCnt()->reservationData));
    } else {
        memset(DWCi_GetMatchCnt()->reservationData, 0, sizeof(DWCi_GetMatchCnt()->reservationData));
    }
    DWCi_GetMatchCnt()->reservationParam = attemptParam;
    DWCi_SetMatchStatus(DWC_MATCH_STATE_SEARCH_OWN);
    if (DWCi_GetMatchCnt()->sbObj == NULL) {
        DWCi_GetMatchCnt()->sbObj =
            ServerBrowserNewA(DWCi_GetMatchCnt()->gameName, DWCi_GetMatchCnt()->gameName, DWCi_GetMatchCnt()->secretKey,
                              0, 20,
                              QVERSION_QR2, SBFalse, DWCi_SBCallback, NULL);
    }
    if (DWCi_GetMatchCnt()->sbObj == NULL) {
        if (DWCi_HandleSBError(sbe_allocerror)) {
            return;
        }
    }

    DWCi_GPSetServerStatus(DWC_STATUS_MATCH_ANYBODY);
    if (DWCi_GetMatchCnt()->qr2Obj == NULL) {
        if (DWCi_QR2Startup(DWCi_GetMatchCnt()->profileID)) {
            return;
        }
    } else {
        qr2_send_statechanged(DWCi_GetMatchCnt()->qr2Obj);
    }
    if (DWCi_HandleSBError(DWCi_SBUpdateAsync(DWCi_GetMatchCnt()->profileID))) {
        return;
    }
}

static u32 DWCi_GenerateGroupID(void) {
    DWCMatchControl* control = DWCi_GetMatchCnt();
    u32 randomId = DWCi_GetMathRand32(10000000);
    int profileId = control->profileID;
    u32 groupId;

    randomId += 100000000;
    groupId = profileId + randomId;
    return groupId;
}

static void DWCi_SetGroupID(u32 groupId) {
    DWC_Printf(DWC_REPORTFLAG_INFO, "Create New Group ID:%u\n", groupId);
    DWCi_GetMatchCnt()->groupID = groupId;
}

// Removed by the linker. Reconstructed from the text of DWC_ConnectToFriendsAsync at 0x807BDFB8 and from the
// list of friends, which nothing else fills; the name and body are not proven.
// Without a list all friends are possible.
void DWCi_ConnectToFriendsAsync(int type, const u8* friendIndices, int friendNum, u8 maxNodeNum,
                                DWCMatchedSCCallback callback, void* param, DWCNewClientCallback newClientCallback,
                                void* newClientParam, DWCEvalPlayerCallback evalCallback, void* evalParam,
                                DWCReservationCallback attemptCallback, const u8* userData, void* attemptParam) {
    int i;

    DWCi_SetMatchCommonParam(DWC_MATCH_TYPE_FRIEND, maxNodeNum, callback, param);
    if (friendIndices == NULL) {
        friendNum = DWCi_GetMatchCnt()->friendListLen;
    }
    for (i = 0; i < friendNum; i++) {
        DWCi_GetMatchCnt()->friendIdxList[i] = friendIndices != NULL ? friendIndices[i] : i;
    }
    DWCi_GetMatchCnt()->friendIdxListLen = friendNum;
    DWCi_GetMatchCnt()->newClientCallback = newClientCallback;
    DWCi_GetMatchCnt()->newClientParam = newClientParam;
    DWCi_GetMatchCnt()->evalCallback = evalCallback;
    DWCi_GetMatchCnt()->evalParam = evalParam;
    DWCi_GetMatchCnt()->topology = type;
    DWCi_GetMatchCnt()->reservationCallback = attemptCallback;
    if (userData != NULL) {
        memcpy(DWCi_GetMatchCnt()->reservationData, userData, sizeof(DWCi_GetMatchCnt()->reservationData));
    } else {
        memset(DWCi_GetMatchCnt()->reservationData, 0, sizeof(DWCi_GetMatchCnt()->reservationData));
    }
    DWCi_GetMatchCnt()->reservationParam = attemptParam;
    DWCi_SetMatchStatus(DWC_MATCH_STATE_SEARCH_OWN);
    if (DWCi_GetMatchCnt()->sbObj == NULL) {
        DWCi_GetMatchCnt()->sbObj =
            ServerBrowserNewA(DWCi_GetMatchCnt()->gameName, DWCi_GetMatchCnt()->gameName, DWCi_GetMatchCnt()->secretKey,
                              0, 20,
                              QVERSION_QR2, SBFalse, DWCi_SBCallback, NULL);
    }
    if (DWCi_GetMatchCnt()->sbObj == NULL) {
        if (DWCi_HandleSBError(sbe_allocerror)) {
            return;
        }
    }

    if (DWCi_HandleGPError(DWCi_GPSetServerStatus(DWC_STATUS_MATCH_FRIEND))) {
        return;
    }
    if (DWCi_GetMatchCnt()->qr2Obj == NULL) {
        if (DWCi_QR2Startup(DWCi_GetMatchCnt()->profileID)) {
            return;
        }
    } else {
        qr2_send_statechanged(DWCi_GetMatchCnt()->qr2Obj);
    }
    if (DWCi_HandleSBError(DWCi_SBUpdateAsync(DWCi_GetMatchCnt()->profileID))) {
        return;
    }
}

void DWCi_SetupGameServer(int type, u8 maxNodeNum, DWCMatchedSCCallback callback, void* param,
                 DWCNewClientCallback newClientCallback, void* newClientParam, DWCReservationCallback attemptCallback,
                 const u8* userData, void* attemptParam) {
    DWCi_SetMatchCommonParam(DWC_MATCH_TYPE_SC_SV, maxNodeNum, callback, param);
    DWCi_GetMatchCnt()->newClientCallback = newClientCallback;
    DWCi_GetMatchCnt()->newClientParam = newClientParam;
    DWCi_GetMatchCnt()->topology = type;
    DWCi_GetMatchCnt()->reservationCallback = attemptCallback;
    if (userData != NULL) {
        memcpy(DWCi_GetMatchCnt()->reservationData, userData, sizeof(DWCi_GetMatchCnt()->reservationData));
    } else {
        memset(DWCi_GetMatchCnt()->reservationData, 0, sizeof(DWCi_GetMatchCnt()->reservationData));
    }
    DWCi_GetMatchCnt()->reservationParam = attemptParam;
    DWCi_SetMatchStatus(DWC_MATCH_STATE_SEARCH_OWN);
    if (DWCi_HandleGPError(DWCi_GPSetServerStatus(DWC_STATUS_MATCH_SC_SV))) {
        return;
    }

    DWCi_SetHostState(DWC_MATCH_ROLE_SERVER);
    DWCi_GetMatchCnt()->acceptNewClients = TRUE;
    if (DWCi_GetMatchCnt()->qr2Obj == NULL && DWCi_QR2Startup(DWCi_GetMatchCnt()->profileID)) {
        return;
    }
    DWCi_SetGroupID(DWCi_GenerateGroupID());
    if (DWCi_GetMatchCnt()->sbObj == NULL) {
        DWCi_GetMatchCnt()->sbObj =
            ServerBrowserNewA(DWCi_GetMatchCnt()->gameName, DWCi_GetMatchCnt()->gameName, DWCi_GetMatchCnt()->secretKey,
                              0, 20,
                              QVERSION_QR2, SBFalse, DWCi_SBCallback, NULL);
    }
    qr2_send_statechanged(DWCi_GetMatchCnt()->qr2Obj);
    if (DWCi_HandleSBError(DWCi_SBUpdateAsync(DWCi_GetMatchCnt()->profileID))) {
        return;
    }
}

static BOOL DWCi_PrependNode(const DWCNodeInfo* node) {
    int i;

    if (DWCi_GetMatchCnt()->nodeList.count == DWC_MAX_CONNECTIONS) {
        return FALSE;
    }

    for (i = DWCi_GetMatchCnt()->nodeList.count; i > 0; i--) {
        DWCi_GetMatchCnt()->nodeList.nodes[i] = DWCi_GetMatchCnt()->nodeList.nodes[i - 1];
    }
    DWCi_GetMatchCnt()->nodeList.nodes[0] = *node;
    DWCi_GetMatchCnt()->nodeList.count++;
    return TRUE;
}

static BOOL DWCi_AppendNode(const DWCNodeInfo* node) {
    if (DWCi_GetMatchCnt()->nodeList.count == DWC_MAX_CONNECTIONS) {
        return FALSE;
    }

    DWCi_GetMatchCnt()->nodeList.nodes[DWCi_GetMatchCnt()->nodeList.count] = *node;
    DWCi_GetMatchCnt()->nodeList.count++;
    return TRUE;
}

void DWCi_ConnectToGameServerAsync(int type, int serverProfileId, DWCMatchedSCCallback callback, void* param,
                 DWCNewClientCallback newClientCallback, void* newClientParam, DWCReservationCallback attemptCallback,
                 const u8* userData, void* attemptParam) {
    DWCNodeInfo newNode;
    DWCNodeInfo ownNode;
    u8 resvRetryNum;

    if (DWCi_GetMatchCnt()->groupReconnect) {
        newNode = DWCi_GetMatchCnt()->serverNode;
        ownNode = *DWCi_GetLocalNode();
        resvRetryNum = DWCi_GetMatchCnt()->scResvRetryCount;
    }

    DWCi_SetMatchCommonParam(DWC_MATCH_TYPE_SC_CL, 0, callback, param);
    DWCi_GetMatchCnt()->topology = type;
    if (!DWCi_GetMatchCnt()->groupReconnect) {
        DWCNodeInfo node;

        memset(&node, 0, sizeof(node));
        memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
        DWCi_GetMatchCnt()->serverNode.aid = INVALID_AID;
        DWCi_GetMatchCnt()->serverNode.profileID = serverProfileId;
    } else {
        DWCi_GetMatchCnt()->serverNode = newNode;
        DWCi_PrependNode(&ownNode);
        DWCi_Np_CPUCopyFast(DWCi_GetMatchCnt()->reservationData, ownNode.reservationData,
                            sizeof(ownNode.reservationData));
        DWCi_GetMatchCnt()->scResvRetryCount = resvRetryNum;
    }

    DWCi_GetMatchCnt()->newClientCallback = newClientCallback;
    DWCi_GetMatchCnt()->newClientParam = newClientParam;
    DWCi_GetMatchCnt()->reservationCallback = attemptCallback;
    if (userData != NULL) {
        memcpy(DWCi_GetMatchCnt()->reservationData, userData, sizeof(DWCi_GetMatchCnt()->reservationData));
    } else {
        memset(DWCi_GetMatchCnt()->reservationData, 0, sizeof(DWCi_GetMatchCnt()->reservationData));
    }
    DWCi_GetMatchCnt()->reservationParam = attemptParam;
    DWCi_GetMatchCnt()->qr2IsReserved = TRUE;
    DWCi_GetMatchCnt()->qr2Reservation = DWCi_GetMatchCnt()->profileID;
    DWCi_SetHostState(DWC_MATCH_ROLE_CLIENT);
    if (!DWCi_GetMatchCnt()->groupReconnect) {
        DWCi_SetMatchStatus(DWC_MATCH_STATE_SEARCH_OWN);
    }

    if (DWCi_GetMatchCnt()->sbObj == NULL) {
        DWCi_GetMatchCnt()->sbObj =
            ServerBrowserNewA(DWCi_GetMatchCnt()->gameName, DWCi_GetMatchCnt()->gameName, DWCi_GetMatchCnt()->secretKey,
                              0, 20,
                              QVERSION_QR2, SBFalse, DWCi_SBCallback, NULL);
    }
    if (DWCi_GetMatchCnt()->sbObj == NULL) {
        if (DWCi_HandleSBError(sbe_allocerror)) {
            return;
        }
    }

    if (DWCi_HandleGPError(DWCi_GPSetServerStatus(DWC_STATUS_MATCH_SC_CL))) {
        return;
    }
    if (DWCi_GetMatchCnt()->qr2Obj == NULL) {
        if (DWCi_QR2Startup(DWCi_GetMatchCnt()->profileID)) {
            return;
        }
    } else {
        qr2_send_statechanged(DWCi_GetMatchCnt()->qr2Obj);
    }

    if (!DWCi_GetMatchCnt()->groupReconnect) {
        if (DWCi_HandleSBError(DWCi_SBUpdateAsync(DWCi_GetMatchCnt()->profileID))) {
            return;
        }
    } else {
        qr2_send_statechanged(DWCi_GetMatchCnt()->qr2Obj);
        DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAIT_RESV);
        if (DWCi_HandleMatchCommandError(DWCi_SendResvCommand(serverProfileId, FALSE))) {
            return;
        }
    }
}

// Removed by the linker. Reconstructed from the text of DWC_ConnectToGameServerByGroupID at 0x807BE0A8, and from
// groupReconnect, which nothing else sets to TRUE; the name and body are not proven.
// The search for the own server comes first, then the one for the server of the group.
void DWCi_ConnectToGameServerByGroupID(int type, u32 groupId, DWCMatchedSCCallback callback, void* param,
                                       DWCNewClientCallback newClientCallback, void* newClientParam,
                                       DWCReservationCallback attemptCallback, const u8* userData, void* attemptParam) {
    DWCi_SetMatchCommonParam(DWC_MATCH_TYPE_SC_CL, 0, callback, param);
    DWCi_GetMatchCnt()->groupReconnect = TRUE;
    DWCi_GetMatchCnt()->groupID = groupId;
    DWCi_GetMatchCnt()->newClientCallback = newClientCallback;
    DWCi_GetMatchCnt()->newClientParam = newClientParam;
    DWCi_GetMatchCnt()->topology = type;
    DWCi_GetMatchCnt()->reservationCallback = attemptCallback;
    if (userData != NULL) {
        memcpy(DWCi_GetMatchCnt()->reservationData, userData, sizeof(DWCi_GetMatchCnt()->reservationData));
    } else {
        memset(DWCi_GetMatchCnt()->reservationData, 0, sizeof(DWCi_GetMatchCnt()->reservationData));
    }
    DWCi_GetMatchCnt()->reservationParam = attemptParam;
    DWCi_SetMatchStatus(DWC_MATCH_STATE_SEARCH_OWN);
    if (DWCi_GetMatchCnt()->sbObj == NULL) {
        DWCi_GetMatchCnt()->sbObj =
            ServerBrowserNewA(DWCi_GetMatchCnt()->gameName, DWCi_GetMatchCnt()->gameName, DWCi_GetMatchCnt()->secretKey,
                              0, 20,
                              QVERSION_QR2, SBFalse, DWCi_SBCallback, NULL);
    }
    if (DWCi_GetMatchCnt()->sbObj == NULL) {
        if (DWCi_HandleSBError(sbe_allocerror)) {
            return;
        }
    }

    if (DWCi_GetMatchCnt()->qr2Obj == NULL) {
        if (DWCi_QR2Startup(DWCi_GetMatchCnt()->profileID)) {
            return;
        }
    } else {
        qr2_send_statechanged(DWCi_GetMatchCnt()->qr2Obj);
    }
    if (DWCi_HandleSBError(DWCi_SBUpdateAsync(DWCi_GetMatchCnt()->profileID))) {
        return;
    }
}

static void DWCi_StopResendingMatchCommand(void) {
    DWCi_GetMatchCnt()->cmdCnt.command = DWC_MATCH_COMMAND_DUMMY;
    DWCi_GetMatchCnt()->cmdCnt.count = 0;
}

// The new server ends the suspend request that the old one did not answer.
static void DWCi_AutoSuspendComplete(void) {
    if (DWCi_GetMatchCnt()->requestedSuspendState == TRUE) {
        DWCi_GetMatchCnt()->suspendAIDBitmap = DWC_GetAIDBitmap();
    } else {
        DWCi_GetMatchCnt()->suspendAIDBitmap = 0;
    }
    DWC_Printf(DWC_REPORTFLAG_INFO, "DWCi_AutoSuspendComplete - suspend is %s.\n",
                DWCi_GetMatchCnt()->requestedSuspendState ? "TRUE" : "FALSE");
    if (DWCi_GetMatchCnt()->suspendCallback != NULL) {
        DWCi_GetMatchCnt()->suspendCallback(0, DWCi_GetMatchCnt()->requestedSuspendState,
                                            DWCi_GetMatchCnt()->suspendParam);
    }
    qr2_send_statechanged(DWCi_GetMatchCnt()->qr2Obj);
    DWCi_GetMatchCnt()->requestedSuspendState = SUSPEND_NONE;
    DWCi_GetMatchCnt()->suspendRequestPending = FALSE;
}

static void DWCi_SendStateChanged(qr2_t qr2) {
    if (qr2 == NULL) {
        return;
    }

    qr2_think(qr2);
    if (qr2->userstatechangerequested) {
        return;
    }

    // Older versions send the change here, depending on the type and the state; this one still reads the type.
    switch (DWCi_GetMatchCnt()->matchType) {
    case DWC_MATCH_TYPE_ANYBODY:
    case DWC_MATCH_TYPE_FRIEND:
    case DWC_MATCH_TYPE_SC_SV:
        break;
    }
}

void DWCi_MatchProcess(BOOL isMatching) {
    if (stpMatchCnt == NULL || DWCi_IsError()) {
        return;
    }

    if (!isMatching) {
        if (DWCi_GetMatchCnt()->qr2Obj != NULL) {
            qr2_think(DWCi_GetMatchCnt()->qr2Obj);
        }
        if (DWCi_GetMatchCnt()->pGt2Socket != NULL) {
            gt2Think(*DWCi_GetMatchCnt()->pGt2Socket);
        }
        return;
    }
    if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_INIT) {
        return;
    }

    switch (DWCi_GetMatchCnt()->state) {
        case DWC_MATCH_STATE_CL_WAIT_RESV:
            if (DWCi_GetMatchCnt()->cmdTimeoutTime != 0 &&
                DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->cmdTimeoutStartTick) > DWCi_GetMatchCnt()->cmdTimeoutTime) {
                DWCi_GetMatchCnt()->cmdTimeoutTime = 0;
                if (DWCi_GetMatchCnt()->groupReconnect) {
                    if (DWCi_GetMatchCnt()->serverReservationRetryLimit != 0) {
                        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "GroupID Timeout: wait server response %d/%d.\n",
                                   DWCi_GetMatchCnt()->scResvRetryCount,
                                    DWCi_GetMatchCnt()->serverReservationRetryLimit);
                    }
                    DWCi_GetMatchCnt()->scResvRetryCount++;
                    if (DWCi_GetMatchCnt()->scResvRetryCount > DWCi_GetMatchCnt()->serverReservationRetryLimit) {
                        DWCi_StopMatching(25, -80432);
                    } else {
                        DWCi_RetryReserving(0);
                    }
                    return;
                }

                if (DWCi_StopMeshMaking() == TRUE) {
                    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Mesh NN resv timed out.\n");
                    DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAITING);
                    break;
                }

                if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_CL) {
                    if (DWCi_GetMatchCnt()->serverReservationRetryLimit != 0) {
                        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Timeout: wait server response %d/%d.\n",
                                   DWCi_GetMatchCnt()->scResvRetryCount,
                                    DWCi_GetMatchCnt()->serverReservationRetryLimit);
                    }
                    DWCi_GetMatchCnt()->scResvRetryCount++;
                    if (DWCi_GetMatchCnt()->scResvRetryCount > DWCi_GetMatchCnt()->serverReservationRetryLimit) {
                        DWCi_StopMatching(25, DWC_ECODE_SEQ_MATCH + DWC_ECODE_TYPE_SC_CL_FAIL);
                        return;
                    }
                    if (DWCi_HandleMatchCommandError(DWCi_SendResvCommand(DWCi_GetMatchCnt()->serverNode.profileID,
                                                                          FALSE))) {
                        return;
                    }
                } else if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_FRIEND) {
                    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "<FRIEND> NN resv(with %u) timed out. Try next server.\n",
                                DWCi_GetMatchCnt()->serverNode.profileID);
                    memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
                    if (!DWCi_RetryReserving(0)) {
                        return;
                    }
                } else {
                    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "NN resv(with %u) timed out. Try next server.\n",
                                DWCi_GetMatchCnt()->serverNode.profileID);
                    memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
                    if (!DWCi_RetryReserving(0)) {
                        return;
                    }
                }
            }

            if (DWCi_GetMatchCnt()->cmdResendFlag &&
                DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->cmdResendTick) >= DWC_MATCH_CMD_RESEND_INTERVAL_MSEC) {
                if (DWCi_HandleMatchCommandError(DWCi_SendResvCommand(DWCi_GetMatchCnt()->serverNode.profileID,
                                                                      FALSE))) {
                    return;
                }
            }
            break;

        case DWC_MATCH_STATE_CL_SEARCH_HOST:
        case DWC_MATCH_STATE_CL_SEARCH_EVAL_HOST:
        case DWC_MATCH_STATE_SEARCH_OWN:
            if (DWCi_GetMatchCnt()->sbUpdateFlag > 0) {
                u32 interval;

                if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_SEARCH_HOST) {
                    if (DWCi_GetMatchCnt()->sbUpdateFlag == 1 || DWCi_GetMatchCnt()->serverSearchCount <= 1) {
                        interval = 4000;
                    } else {
                        interval = 12000;
                    }
                } else if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SEARCH_OWN) {
                    interval = 4000;
                } else {
                    interval = DWCi_GetMatchCnt()->sbUpdateFlag == 1 ? 4000 : 12000;
                }

                if (DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->sbUpdateTick) > interval) {
                    if (DWCi_HandleSBError(DWCi_SBUpdateAsync(DWCi_GetMatchCnt()->reqProfileID))) {
                        return;
                    }
                    DWCi_GetMatchCnt()->sbUpdateFlag = 0;
                }
            }
            break;

        case DWC_MATCH_STATE_CL_GT2:
            if (DWCi_GetMatchCnt()->nnFinishTime != 0) {
                if (DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->nnFinishTime) > DWC_WAIT_GT2_CONNECT_TIMEOUT) {
                    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Timeout: wait gt2Connect().\n");
                    DWCi_GetMatchCnt()->nnFinishTime = 0;
                    if (DWCi_StopMeshMaking() == TRUE) {
                        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Mesh NN resv timed out.\n");
                        DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAITING);
                    } else if (!DWCi_CancelPreConnectedClientProcess(DWCi_GetMatchCnt()->serverNode.profileID)) {
                        memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
                        return;
                    }
                }
            } else if (DWCi_GetMatchCnt()->cmdCnt.command == DWC_MATCH_COMMAND_TELL_ADDR &&
                       DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->cmdCnt.sendTime) > DWC_MATCH_CMD_RTT_TIMEOUT) {
                DWC_Printf(DWC_REPORTFLAG_DEBUG, "RTT Timeout with DWC_MATCH_STATE_CL_GT2.\n");
                if (DWCi_StopMeshMaking() == TRUE) {
                    DWCi_StopResendingMatchCommand();
                    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Stop resending command %d.\n", DWC_MATCH_COMMAND_TELL_ADDR);
                    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Mesh NN resv timed out.\n");
                    DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAITING);
                    break;
                }

                DWCi_GetMatchCnt()->cmdCnt.count++;
                if (DWCi_GetMatchCnt()->cmdCnt.count > 5) {
                    DWCi_StopResendingMatchCommand();
                    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Stop resending command %d.\n", DWC_MATCH_COMMAND_TELL_ADDR);
                    if (!DWCi_CancelPreConnectedClientProcess(DWCi_GetMatchCnt()->serverNode.profileID)) {
                        memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
                        return;
                    }
                } else if (DWCi_HandleMatchCommandError(DWCi_SendMatchCommand(DWC_MATCH_COMMAND_TELL_ADDR,
                                                                              DWCi_GetMatchCnt()->cmdCnt.profileID,
                                                        DWCi_GetMatchCnt()->cmdCnt.ip, DWCi_GetMatchCnt()->cmdCnt.port,
                                                        DWCi_GetMatchCnt()->cmdCnt.data,
                                                        DWCi_GetMatchCnt()->cmdCnt.len))) {
                    return;
                }
            }
            break;

        case DWC_MATCH_STATE_SV_OWN_NN:
            if (DWCi_GetMatchCnt()->cmdCnt.command == DWC_MATCH_COMMAND_RESV_OK &&
                ((DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_ANYBODY &&
                  DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->cmdCnt.sendTime) > DWC_MATCH_RESV_KEEP_TIME_ANYBODY) ||
                 (DWCi_GetMatchCnt()->qr2MatchType != DWC_MATCH_TYPE_ANYBODY &&
                  DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->cmdCnt.sendTime) > DWC_MATCH_RESV_KEEP_TIME_FRIEND))) {
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Reservation timeout. Cancel reservation.\n");
                DWCi_StopResendingMatchCommand();
                if (DWCi_StopMeshMaking() == TRUE) {
                    DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAITING);
                } else if (!DWCi_CancelPendingServer(DWCi_GetMatchCnt()->serverNode.profileID)) {
                    return;
                }
            }
            break;

        case DWC_MATCH_STATE_SV_WAIT_CL_LINK:
            if (DWCi_GetMatchCnt()->cmdCnt.command == DWC_MATCH_COMMAND_LINK_CLS_REQ &&
                DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->cmdCnt.sendTime) > DWC_MATCH_LINK_CLS_TIMEOUT) {
                DWCi_GetMatchCnt()->cmdCnt.count++;
                if (DWCi_GetMatchCnt()->cmdCnt.count > 0) {
                    DWCi_StopResendingMatchCommand();
                    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Wait clients connecting timeout.\n");
                    if (!DWCi_CancelPendingServer(DWCi_GetMatchCnt()->serverNode.profileID)) {
                        return;
                    }
                }
            }
            break;

        case DWC_MATCH_STATE_CL_WAITING:
            if (DWC_GetState() == DWC_STATE_MATCHING && DWCi_GetMatchCnt()->clientLinkPending &&
                DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->clWaitTime) > DWC_MATCH_CL_WAIT_TIMEOUT) {
                DWCNodeInfo* server = &DWCi_GetMatchCnt()->serverNode;

                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "No data from server %d/%d.\n",
                           DWCi_GetMatchCnt()->clWaitTimeoutCount, 5);
                if (DWCi_GetMatchCnt()->clWaitTimeoutCount >= 5) {
                    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Timeout: Connection to server was shut down.\n");
                    if (!DWCi_CancelPreConnectedClientProcess(server->profileID)) {
                        return;
                    }
                } else {
                    if (DWCi_HandleMatchCommandError(DWCi_SendMatchCommand(DWC_MATCH_COMMAND_CL_WAIT_POLL,
                                                                           server->profileID, server->publicIP,
                                                     server->publicPort, NULL, 0))) {
                        return;
                    }
                    DWCi_GetMatchCnt()->clWaitTimeoutCount++;
                    DWCi_GetMatchCnt()->clWaitTime =
                        DWCi_Np_GetTick() - DWCi_Np_MilliSecondsToTicks(DWC_MATCH_CL_WAIT_TIMEOUT - DWC_MATCH_CMD_RTT_TIMEOUT);
                }
            }
            break;

        case DWC_MATCH_STATE_CL_SVDOWN_1: {
            DWCMatchControl* control;

            DWCi_StopMeshMaking();
            control = DWCi_GetMatchCnt();
            control->serverDownAckBitmap = 0;
            control->backupRetryCount = 0;
            control->serverDownNakCount = 0;
            if (!DWCi_IsBackupMine() && DWCi_GetGT2Connection(DWCi_NodeInfoList_GetNodeInfoForIndex(0)->aid) == NULL) {
                DWC_Printf(DWC_REPORTFLAG_INFO,
                           "[shutdown myself] It doesn't have the GT2 connection with next server.\n");
                DWCi_StopMatching(25, -80431);
                return;
            }

            control->serverDownAckBitmap |= 1 << DWCi_GetNodeAIDFromProfileID(control->profileID);
            if (DWCi_IsBackupMine()) {
                if (DWCi_GetMatchCnt()->topology == 1) {
                    DWCi_StopMatching(25, -80431);
                } else {
                    DWC_Printf(DWC_REPORTFLAG_INFO, "Reserve: I am Next Server!!\n");
                    DWCi_SendServerDownQuery();
                    DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_SVDOWN_2);
                    qr2_send_statechanged(DWCi_GetMatchCnt()->qr2Obj);
                    DWCi_GetMatchCnt()->clWaitTimeoutCount = 0;
                    DWCi_GetMatchCnt()->clWaitTime = DWCi_Np_GetTick();
                }
            } else {
                qr2_send_statechanged(DWCi_GetMatchCnt()->qr2Obj);
                DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_SVDOWN_2);
                DWCi_GetMatchCnt()->clWaitTimeoutCount = 0;
                DWCi_GetMatchCnt()->clWaitTime = DWCi_Np_GetTick();
            }
            break;
        }

        case DWC_MATCH_STATE_CL_SVDOWN_2:
            if (DWCi_IsBackupMine()) {
                if (DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->clWaitTime) > 5000) {
                    DWCi_SendServerDownQuery();
                    if (++DWCi_GetMatchCnt()->backupRetryCount > 5) {
                        u32 bitmap =
                            ~(DWCi_GetMatchCnt()->serverDownAckBitmap & DWCi_GetMatchCnt()->serverDownBaseBitmap);
                        int i;

                        for (i = 0; i < DWCi_GetMatchCnt()->nodeList.count; i++) {
                            DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForIndex(i);

                            if (bitmap & (1 << node->aid)) {
                                DWC_Printf(DWC_REPORTFLAG_INFO,
                                           "**** [SV Changing] shutdown no response host(PID:%u aid:%d)\n",
                                            node->profileID, node->aid);
                                DWCi_CloseConnectionHard(node->aid);
                            }
                        }
                        DWCi_GetMatchCnt()->serverDownAckBitmap = DWCi_GetMatchCnt()->serverDownBaseBitmap;
                    }
                }
                if ((DWCi_GetMatchCnt()->serverDownAckBitmap ^ DWCi_GetMatchCnt()->serverDownBaseBitmap) == 0) {
                    DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_SVDOWN_3);
                }
            } else if (DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->clWaitTime) > 60000) {
                DWC_Printf(DWC_REPORTFLAG_INFO, "Backup message timed out.\n");
                DWCi_StopMatching(25, -80431);
            }
            break;

        case DWC_MATCH_STATE_CL_SVDOWN_3:
            if (DWCi_IsBackupMine()) {
                if (DWCi_GetMatchCnt()->topology == 1) {
                    DWCi_StopMatching(25, -80431);
                } else {
                    DWC_Printf(DWC_REPORTFLAG_INFO, "Server Down Detected!!\n");
                    DWCi_SetupGameServer_InterChange(FALSE);
                    DWC_Printf(DWC_REPORTFLAG_INFO, "I am New Server!!\n");
                    DWCi_GetMatchCnt()->lastServerPollTick = 0;
                    DWCi_ResetNodePacketReceiveTicks();
                    if (DWCi_GetMatchCnt()->requestedSuspendState != SUSPEND_NONE) {
                        DWCi_AutoSuspendComplete();
                    }
                    qr2_send_statechanged(DWCi_GetMatchCnt()->qr2Obj);
                }
            } else if (DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->clWaitTime) > 20000) {
                DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAITING);
            }
            break;

        case DWC_MATCH_STATE_CL_SEARCH_GROUPID_HOST:
            if (DWCi_GetMatchCnt()->sbUpdateFlag > 0 &&
                DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->sbUpdateTick) > 8000) {
                if (++DWCi_GetMatchCnt()->groupSearchRetryCount > 15) {
                    DWCi_StopMatching(25, -80432);
                } else {
                    DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "Retry search host by groupID[%d/%d].\n",
                               DWCi_GetMatchCnt()->groupSearchRetryCount, 15);
                    if (DWCi_HandleSBError(DWCi_SBUpdateAsync(0))) {
                        return;
                    }
                    DWCi_GetMatchCnt()->sbUpdateFlag = 0;
                }
            }
            break;
    }

    if ((DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SV_OWN_NN ||
         DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_NN) &&
        DWCi_GetMatchCnt()->nnFailedTime != 0 &&
            DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->nnFailedTime) > DWC_WAIT_NN_RETRY_TIMEOUT) {
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Timeout : wait NN retry.\n");
        DWCi_NNCompletedCallback(nr_deadbeatpartner, 0, NULL, &DWCi_GetMatchCnt()->nnInfo);
    }

    // connect to the other clients
    if (DWCi_GetMatchCnt()->topology == 0 && !DWCi_GetMatchCnt()->meshConnecting &&
        DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_WAITING &&
        DWCi_GetMatchCnt()->newClientNode.profileID == 0 && DWCi_GetMatchCnt()->nodeList.count > 2) {
        int i;

        for (i = 1; i < DWCi_GetMatchCnt()->nodeList.count; i++) {
            DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForIndex(i);

            if (DWCi_GetLocalNode() == node || DWCi_GetGT2Connection(node->aid) != NULL) {
                continue;
            }
            if (node->connectionDeadline == 0) {
                node->connectionDeadline = DWCi_GetNextMeshMakeTryTick();
            }
            if (DWCi_Np_GetTick() > node->connectionDeadline && node->meshRetries <= dwcMeshRetryLimit) {
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "*** TRY mesh create: aid(%d)\n", node->aid);
                node->connectionDeadline = DWCi_GetNextMeshMakeTryTick();
                DWCi_GetMatchCnt()->serverNode = *node;
                DWCi_GetMatchCnt()->meshConnecting = TRUE;
                if (DWCi_HandleMatchCommandError(DWCi_SendResvCommand(node->profileID, FALSE))) {
                    DWCi_GetMatchCnt()->meshConnecting = FALSE;
                    memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
                } else {
                    DWCi_GetMatchCnt()->meshState = DWC_MATCH_STATE_INIT;
                    memset(&DWCi_GetMatchCnt()->meshNode, 0, sizeof(DWCi_GetMatchCnt()->meshNode));
                    DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAIT_RESV);
                }
                break;
            }
        }
    }

    if (DWCi_GetMatchCnt()->sbObj != NULL) {
        s_sbCallbackLevel = 0;
        s_needSbFree = FALSE;
        s_nnProcessing = TRUE;
        ServerBrowserThink(DWCi_GetMatchCnt()->sbObj);
        if (s_needSbFree) {
            ServerBrowserFree(DWCi_GetMatchCnt()->sbObj);
            DWCi_GetMatchCnt()->sbObj = NULL;
        }
        if (DWCi_GetMatchCnt()->sbObj != NULL && ServerBrowserState(DWCi_GetMatchCnt()->sbObj) != sb_disconnected &&
            DWCi_GetMatchCnt()->sbUpdateRequestTick != 0 &&
                DWCi_Np_GetTick() > DWCi_GetMatchCnt()->sbUpdateRequestTick) {
            DWCi_StopMatching(DWC_ERROR_NETWORK, DWC_ECODE_SEQ_MATCH + DWC_ECODE_GS_SB + DWC_ECODE_TYPE_NETWORK);
            DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "ServerBrowserLimitUpdate timeout.\n");
        }
    }

    s_needNNFree = FALSE;
    s_nnProcessing = TRUE;
    DWCi_SendStateChanged(DWCi_GetMatchCnt()->qr2Obj);
    NNThink();
    s_nnProcessing = FALSE;
    if (s_needNNFree == TRUE) {
        s_needNNFree = FALSE;
        NNFreeNegotiateList();
    }

    if (DWCi_GetMatchCnt()->pGt2Socket != NULL) {
        gt2Think(*DWCi_GetMatchCnt()->pGt2Socket);
    }

    if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_WAIT_CLOSE &&
        DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->closedTime) > 3000) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "RTT Timeout with DWCi_MatchProcess.\n");
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Timeout : Wait prior profileID.\n");
        DWCi_GetMatchCnt()->qr2IsReserved = FALSE;
        DWCi_GetMatchCnt()->qr2Reservation = 0;
        DWCi_GetMatchCnt()->closeState = FALSE;
        DWCi_RestartFromCancel(DWC_MATCH_RESET_RESTART);
    }

    DWCi_RequestSuspendMatchProcess();
    DWCi_SendServerPolling(FALSE);
    if (!DWCi_ProcessMatchSynTimeout()) {
        return;
    }
    if (!DWCi_ProcessCancelMatchSynTimeout()) {
        return;
    }
}

GT2Bool DWCi_GT2UnrecognizedMessageCallback(GT2Socket socket, unsigned int ip, unsigned short port, GT2Byte* message, int size) {
    SOCKADDR_IN address;

    if (size == 0 || message == NULL) {
        return GT2False;
    }

    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = ip;
    address.sin_port = htons(port);

    if ((message[0] == 0xFE && message[1] == 0xFD) || message[0] == '\\') {
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "GT2 Unrecognized : Received QR2 data.\n");
        if (DWCi_GetMatchCnt()->qr2Obj != NULL) {
            qr2_parse_queryA(DWCi_GetMatchCnt()->qr2Obj, (char*)message, size, (struct sockaddr*)&address);
        } else {
            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "  ignore qr2 message.\n");
        }
    } else if (memcmp(message, NNMagicData, NATNEG_MAGIC_LEN) == 0) {
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "GT2 Unrecognized : Received NN data.\n");
        NNProcessData((char*)message, size, &address);
    } else if (message[0] == 0xFE && message[1] == 0xFE) {
        DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "GT2 Unrecognized : Not Connected gt2 data.\n");
        return GT2False;
    } else {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "GT2 Unrecognized : Received unrecognized data.\n");
        return GT2False;
    }

    return GT2True;
}

void DWCi_GT2ConnectAttemptCallback(GT2Socket socket, GT2Connection connection, unsigned int ip, unsigned short port, int latency,
                 GT2Byte* message, int size) {
    int profileId = 0;
    int index;
    GT2Connection* connectionSlot;
    DWCConnectionInfo* info;
    char text[24] = { 0 };

    if (stpMatchCnt != NULL && DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_NN) {
        DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "DWCi_GT2ConnectAttemptCallback in DWC_MATCH_STATE_CL_NN\n");
        return;
    }
    if (stpMatchCnt == NULL || DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_CL_GT2 || DWCi_GetMatchCnt()->cancelState) {
        gt2Reject(connection, (GT2Byte*)"Init state", -1);
        DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "gt2Reject was called : Init state\n");
        return;
    }

    // the message does not have to end with a null
    if (message != NULL && size > 0) {
        memcpy(text, message, MIN(size, (int)sizeof(text) - 1));
        profileId = strtoul(text, NULL, 10);
    }
    DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "Got DWCi_GT2ConnectAttemptCallback latency(%d) msg(%s)\n", latency, text);
    DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "remote PID = %d\n", profileId);

    index = DWCi_GT2GetConnectionListIdx();
    if (index == -1) {
        gt2Reject(connection, (GT2Byte*)"Server full", -1);
        DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "gt2Reject was called : Server full\n");
        if (DWCi_StopMeshMaking() == 1) {
            DWCi_StopResendingMatchCommand();
            DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "Mesh stop.\n");
            DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAITING);
        } else {
            DWCi_StopMatching(DWC_ERROR_NETWORK, DWC_ECODE_SEQ_MATCH + DWC_ECODE_GS_GT2 + DWC_ECODE_TYPE_CONN_OVER);
        }
        return;
    }

    if (ip != DWCi_GetMatchCnt()->serverNode.connectionIP ||
        ntohs(port) != DWCi_GetMatchCnt()->serverNode.connectionPort) {
        if (profileId == DWCi_GetMatchCnt()->serverNode.profileID) {
            DWC_Printf(DWC_REPORTFLAG_WARNING, "gt2Connect() came before NN complete.\n");
            DWCi_GetMatchCnt()->serverNode.connectionIP = ip;
            DWCi_GetMatchCnt()->serverNode.connectionPort = ntohs(port);
        } else {
            gt2Reject(connection, (GT2Byte*)"Unknown connect attempt", -1);
            DWC_Printf(DWC_REPORTFLAG_WARNING, "gt2Reject was called : Unknown connect attempt from %s\n",
                        gt2AddressToString(ip, port, NULL));
            return;
        }
    }

    DWCi_GetMatchCnt()->nnFinishTime = 0;
    if (!gt2Accept(connection, DWCi_GetMatchCnt()->gt2Callbacks)) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "Unexpected failure to gt2Accept.\n");
        DWCi_StopMatching(DWC_ERROR_NETWORK, DWC_ECODE_SEQ_MATCH + DWC_ECODE_TYPE_OTHER);
        return;
    }

    DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "Accepted connection from %s (latency %d)\n",
               gt2AddressToString(ip, port, NULL),
                latency);
    DWCi_StopResendingMatchCommand();
    if (!DWCi_GetMatchCnt()->meshConnecting && DWCi_GetMatchCnt()->nodeList.count == 1) {
        DWCi_GetMatchCnt()->baseLatency = MIN(latency >> 1, LATENCY_MAX);
    }

    connectionSlot = DWCi_GetGT2ConnectionByIdx(index);
    info = DWCi_GetConnectionInfoByIdx(index);
    *connectionSlot = connection;
    info->index = index;
    info->aid = DWCi_GetMatchCnt()->serverNode.aid;
    info->profileID = DWCi_GetMatchCnt()->serverNode.profileID;
    DWCi_ResetLastSomeDataRecvTimeByAid(info->aid);
    gt2SetConnectionData(connection, info);
    DWCi_PostProcessConnection(DWC_PP_CONNECTION_CL_GT2_ACCEPT);
}

// Gives up the connection to the console. A client goes further back if it has never been connected.
static BOOL DWCi_CancelPendingServer(int profileId) {
    DWCMatchResetLevel level = DWC_MATCH_RESET_CONTINUE;

    if ((DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_ANYBODY ||
         DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_FRIEND) &&
        !DWCi_GetMatchCnt()->matchingComplete) {
        level = DWC_MATCH_RESET_RESTART;
    }
    return DWCi_CancelPreConnectedServerProcessWithResetLevel(profileId, level);
}

void DWCi_GT2ConnectedCallback(GT2Connection connection, GT2Result result, GT2Byte* message, int size) {
    int index;
    GT2Connection* connectionSlot;
    DWCConnectionInfo* info;
    char text[32] = { 0 };

    // the message does not have to end with a null
    if (message != NULL && size > 0) {
        memcpy(text, message, MIN(size, (int)sizeof(text) - 1));
    }
    DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "DWCi_GT2ConnectedCallback(port=%d,result=%d,msg=[%s])\n",
               gt2GetRemotePort(connection), result, text);
    if (stpMatchCnt == NULL ||
        (DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_CL_GT2 &&
         DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_SV_OWN_GT2)) {
        DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "gt2ConnectedCallback: Already cancel(port=%d,result=%d,msg=[%s]).\n",
                    gt2GetRemotePort(connection), result, text);
        if (stpMatchCnt != NULL && DWCi_GetMatchCnt()->meshState == DWC_MATCH_STATE_SV_OWN_GT2) {
            DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "gt2ConnectedCallback: mesh creating.. go next process.\n");
        } else {
            DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "@@@@@ gt2ConnectedCallback: but ignored.\n");
            return;
        }
    }

    if (result != GT2Success) {
        if (message == NULL) {
            message = (GT2Byte*)"";
        }
        DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "GT2 connect failed %d: %s\n", result, message);
        if (DWCi_StopMeshMaking() == 1) {
            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Mesh NN resv timed out.\n");
            DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAITING);
            return;
        }
        if (DWCi_GetMatchCnt()->meshState == DWC_MATCH_STATE_SV_OWN_GT2) {
            DWCi_GetMatchCnt()->meshState = DWC_MATCH_STATE_INIT;
            memset(&DWCi_GetMatchCnt()->meshNode, 0, sizeof(DWCi_GetMatchCnt()->meshNode));
            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Mesh gt2 failed.\n");
            return;
        }
        if (result == GT2DuplicateAddress) {
            return;
        }
        if (result == GT2TimedOut) {
            DWCi_GetMatchCnt()->gt2ConnectCount++;
            if (DWCi_GetMatchCnt()->gt2ConnectCount > DWC_MATCH_CMD_RETRY_MAX) {
                DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "gt2Connect() retry over.\n");
                DWCi_GetMatchCnt()->gt2ConnectCount = 0;
                DWCi_CancelPendingServer(DWCi_GetMatchCnt()->serverNode.profileID);
            } else {
                char number[24];
                GT2Result connectResult;

                DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "Retry to gt2Connect.\n");
                snprintf(number, sizeof(number), "%u", DWCi_GetMatchCnt()->profileID);
                connectResult =
                    gt2Connect(*DWCi_GetMatchCnt()->pGt2Socket, NULL,
                               gt2AddressToString(DWCi_GetMatchCnt()->serverNode.connectionIP,
                                                  DWCi_GetMatchCnt()->serverNode.connectionPort, NULL),
                               (GT2Byte*)number, -1, DWC_GT2_CONNECT_TIMEOUT, DWCi_GetMatchCnt()->gt2Callbacks,
                                   GT2False);
                if (connectResult == GT2OutOfMemory) {
                    DWCi_HandleGT2Error(connectResult);
                    return;
                } else if (connectResult != GT2Success) {
                    if (!DWCi_CancelPendingServer(DWCi_GetMatchCnt()->serverNode.profileID)) {
                        return;
                    }
                }
            }
        } else {
            if (!DWCi_CancelPendingServer(DWCi_GetMatchCnt()->serverNode.profileID)) {
                return;
            }
        }
    } else {
        DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "GT2 connected.\n");
        index = DWCi_GT2GetConnectionListIdx();
        if (index == -1) {
            DWC_Printf(DWC_REPORTFLAG_WARNING, "Don't continue matching without closing connections!!\n");
            DWCi_StopMatching(DWC_ERROR_NETWORK, DWC_ECODE_SEQ_MATCH + DWC_ECODE_GS_GT2 + DWC_ECODE_TYPE_CONN_OVER);
            return;
        }

        connectionSlot = DWCi_GetGT2ConnectionByIdx(index);
        info = DWCi_GetConnectionInfoByIdx(index);
        *connectionSlot = connection;
        info->index = index;
        if (DWCi_GetMatchCnt()->meshState != DWC_MATCH_STATE_SV_OWN_GT2) {
            info->aid = DWCi_GetMatchCnt()->serverNode.aid;
            info->profileID = DWCi_GetMatchCnt()->serverNode.profileID;
        } else {
            info->aid = DWCi_GetMatchCnt()->meshNode.aid;
            info->profileID = DWCi_GetMatchCnt()->meshNode.profileID;
        }
        DWCi_ResetLastSomeDataRecvTimeByAid(info->aid);
        gt2SetConnectionData(connection, info);

        if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SV_OWN_GT2 ||
            DWCi_GetMatchCnt()->meshState == DWC_MATCH_STATE_SV_OWN_GT2) {
            DWCi_PostProcessConnection(DWC_PP_CONNECTION_SV_CONNECT);
        } else {
            DWCi_PostProcessConnection(DWC_PP_CONNECTION_CL_GT2_CONNECT);
        }
    }
}

void DWCi_MatchGPRecvBuddyMsgCallback(GPConnection* connection, int profileId, char* message) {
    u32 data[DWC_MATCH_COMMAND_ADD_MESSAGE_MAX / sizeof(u32)];
    int size;
    int length;

    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "<GP> RECV-0x%02x <- [--------:-----] [pid=%u]\n", (u8)message[0], profileId);
    length = strlen(message) - 1;
    if (length == 0) {
        size = 0;
    } else {
        size = DWC_Base64Decode(message + 1, length, data, sizeof(data));
        if (size == -1 || size % 4 != 0 || size > (int)sizeof(data)) {
            DWC_Printf(DWC_REPORTFLAG_DEBUG, "Ignore illegal data(%d,%d).\n", length, size);
            return;
        }
        size /= 4;
    }

    DWCi_ProcessRecvMatchCommand(message[0], profileId, 0, 0, data, size);
}

static void DWCi_CloseAllConnectionsByTimeout(void) {
    DWCi_GetMatchCnt()->closeState = TRUE;
    gt2CloseAllConnectionsHard(*DWCi_GetMatchCnt()->pGt2Socket);
    DWCi_GetMatchCnt()->closeState = FALSE;
}

void DWCi_StopMatching(int error, int code) {
    if (stpMatchCnt == NULL || error == DWC_ERROR_NONE) {
        return;
    }

    DWCi_CloseAllConnectionsByTimeout();
    DWCi_SetError(error, code);
    DWCi_GPSetServerStatus(DWC_STATUS_ONLINE);
    DWCi_GetMatchCnt()->matchedCallback(error, FALSE, DWCi_GetMatchCnt()->cbEventPid == 0 ? TRUE : FALSE,
                                        DWCi_GetMatchCnt()->matchType == DWC_MATCH_TYPE_SC_SV,
                               DWCi_GetFriendListIndex(DWCi_GetMatchCnt()->cbEventPid),
                                   DWCi_GetMatchCnt()->matchedParam);
    DWCi_CloseMatch();
}

void DWCi_ClearQR2Key(void) {
    if (DWC_GetState() == DWC_STATE_ONLINE) {
        DWCi_GetMatchCnt()->qr2NumEntry = 0;
        DWCi_GetMatchCnt()->groupID = 0;
        qr2_send_statechanged(DWCi_GetMatchCnt()->qr2Obj);
    } else {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "DWCi_ClearQR2Key ignored.\n");
    }
}

void DWCi_ProcessMatchSynPacket(u8 aid, u16 type, const void* message, int size) {
    // The longest message describes all consoles. What a shorter one does not have reads as 0.
    u32 words[2 + DWC_MAX_CONNECTIONS * NODE_PACKET_WORDS] = { 0 };

    DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "Received SYN %d packet from aid %d.\n", type - 2, aid);
    if (size < (int)sizeof(u32) || size > (int)sizeof(words)) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "Ignore SYN packet with wrong size %d.\n", size);
        return;
    }
    memcpy(words, message, size);
    DWCi_ProcessMatchSynPacketSub_Hybrid(aid, type, words, size / (int)sizeof(u32));
}

// Reads the description of a console in the DWC_SEND_TYPE_MATCH_SYN and DWC_SEND_TYPE_MATCH_ACK messages.
// FALSE if its number is impossible.
static BOOL DWCi_ReadNodePacket(const u32* data, DWCNodeInfo* node) {
    u32 flags = DWCi_LEtoHl(data[0]); // the number, and 1 << 16 for a private address

    memset(node, 0, sizeof(*node));
    if ((flags & 0xFFFF) >= DWC_MAX_CONNECTIONS) {
        return FALSE;
    }
    node->aid = flags & 0xFF;
    node->hasPrivateAddress = (flags >> 16) & 1;
    node->profileID = DWCi_LEtoHl(data[1]);
    node->publicIP = data[2];
    node->privateIP = data[3];
    node->publicPort = DWCi_LEtoHl(data[4]) >> 16;
    node->privatePort = DWCi_LEtoHl(data[4]);
    memcpy(node->reservationData, data + 5, sizeof(node->reservationData));
    return TRUE;
}

// Bitmap of the consoles that must answer the server
static u32 DWCi_GetClientAIDBitmap(BOOL hasNewNode) {
    u32 bitmap = 0;
    int i;
    int num = DWCi_GetMatchCnt()->nodeList.count;

    for (i = 1; i < num; i++) {
        bitmap |= 1 << DWCi_NodeInfoList_GetNodeInfoForIndex(i)->aid;
    }
    if (hasNewNode) {
        bitmap |= 1 << DWCi_GetMatchCnt()->serverNode.aid;
    }
    return bitmap;
}

static void DWCi_SendTypeMatchAck(void) {
    int i;

    if (DWCi_GetHostState() != DWC_MATCH_ROLE_SERVER) {
        DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "[WARN] DWCi_SendTypeMatchAck: I'm not server!!\n");
        return;
    }

    for (i = 1; i < DWCi_GetMatchCnt()->nodeList.count; i++) {
        DWCi_SendMatchSynPacket(DWCi_NodeInfoList_GetNodeInfoForIndex(i)->aid, DWC_SEND_TYPE_MATCH_ACK);
    }
    if (DWCi_GetMatchCnt()->serverNode.profileID != 0) {
        DWCi_SendMatchSynPacket(DWCi_GetMatchCnt()->serverNode.aid, DWC_SEND_TYPE_MATCH_ACK);
    }
    DWCi_SetMatchStatus(DWC_MATCH_STATE_SV_SYN_WAIT);
    DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "Wait max latency %d msec.\n", DWCi_GetMatchCnt()->baseLatency);
}

void DWCi_ProcessMatchSynPacketSub_Hybrid(u8 aid, u16 type, const u32* message, int wordNum) {
    switch (type) {
        case DWC_SEND_TYPE_MATCH_SYN: {
            DWCNodeInfo node;

            if (DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_CL_WAITING) {
                return;
            }
            if (DWCi_LEtoHl(message[0]) == 1) {
                // this console is the new one
                DWCi_GetMatchCnt()->cbEventPid = 0;
                DWCi_GetMatchCnt()->newClientNode.profileID = 0;
                DWCi_GetMatchCnt()->serverPollingUID = DWCi_LEtoHl(message[1]);
                if (DWCi_GetMatchCnt()->topology == 2) {
                    DWCi_PrependNode(&DWCi_GetMatchCnt()->serverNode);
                }
            } else {
                if (wordNum < 1 + NODE_PACKET_WORDS || !DWCi_ReadNodePacket(message + 1, &node)) {
                    DWC_Printf(DWC_REPORTFLAG_WARNING, "Ignore wrong SYN packet.\n");
                    return;
                }
                DWCi_GetMatchCnt()->newClientNode = node;
                // Consoles send only 7 words, and read this one behind the message. The real number comes with the ACK.
                DWCi_GetMatchCnt()->serverPollingUID = wordNum >= 8 ? DWCi_LEtoHl(message[7]) : 0;
                DWCi_GetMatchCnt()->cbEventPid = node.profileID;
            }

            DWCi_GetMatchCnt()->clWaitTime = DWCi_GetMatchCnt()->nodeList.count == 1 ? 90000
                : DWCi_GetMatchCnt()->nodeList.count * 12000;
            DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "SYN wait time = %d\n", DWCi_GetMatchCnt()->clWaitTime);
            DWCi_GetMatchCnt()->clWaitTimeoutCount = 0;
            DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_SYN);
            DWCi_SendMatchSynPacket(aid, DWC_SEND_TYPE_MATCH_SYN_ACK);
            break;
        }
        case DWC_SEND_TYPE_MATCH_SYN_ACK:
            if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SV_SYN) {
                const u8* bytes = (const u8*)message;
                u16 latency = bytes[0] | (bytes[1] << 8);
                u32 bitmap;

                DWCi_GetMatchCnt()->synAckBit |= 1 << aid;
                if (latency > DWCi_GetMatchCnt()->baseLatency) {
                    DWCi_GetMatchCnt()->baseLatency = latency;
                }
                bitmap = DWCi_GetClientAIDBitmap(TRUE);
                if (bitmap == DWCi_GetMatchCnt()->synAckBit) {
                    DWCi_GetMatchCnt()->serverPollingUID = DWCi_GetMathRand32(0xFFFFFFFE) + 1;
                    DWCi_SendTypeMatchAck();
                    DWCi_GetMatchCnt()->synResendCount = 0;
                    DWCi_GetMatchCnt()->lastSynSent = DWCi_Np_GetTick();
                }
            } else {
                DWCi_SendMatchSynPacket(aid, DWC_SEND_TYPE_MATCH_ACK);
            }
            break;
        case DWC_SEND_TYPE_MATCH_ACK: {
            int i;
            int num;

            if (DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_CL_SYN) {
                return;
            }
            num = DWCi_LEtoHl(message[0]);
            if (num < 0 || num > DWC_MAX_CONNECTIONS || wordNum < 2 + num * NODE_PACKET_WORDS) {
                DWC_Printf(DWC_REPORTFLAG_WARNING, "Ignore wrong ACK packet.\n");
                return;
            }
            for (i = 0; i < num; i++) {
                DWCNodeInfo node;

                if (!DWCi_ReadNodePacket(message + 1 + i * NODE_PACKET_WORDS, &node)) {
                    DWC_Printf(DWC_REPORTFLAG_WARNING, "Ignore wrong ACK packet.\n");
                    return;
                }
            }
            if (num != 0) {
                for (i = 0; i < num; i++) {
                    DWCNodeInfo node;
                    const u32* data = message + 1 + (num - 1 - i) * NODE_PACKET_WORDS;

                    DWCi_ReadNodePacket(data, &node);
                    DWCi_PrependNode(&node);
                }
                DWCi_GetMatchCnt()->serverPollingUID = DWCi_LEtoHl(*(message + 1 + num * NODE_PACKET_WORDS));
                DWCi_PrependNode(&DWCi_GetMatchCnt()->serverNode);
                memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
            } else {
                DWCi_GetMatchCnt()->serverPollingUID = DWCi_LEtoHl(message[1]);
            }
            DWCi_PostProcessConnection(DWC_PP_CONNECTION_SYN_FINISH);
            break;
        }
    }
}

// Closes the consoles that the server does not see any more. The name is descriptive.
static void DWCi_CloseUnreportedConnections(u32 bitmap) {
    u32 deadBitmap;
    u8 aid;

    deadBitmap = DWC_GetAIDBitmap();
    deadBitmap = deadBitmap & (deadBitmap ^ bitmap);
    if (deadBitmap != 0) {
        DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "check dead aid: dead aidBitmap is %08x.\n", deadBitmap);
        for (aid = 0; aid < DWC_MAX_CONNECTIONS; aid++) {
            if (deadBitmap & (1 << aid)) {
                DWCi_CloseConnectionHard(aid);
            }
        }
    }
}

void DWCi_ProcessMatchPollingPacket(const u32* data) {
    u32 profileId = DWCi_LEtoHl(data[0]);
    u32 bitmap = DWCi_LEtoHl(data[1]);
    u32 pollingId = DWCi_LEtoHl(data[2]);
    DWCNodeInfo* server;

    DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "Received Polling packet from pid %d(%08x).\n", profileId, bitmap);
    if (DWC_IsServerMyself()) {
        DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "I'm a server. ignore.\n");
        return;
    }
    if (pollingId != DWCi_GetMatchCnt()->serverPollingUID) {
        DWC_Printf(DWC_REPORTFLAG_INFO, "ignore serverPollingUID(%d).\n", pollingId);
        return;
    }
    server = DWCi_NodeInfoList_GetServerNodeInfo();
    if (server == NULL || server->profileID != profileId) {
        DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "command from wrong server. ignore.\n");
        return;
    }

    DWCi_CloseUnreportedConnections(bitmap);
}

BOOL DWCi_ProcessMatchClosing(int error, int code, int profileId) {
    if (DWC_GetState() != DWC_STATE_MATCHING) {
        return FALSE;
    }
    if (DWCi_GetMatchCnt()->matchType == DWC_MATCH_TYPE_SC_SV) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "DWCi_ProcessMatchClosing: SC_SV.\n");
        return TRUE;
    }
    if (error != DWC_ERROR_NONE) {
        DWCi_StopMatching(error, code + DWC_ECODE_SEQ_MATCH);
        return TRUE;
    }
    if (DWCi_GetMatchCnt()->cancelState == TRUE || DWCi_GetMatchCnt()->closeState == TRUE) {
        return TRUE;
    }

    if (DWCi_GetMatchCnt()->nnInfo.cookie != 0) {
        NNCancel(DWCi_GetMatchCnt()->nnInfo.cookie);
        DWCi_GetMatchCnt()->nnInfo.cookie = 0;
    }

    if (DWCi_GetMatchCnt()->nodeList.count > 1) {
        if (!DWCi_GetMatchCnt()->closeState) {
            DWCi_GetMatchCnt()->closeState = 2;
            gt2CloseAllConnectionsHard(*DWCi_GetMatchCnt()->pGt2Socket);
        }
    } else if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_CL) {
        DWCi_StopMatching(25, DWC_ECODE_SEQ_MATCH + DWC_ECODE_TYPE_SC_CL_FAIL);
    } else if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_WAITING) {
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Wait prior profileID.\n");
        DWCi_SetMatchStatus(DWC_MATCH_STATE_WAIT_CLOSE);
        DWCi_GetMatchCnt()->closedTime = DWCi_Np_GetTick();
    } else {
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Restart matching immediately.\n");
        DWCi_RestartFromCancel(DWC_MATCH_RESET_RESTART);
    }

    return TRUE;
}

void DWCi_ProcessMatchSCClosing(int profileId) {
    if (DWCi_GetMatchCnt()->closeState == TRUE) {
        return;
    }

    DWCi_CancelPendingServer(profileId);
}

GPResult DWCi_GPSetServerStatus(int status) {
    char value[12];
    char statusString[39];
    int num;

    snprintf(value, sizeof(value), "%u", DWCi_GetMatchCnt()->qr2NumEntry + 1);
    DWC_SetCommonKeyValueString(DWC_GP_SSTR_KEY_MATCH_SC_MAX, value, statusString, '/');
    // a server without clients counts itself
    num = DWCi_GetMatchCnt()->nodeList.count;
    if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_SV && num == 0) {
        num = 1;
    }
    snprintf(value, sizeof(value), "%u", num);
    DWC_AddCommonKeyValueString(DWC_GP_SSTR_KEY_MATCH_SC_NUM, value, statusString, '/');
    snprintf(value, sizeof(value), "%u", DWC_MATCHING_VERSION);
    DWC_AddCommonKeyValueString(DWC_GP_SSTR_KEY_MATCH_VERSION, value, statusString, '/');
    snprintf(value, sizeof(value), "%u", DWCi_IsMatchLocked() ? TRUE : FALSE);
    DWC_AddCommonKeyValueString("LCK", value, statusString, '/');
    return DWCi_SetGPStatus(status, statusString, NULL);
}

void DWCi_ShutdownMatch(void) {
    stpMatchCnt = NULL;
    stStateChangedTick = DWCi_Np_GetTick();
    if (stpAddFilter != NULL) {
        DWC_Free(DWC_ALLOCTYPE_BASE, stpAddFilter, 0);
        stpAddFilter = NULL;
    }
    DWCi_ClearGameMatchKeys();
}

BOOL DWCi_IsShutdownMatch(void) {
    return !stpMatchCnt;
}

void DWCi_ResetMatchParam(DWCMatchResetLevel level) {
    DWCi_GetMatchCnt()->gt2ConnectCount = 0;
    DWCi_GetMatchCnt()->nnRecvCount = 0;
    DWCi_GetMatchCnt()->nnCookieRand = DWCi_GetMathRand32(0x10000);
    DWCi_GetMatchCnt()->nnLastCookie = 0;
    DWCi_GetMatchCnt()->nnFailedTime = 0;
    DWCi_GetMatchCnt()->nnFinishTime = 0;
    DWCi_GetMatchCnt()->clLinkProgress = 0;
    DWCi_GetMatchCnt()->cancelState = FALSE;
    DWCi_GetMatchCnt()->scResvRetryCount = 0;
    DWCi_GetMatchCnt()->synResendCount = 0;
    DWCi_GetMatchCnt()->cancelSynResendCount = 0;
    DWCi_GetMatchCnt()->resvWaitCount = 0;
    DWCi_GetMatchCnt()->closeState = FALSE;
    DWCi_GetMatchCnt()->cancelBaseLatency = 0;
    DWCi_GetMatchCnt()->lastSynSent = 0;
    DWCi_GetMatchCnt()->closedTime = 0;
    memset(&DWCi_GetMatchCnt()->cmdCnt, 0, sizeof(DWCi_GetMatchCnt()->cmdCnt));
    DWCi_GetMatchCnt()->meshConnecting = FALSE;
    DWCi_GetMatchCnt()->meshState = DWC_MATCH_STATE_INIT;
    memset(&DWCi_GetMatchCnt()->meshNode, 0, sizeof(DWCi_GetMatchCnt()->meshNode));

    if (level == DWC_MATCH_RESET_CONTINUE) {
        if (DWCi_GetHostState() == DWC_MATCH_ROLE_SERVER) {
            DWCi_SetMatchStatus(DWC_MATCH_STATE_SV_WAITING);
        } else if (DWCi_GetHostState() == DWC_MATCH_ROLE_CLIENT) {
            DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAITING);
        } else {
            DWC_Printf(DWC_REPORTFLAG_WARNING, "DWCi_ResetMatchParam: Host is Free!\n");
        }
        return;
    }

    DWCi_GetMatchCnt()->qr2IsReserved = FALSE;
    DWCi_GetMatchCnt()->qr2Reservation = 0;
    DWCi_GetMatchCnt()->sbUpdateFlag = FALSE;
    DWCi_GetMatchCnt()->baseLatency = 0;
    DWCi_GetMatchCnt()->friendCount = 0;
    DWCi_GetMatchCnt()->cmdResendFlag = FALSE;
    DWCi_GetMatchCnt()->cmdResendTick = 0;
    DWCi_GetMatchCnt()->cmdTimeoutTime = 0;
    DWCi_GetMatchCnt()->cmdTimeoutStartTick = 0;
    DWCi_GetMatchCnt()->synAckBit = 0;
    DWCi_GetMatchCnt()->reqProfileID = 0;
    memset(&DWCi_GetMatchCnt()->nnInfo, 0, sizeof(DWCi_GetMatchCnt()->nnInfo));
    DWCi_GetMatchCnt()->serverDownAckBitmap = 0;
    DWCi_GetMatchCnt()->serverDownBaseBitmap = 0;
    DWCi_GetMatchCnt()->groupSearchRetryCount = 0;
    DWCi_GetMatchCnt()->searchServerNext = 1;
    DWCi_GetMatchCnt()->serverSearchCount = 0;
    DWCi_GetMatchCnt()->hostState = DWC_MATCH_ROLE_NONE;
    DWCi_GetMatchCnt()->matchingComplete = FALSE;
    DWCi_GetMatchCnt()->reservationCallback = NULL;
    DWCi_GetMatchCnt()->reservationParam = NULL;
    memset(&DWCi_GetMatchCnt()->nodeList, 0, sizeof(DWCi_GetMatchCnt()->nodeList));
    memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
    DWCi_GetMatchCnt()->newClientNode.profileID = 0;

    if (level == DWC_MATCH_RESET_RESTART) {
        if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_ANYBODY ||
            DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_FRIEND) {
            DWCi_SetMatchStatus(DWC_MATCH_STATE_SEARCH_OWN);
        }
        return;
    }

    DWCi_GetMatchCnt()->matchType = 0;
    DWCi_GetMatchCnt()->qr2NumEntry = 0;
    DWCi_GetMatchCnt()->qr2ShutdownFlag = FALSE;
    DWCi_GetMatchCnt()->cbEventPid = 0;
    DWCi_GetMatchCnt()->clWaitTimeoutCount = 0;
    DWCi_GetMatchCnt()->clWaitTime = 0;
    DWCi_GetMatchCnt()->newClientCallback = NULL;
    DWCi_GetMatchCnt()->newClientParam = NULL;
    memset(DWCi_GetMatchCnt()->reservationData, 0, sizeof(DWCi_GetMatchCnt()->reservationData));
}

void DWCi_SetMatchCommonParam(u8 matchType, u8 maxNodeNum, DWCMatchedSCCallback callback, void* param) {
    DWCi_ResetMatchParam(DWC_MATCH_RESET_ALL);
    DWCi_GetMatchCnt()->matchType = matchType;
    DWCi_GetMatchCnt()->qr2NumEntry = maxNodeNum;
    DWCi_GetMatchCnt()->matchedCallback = callback;
    DWCi_GetMatchCnt()->matchedParam = param;
    DWCi_GetMatchCnt()->nnFailureCount = 0;
    DWCi_GetMatchCnt()->requestedSuspendState = SUSPEND_NONE;
    DWCi_GetMatchCnt()->suspendRequestAcknowledged = FALSE;
    DWCi_GetMatchCnt()->hostState = DWC_MATCH_ROLE_NONE;
    DWCi_GetMatchCnt()->searchServerNext = 1;
    DWCi_GetMatchCnt()->serverSearchCount = 0;
    DWCi_GetMatchCnt()->qr2NumEntry = maxNodeNum;
    DWCi_GetMatchCnt()->suspendAIDBitmap = 0;
    DWCi_GetMatchCnt()->matchingSuspended = FALSE;
    DWCi_GetMatchCnt()->lastSuspendRequestTick = 0;
    DWCi_GetMatchCnt()->suspendRequestPending = FALSE;
    DWCi_GetMatchCnt()->acceptNewClients = TRUE;
    DWCi_GetMatchCnt()->suspendRetryInterval = 0;
    DWCi_GetMatchCnt()->reservationRequestID = 0;
}

void DWCi_CloseMatch(void) {
    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, " Close Match....\n");
    if (stpMatchCnt == NULL) {
        return;
    }

    if (DWCi_GetMatchCnt()->sbObj != NULL) {
        if (!s_sbCallbackLevel) {
            ServerBrowserFree(DWCi_GetMatchCnt()->sbObj);
            DWCi_GetMatchCnt()->sbObj = NULL;
        } else {
            s_needSbFree = TRUE;
        }
    }
    DWCi_FreeNegotiateList();
    DWCi_SetMatchStatus(DWC_MATCH_STATE_INIT);
    if (stpAddFilter != NULL) {
        DWC_Free(DWC_ALLOCTYPE_BASE, stpAddFilter, 0);
        stpAddFilter = NULL;
    }
    DWCi_ClearGameMatchKeys();
    DWCi_GetMatchCnt()->qr2ShutdownFlag = TRUE;
    memset(&DWCi_GetMatchCnt()->nodeList, 0, sizeof(DWCi_GetMatchCnt()->nodeList));
    memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
    DWCi_GetMatchCnt()->acceptNewClients = TRUE;
    DWCi_GPSetServerStatus(DWC_STATUS_ONLINE);
}

SBError DWCi_SBUpdateAsync(int profileId) {
    char filter[FILTER_SIZE];
    u8 fields[DWC_QR2_RESERVED_KEYS + DWC_QR2_GAME_RESERVED_KEYS];
    int length;
    int ratio;
    int hostState;
    int fieldNum;
    int i;
    SBBool async = SBTrue;
    SBError error = sbe_noerror;

    fieldNum = DWC_NUM_QR2_MATCH_KEY;
    fields[0] = NUMPLAYERS_KEY;
    fields[1] = MAXPLAYERS_KEY;
    fields[2] = DWC_QR2_PID_KEY;
    fields[3] = DWC_QR2_MATCH_TYPE_KEY;
    fields[4] = DWC_QR2_MATCH_VER_KEY;
    fields[5] = DWC_QR2_MATCH_EVAL_KEY;
    fields[6] = DWC_QR2_GROUP_ID_KEY;
    fields[7] = DWC_QR2_HOST_STATE_KEY;
    fields[8] = DWC_QR2_SUSPEND_KEY;
    if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_ANYBODY ||
        DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_FRIEND) {
        for (i = 0; i < DWC_QR2_GAME_RESERVED_KEYS; i++) {
            if (stGameMatchKeys[i].keyID != 0) {
                fields[fieldNum] = stGameMatchKeys[i].keyID;
                fieldNum++;
            }
        }
    }

    switch (DWCi_GetMatchCnt()->state) {
        case DWC_MATCH_STATE_CL_SEARCH_HOST:
            ratio = dwcServerSearchRatio;
            if (ratio == SEARCH_RATIO_AUTO) {
                hostState = 3;
                if (DWCi_GetMatchCnt()->searchServerNext == 1) {
                    hostState = 2;
                }
                DWCi_GetMatchCnt()->searchServerNext = 0;
            } else if (ratio == SEARCH_RATIO_TOGGLE) {
                hostState = 0;
                if (DWCi_GetMatchCnt()->searchServerNext != 0) {
                    hostState = 2;
                }
                DWCi_GetMatchCnt()->searchServerNext ^= 1;
            } else {
                int random = DWCi_GetMathRand32(100);

                hostState = random < ratio ? DWC_MATCH_ROLE_SERVER : DWC_MATCH_ROLE_NONE;
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "ServerSearchRatio=%d %% (next search->%d)\n", ratio, hostState);
            }
            length = DWCi_GetDefaultMatchFilter(filter, DWCi_GetProfileId(), DWCi_GetMatchCnt()->qr2NumEntry,
                                                DWCi_GetMatchCnt()->qr2MatchType, hostState);
            if (stpAddFilter != NULL) {
                snprintf(filter + length, sizeof(filter) - length, " and (%s)", stpAddFilter);
                filter[sizeof(filter) - 1] = '\0';
            }
            DWCi_GetMatchCnt()->serverSearchCount++;
            break;
        case DWC_MATCH_STATE_SEARCH_OWN:
        case DWC_MATCH_STATE_CL_WAIT_RESV:
        case DWC_MATCH_STATE_CL_SEARCH_EVAL_HOST:
            snprintf(filter, sizeof(filter), "%s = %u", DWC_QR2_PID_KEY_STR, profileId);
            DWCi_GetMatchCnt()->reqProfileID = profileId;
            break;
        case DWC_MATCH_STATE_CL_SVDOWN_1:
        case DWC_MATCH_STATE_CL_SVDOWN_2:
        case DWC_MATCH_STATE_CL_SVDOWN_3:
            snprintf(filter, sizeof(filter), "%s = %u", DWC_QR2_PID_KEY_STR, profileId);
            async = SBFalse;
            break;
        case DWC_MATCH_STATE_CL_SEARCH_GROUPID_HOST:
            snprintf(filter, sizeof(filter), "(%s = %u) and (%s = %u) and (%s != %u)", DWC_QR2_GROUP_ID_KEY_STR,
                     DWCi_GetMatchCnt()->groupID, DWC_QR2_HOST_STATE_KEY_STR, 2, DWC_QR2_PID_KEY_STR,
                         DWCi_GetMatchCnt()->profileID);
            break;
        default:
            DWC_Printf(DWC_REPORTFLAG_ERROR, "---DWCi_SBUpdateAsync() illegal state %d.\n", DWCi_GetMatchCnt()->state);
            break;
    }

    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "ServerBrowserFilter : %s\n", filter);
    ServerBrowserClear(DWCi_GetMatchCnt()->sbObj);
    for (i = 0; i < DWC_MATCH_DNS_ERROR_RETRY_MAX; i++) {
        error = ServerBrowserLimitUpdateA(DWCi_GetMatchCnt()->sbObj, async, SBFalse, fields, fieldNum, filter,
                                          DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SEARCH_OWN ? 1 : 6);
        if (error != sbe_dnserror) {
            break;
        }
        DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "Retry\n");
    }
    if (error == sbe_noerror) {
        DWCi_GetMatchCnt()->sbUpdateRequestTick =
            DWCi_Np_GetTick() + DWCi_Np_MilliSecondsToTicks(DWC_SB_UPDATE_REQUEST_TIMEOUT);
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "ServerBrowserLimitUpdate timeout set.(%s)\n", __FUNCTION__);
    }
    return error;
}

// TRUE if the address is one of a private network.
static BOOL IsPrivateAddr(u32 ip) {
    u32 byte0 = ip >> 24;
    u32 byte1 = (ip >> 16) & 0xFF;

    if (byte0 == 10) {
        return TRUE;
    }
    if (byte0 == 172 && 16 <= byte1 && byte1 <= 31) {
        return TRUE;
    }
    if (byte0 == 192 && byte1 == 168) {
        return TRUE;
    }
    return FALSE;
}

static NegotiateError DWCi_DoNatNegotiationAsync(DWCNNInfo* info) {
    NegotiateError error;
    int i;

    if (!info->isQR2) {
        if (DWCi_HandleSBError(ServerBrowserSendNatNegotiateCookieToServerA(DWCi_GetMatchCnt()->sbObj,
                                                                            gt2AddressToString(info->ip, 0, NULL),
                                                                                info->port,
                                    info->cookie))) {
            return ne_socketerror;
        }
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Send NN cookie = %x.\n", info->cookie);
    }
    for (i = 0; i < DWC_MATCH_DNS_ERROR_RETRY_MAX; i++) {
        error = NNBeginNegotiationWithSocket(gt2GetSocketSOCKET(*DWCi_GetMatchCnt()->pGt2Socket), info->cookie,
                                             info->isQR2, DWCi_NNProgressCallback, DWCi_NNCompletedCallback, info);
        if (error != ne_dnserror) {
            break;
        }
        DWC_Printf(DWC_REPORTFLAG_DEBUG, " dns error occurs when NatNegotiation begin... retry\n");
    }
    return error;
}

// Starts to connect to the console.
NegotiateError DWCi_NNStartupAsync(BOOL isChild, int cookie, DWCNodeInfo* node) {
    BOOL needNN;
    NegotiateError error = ne_noerror;

    NNCancel(DWCi_GetMatchCnt()->nnInfo.cookie);
    if (!isChild) {
        cookie = (DWCi_GetMatchCnt()->profileID & 0xFFFF) | (DWCi_GetMatchCnt()->nnCookieRand << 16);
        if (node->hasPrivateAddress) {
            if (node->publicIP == ServerBrowserGetMyPublicIPAddr(DWCi_GetMatchCnt()->sbObj)) {
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Server[%u] is behind same NAT as me.\n", node->profileID);
                needNN = FALSE;
                node->connectionIP = node->privateIP;
                node->connectionPort = node->privatePort;
            } else {
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Server[%u] is behind NAT.\n", node->profileID);
                needNN = TRUE;
            }
        } else if (IsPrivateAddr(SONtoHl(SOGetHostID()))) {
            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Server[%u] is not behind NAT. But I'm behind NAT.\n", node->profileID);
            needNN = TRUE;
        } else {
            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Both I and Server[%u] are not behind NAT.\n", node->profileID);
            needNN = FALSE;
            node->connectionIP = node->publicIP;
            node->connectionPort = node->publicPort;
        }

        if (needNN) {
            DWCi_GetMatchCnt()->nnCookieRand = DWCi_GetMathRand32(0x10000);
            DWCi_GetMatchCnt()->nnInfo.cookie = cookie;
        } else {
            u32 data[2];
            int sendError;

            data[0] = SOGetHostID();
            data[1] = DWCi_HtoLEl(gt2GetLocalPort(*DWCi_GetMatchCnt()->pGt2Socket));
            sendError = DWCi_SendMatchCommand(DWC_MATCH_COMMAND_TELL_ADDR, node->profileID, node->publicIP,
                                              node->publicPort, data,
                                    2);
            DWCi_GetMatchCnt()->cmdCnt.count = 0;
            if (sendError != 0) {
                return ne_socketerror;
            }
            DWCi_GetMatchCnt()->nnInfo.cookie = 0;
        }
        DWCi_GetMatchCnt()->nnInfo.isQR2 = FALSE;
        DWCi_GetMatchCnt()->nnInfo.retryCount = 0;
        DWCi_GetMatchCnt()->nnInfo.port = node->publicPort;
        DWCi_GetMatchCnt()->nnInfo.ip = node->publicIP;
    } else {
        DWCi_GetMatchCnt()->nnInfo.isQR2 = TRUE;
        DWCi_GetMatchCnt()->nnInfo.retryCount = 0;
        DWCi_GetMatchCnt()->nnInfo.port = 0;
        DWCi_GetMatchCnt()->nnInfo.ip = 0;
        DWCi_GetMatchCnt()->nnInfo.cookie = cookie;
        needNN = TRUE;
    }

    if (needNN) {
        error = DWCi_DoNatNegotiationAsync(&DWCi_GetMatchCnt()->nnInfo);
    } else {
        DWCi_NNCompletedCallback(nr_success, gt2GetSocketSOCKET(*DWCi_GetMatchCnt()->pGt2Socket), NULL,
                                 &DWCi_GetMatchCnt()->nnInfo);
        DWCi_GetMatchCnt()->nnFinishTime = 0;
    }
    return error;
}

static BOOL DWCi_CanSendGT2MatchCommand(int profileId) {
    if (DWCi_GetGT2ConnectionByProfileID(profileId, TRUE) == NULL) {
        return FALSE;
    }
    return DWCi_NodeInfoList_GetNodeInfoForProfileID(profileId) != NULL;
}

static inline void DWCi_SendGT2MsgCommand(u8 command, int profileId, const DWCNodeInfo* node, const u32* data,
                                          int dataNum) {
    DWCSBMessage message;

    if (data != NULL && dataNum != 0) {
        DWCi_Np_CPUCopyFast(message.data, data, sizeof(u32) * dataNum);
    } else {
        dataNum = 0;
    }
    strcpy((char*)&message.header, DWC_SB_COMMAND_STRING);
    message.header.version = DWCi_HtoLEl(DWC_MATCHING_VERSION);
    message.header.command = command;
    message.header.size = sizeof(u32) * dataNum;
    message.header.qr2Port = DWCi_HtoLEs(DWCi_GetMatchCnt()->qr2Port);
    message.header.qr2IP = DWCi_GetMatchCnt()->qr2IP;
    message.header.profileID = DWCi_HtoLEl(DWCi_GetMatchCnt()->profileID);
    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "<GT2> SEND-0x%02x -> [--------:-----] [pid=%u]\n", command, profileId);
    DWCi_SendUnreliable(DWC_GetMyAID(), node->aid, &message, sizeof(DWCSBMessageHeader) + message.header.size, FALSE);
}

static GPResult DWCi_SendGPBuddyMsgCommand(GPConnection* connection, u8 command, int profileId, const char* data) {
    char message[DWC_MATCH_COMMAND_ADD_MESSAGE_MAX];
    u32 length = snprintf(message, sizeof(message), "%s%dv%s", DWC_GP_COMMAND_STRING, DWC_MATCHING_VERSION,
                          DWC_GP_COMMAND_MATCH_STRING);
    u32 dataLength;
    GPResult result;

    message[length] = command;
    message[length + 1] = '\0';
    dataLength = strlen(data);
    DWCi_Np_CPUCopyFast(&message[length + 1], data, dataLength);
    message[length + 1 + dataLength] = '\0';
    result = gpSendBuddyMessageA(connection, profileId, message);
    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "<GP> SEND-0x%02x -> [--------:-----] [pid=%u]\n", command, profileId);
    return result;
}

static inline SBError DWCi_SendSBMsgCommand(u8 command, u32 ip, u16 port, const u32* data, int dataNum) {
    DWCSBMessage message;
    SBError error;
    int i;

    if (data != NULL && dataNum != 0) {
        DWCi_Np_CPUCopyFast(message.data, data, sizeof(u32) * dataNum);
    } else {
        dataNum = 0;
    }
    strcpy((char*)&message.header, DWC_SB_COMMAND_STRING);
    message.header.version = DWCi_HtoLEl(DWC_MATCHING_VERSION);
    message.header.command = command;
    message.header.size = sizeof(u32) * dataNum;
    message.header.qr2Port = DWCi_HtoLEs(DWCi_GetMatchCnt()->qr2Port);
    message.header.qr2IP = DWCi_GetMatchCnt()->qr2IP;
    message.header.profileID = DWCi_HtoLEl(DWCi_GetMatchCnt()->profileID);
    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "<SB> SEND-0x%02x -> [%08x:%d] [pid=--------]\n", command, ip, port);
    for (i = 0; i < DWC_MATCH_DNS_ERROR_RETRY_MAX; i++) {
        error = ServerBrowserSendMessageToServerA(DWCi_GetMatchCnt()->sbObj, gt2AddressToString(ip, 0, NULL), port,
                                                  (const char*)&message,
                                                  sizeof(DWCSBMessageHeader) + message.header.size);
        if (error != sbe_dnserror) {
            break;
        }
    }
    return error;
}

int DWCi_SendMatchCommand(u8 command, int profileId, u32 ip, u16 port, const u32* data, int dataNum) {
    int error;

    if (DWCi_CanSendGT2MatchCommand(profileId)) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "SEND GT2 MSG TO PID:%u\n", profileId);
        DWCi_SendGT2MsgCommand(command, profileId, DWCi_NodeInfoList_GetNodeInfoForProfileID(profileId), data, dataNum);
        error = 0;
    } else if (gpIsBuddy(DWCi_GetMatchCnt()->pGpObj, profileId)) {
        char text[DWC_MATCH_COMMAND_ADD_MESSAGE_MAX];
        int length = 0;

        DWC_Printf(DWC_REPORTFLAG_DEBUG, "SEND BUDDY MSG TO PID:%u\n", profileId);
        if (data != NULL && dataNum != 0) {
            length = DWC_Base64Encode(data, dataNum * sizeof(u32), text, sizeof(text));
        }
        text[length] = '\0';
        error = DWCi_SendGPBuddyMsgCommand(DWCi_GetMatchCnt()->pGpObj, command, profileId, text);
    } else {
        if (ip == 0) {
            DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForProfileID(profileId);

            if (node == NULL) {
                // e.g. the answer to a reservation without an address
                DWC_Printf(DWC_REPORTFLAG_WARNING, "No address for command 0x%02x to %u.\n", command, profileId);
                return 0;
            }
            ip = node->publicIP;
            port = node->publicPort;
            DWC_Printf(DWC_REPORTFLAG_DEBUG, "FROM BM but peer is not buddy.\n");
        }
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "SEND SB MSG TO IP/PORT:(%08x:%d)\n", ip, port);
        error = DWCi_SendSBMsgCommand(command, ip, port, data, dataNum);
    }

    if (command == DWC_MATCH_COMMAND_RESV_OK || command == DWC_MATCH_COMMAND_TELL_ADDR ||
        command == DWC_MATCH_COMMAND_LINK_CLS_REQ ||
        command == DWC_MATCH_COMMAND_LINK_CLS_SUC) {
        DWCi_GetMatchCnt()->cmdCnt.command = command;
        DWCi_GetMatchCnt()->cmdCnt.port = port;
        DWCi_GetMatchCnt()->cmdCnt.ip = ip;
        DWCi_GetMatchCnt()->cmdCnt.profileID = profileId;
        DWCi_GetMatchCnt()->cmdCnt.len = dataNum;
        DWCi_GetMatchCnt()->cmdCnt.sendTime = DWCi_Np_GetTick();
        if (data != NULL && dataNum != 0) {
            DWCi_Np_CPUCopyFast(DWCi_GetMatchCnt()->cmdCnt.data, data, dataNum * sizeof(u32));
        }
    }
    return error;
}

static const char* DWCi_GetReservationDenyReason(u8 reason) {
    switch (reason) {
        case DWC_MATCH_RESV_DENY_REASON_SV_FULL:
            return "Game server is fully occupied.";
        case DENY_CLOSED:
            return "This Domain is already closed.";
        case DENY_CONDITION:
            return "The condition was not satisfied.";
        case DENY_LOCKED:
            return "This Domain is already locked.";
        case DENY_CLIENT:
            return "It tried to go to the client for the reservation.";
        case DENY_NOT_IN_LIST:
            return "It is a reservation to the friend who doesn't exist in the list.";
        case DENY_REJECTED:
            return "It was rejected by the attempt callback.";
        case DENY_OTHER_HOST:
            return "The reservation came from a different other host.";
        case DENY_MESH:
            return "Illegal mesh reservation.";
        default:
            return "";
    }
}

static void DWCi_TempNewNodeInfo_Clear(void) {
    DWC_Printf(DWC_REPORTFLAG_DEBUG, "DWCi_TempNewNodeInfo_Clear()\n");
    memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
}

// Handles a command from another console.
// Follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
BOOL DWCi_ProcessRecvMatchCommand(u8 command, int profileId, u32 ip, u16 port, const u32* data, int dataNum) {
    u8 aid;
    u16 serverPort;
    u32 serverIp;
    int clientProfileId;
    int replyNum = 0;
    int nnError;
    int i;

    u32 words[DWC_MAX_CONNECTIONS] = { 0 };

    if (stpMatchCnt == NULL || DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_INIT) {
        return TRUE;
    }

    // The data comes from the network: words that a command does not have read as 0.
    if (dataNum < 0 || dataNum > DWC_MAX_CONNECTIONS) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "Ignore matching command 0x%02x with %d words.\n", command, dataNum);
        return TRUE;
    }
    if (dataNum != 0) {
        memcpy(words, data, dataNum * sizeof(u32));
    }
    data = words;

    if (DWC_GetState() == DWC_STATE_MATCHING && DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_WAITING &&
        DWCi_GetMatchCnt()->nodeList.count >= 1 &&
        profileId == DWCi_GetMatchCnt()->nodeList.nodes[0].profileID) {
        DWCi_GetMatchCnt()->clWaitTimeoutCount = 0;
        DWCi_GetMatchCnt()->clWaitTime = DWCi_Np_GetTick();
    }

    switch (command) {
        case DWC_MATCH_COMMAND_RESERVATION: {
            u32 reply[DWC_MAX_MATCH_IDX_LIST + 1];
            DWCNodeInfo node;
            u32 matchType = DWCi_LEtoHl(data[0]);
            BOOL isGroupId;
            u32 connectionType;
            u32 checkValue;
            BOOL isMesh;
            u8 result;

            memset(&node, 0, sizeof(node));
            node.aid = INVALID_AID;
            node.profileID = profileId;
            node.publicIP = data[1];
            node.publicPort = DWCi_LEtoHl(data[2]);
            node.privateIP = data[3];
            node.privatePort = DWCi_LEtoHl(data[4]);
            node.hasPrivateAddress = DWCi_LEtoHl(data[5]);
            isGroupId = DWCi_LEtoHl(data[6]);
            connectionType = DWCi_LEtoHl(data[7]);
            memcpy(node.reservationData, &data[8], sizeof(node.reservationData));
            checkValue = DWCi_LEtoHl(data[9]);
            isMesh = FALSE;
            if (dataNum >= 11) {
                isMesh = DWCi_LEtoHl(data[10]) == 1;
            }

            result = DWCi_CheckResvCommand(node.profileID, node.publicIP, node.publicPort, matchType, isGroupId != 0,
                                 connectionType, node.reservationData, isMesh);
            if (result == DWC_MATCH_COMMAND_RESV_OK) {
                DWCNodeInfo* ownNode;

                memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
                DWCi_GetMatchCnt()->serverNode = node;
                if (DWCi_HandleMatchCommandError(DWCi_ProcessResvOK(profileId, ip, port))) {
                    return FALSE;
                }
                if (DWCi_GetMatchCnt()->meshConnecting &&
                    DWCi_NodeInfoList_GetNodeInfoForProfileID(DWCi_GetMatchCnt()->serverNode.profileID) != NULL) {
                    DWCi_GetMatchCnt()->serverNode.aid =
                        DWCi_NodeInfoList_GetNodeInfoForProfileID(DWCi_GetMatchCnt()->serverNode.profileID)->aid;
                }
                if (!DWCi_GetMatchCnt()->meshConnecting && DWCi_GetMatchCnt()->matchType == DWC_MATCH_TYPE_SC_SV &&
                    DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_SV_OWN_NN &&
                    ((DWCi_GetMatchCnt()->qr2MatchType != DWC_MATCH_TYPE_ANYBODY &&
                      DWCi_GetMatchCnt()->qr2MatchType != DWC_MATCH_TYPE_FRIEND) ||
                     DWCi_GetMatchCnt()->matchingComplete) &&
                    DWCi_GetMatchCnt()->newClientCallback != NULL) {
                    DWCi_GetMatchCnt()->newClientCallback(DWCi_GetFriendListIndex(profileId),
                                                          DWCi_GetMatchCnt()->newClientParam);
                }

                ownNode = DWCi_GetLocalNode();
                reply[replyNum++] = DWCi_HtoLEl(DWCi_GetMatchCnt()->qr2NumEntry);
                reply[replyNum++] = DWCi_HtoLEl(ownNode->aid);
                reply[replyNum++] = DWCi_HtoLEl(ownNode->profileID);
                reply[replyNum++] = ownNode->publicIP;
                reply[replyNum++] = DWCi_HtoLEl(ownNode->publicPort);
                reply[replyNum++] = ownNode->privateIP;
                reply[replyNum++] = DWCi_HtoLEl(ownNode->privatePort);
                reply[replyNum++] = DWCi_HtoLEl(ownNode->hasPrivateAddress);
                reply[replyNum++] = *(const u32*)ownNode->reservationData;
                reply[replyNum++] = DWCi_HtoLEl(DWCi_GetMatchCnt()->groupID);
                reply[replyNum++] = DWCi_HtoLEl(DWCi_GetMatchCnt()->serverNode.aid);
                reply[replyNum++] = DWCi_HtoLEl(checkValue);
                reply[replyNum++] = DWCi_HtoLEl(DWCi_GetMatchCnt()->nodeList.count);
                reply[replyNum++] = DWCi_HtoLEl(DWCi_GetMatchCnt()->meshConnecting ? 1 : 0);
                DWC_Printf(DWC_REPORTFLAG_INFO, "Send <DWC_MATCH_COMMAND_RESV_OK> to: [%u]\n", node.profileID);
                DWC_Printf(DWC_REPORTFLAG_INFO, "Send Server AID(%d)\n", ownNode->aid);
                DWC_Printf(DWC_REPORTFLAG_INFO, "Send Group ID(%d)\n", DWCi_GetMatchCnt()->groupID);
                DWC_Printf(DWC_REPORTFLAG_INFO, "Send Max Entry(%d)\n", DWCi_GetMatchCnt()->qr2NumEntry);
                DWC_Printf(DWC_REPORTFLAG_INFO, "new client aid: [%u]\n", DWCi_GetMatchCnt()->serverNode.aid);
                DWCi_SetMatchStatus(DWC_MATCH_STATE_SV_OWN_NN);
            } else if (result == DWC_MATCH_COMMAND_RESV_DENY) {
                DWC_Printf(DWC_REPORTFLAG_INFO, "send RESV_DENY. %s\n",
                           DWCi_GetReservationDenyReason(DWCi_GetMatchCnt()->reservationDenyReason));
                reply[replyNum++] = DWCi_HtoLEl(DWCi_GetMatchCnt()->reservationDenyReason);
            }

            if (result != 0xFF) {
                if (DWCi_HandleMatchCommandError(
                        DWCi_SendMatchCommand(result, node.profileID, node.publicIP, node.publicPort, reply,
                                              replyNum))) {
                    return FALSE;
                }
            }
            break;
        }

        case DWC_MATCH_COMMAND_RESV_OK: {
            DWCNodeInfo node;
            DWCNodeInfo* ownNode = NULL;
            u32 maxNodeNum = DWCi_LEtoHl(data[0]);
            u32 groupId;

            if (DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_CL_WAIT_RESV) {
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "****** Ignore NN reservation ****** \n");
                break;
            }
            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Succeeded NN reservation.\n");
            if (profileId != DWCi_GetMatchCnt()->reqProfileID) {
                // The game passes no profile id here, although the message asks for one.
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "****** Ignore RESV_OK. from wrong server(%d). ****** \n");
                break;
            }
            if (profileId != DWCi_LEtoHl(data[2])) {
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "****** Ignore RESV_OK. wrong server info. ****** \n");
                break;
            }
            if (DWCi_GetMatchCnt()->reservationRequestID != DWCi_LEtoHl(data[11])) {
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "****** Ignore RESV_OK. wrong resvCheckValue. ****** \n");
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "****** myvalue:%u  wrong value:%u. ****** \n",
                           DWCi_GetMatchCnt()->reservationRequestID,
                            DWCi_LEtoHl(data[11]));
                break;
            }
            if (dataNum >= 14) {
                BOOL isMesh = DWCi_LEtoHl(data[13]) == 1;

                if (isMesh != DWCi_GetMatchCnt()->meshConnecting) {
                    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "****** Ignore RESV_OK. wrong meshReserve. ****** \n");
                    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "****** my(%u) reserved:%s target(%u) reserved:%s. ****** \n",
                                DWCi_GetMatchCnt()->profileID, DWCi_GetMatchCnt()->meshConnecting ? "TRUE" : "FALSE",
                                    DWCi_LEtoHl(data[2]),
                                isMesh ? "TRUE" : "FALSE");
                    break;
                }
            }

            if (DWCi_LEtoHl(data[1]) >= DWC_MAX_CONNECTIONS ||
                (!DWCi_GetMatchCnt()->meshConnecting &&
                 (DWCi_LEtoHl(data[10]) >= DWC_MAX_CONNECTIONS || DWCi_GetLocalNode() == NULL))) {
                DWC_Printf(DWC_REPORTFLAG_WARNING, "****** Ignore RESV_OK. wrong aid. ****** \n");
                break;
            }

            DWCi_GetMatchCnt()->resvWaitCount = 0;
            DWCi_GetMatchCnt()->cmdTimeoutTime = 0;
            DWCi_GetMatchCnt()->cmdResendFlag = FALSE;
            memset(&node, 0, sizeof(node));
            node.aid = DWCi_LEtoHl(data[1]);
            node.profileID = DWCi_LEtoHl(data[2]);
            node.publicIP = data[3];
            node.publicPort = DWCi_LEtoHl(data[4]);
            node.privateIP = data[5];
            node.privatePort = DWCi_LEtoHl(data[6]);
            node.hasPrivateAddress = DWCi_LEtoHl(data[7]);
            memcpy(node.reservationData, &data[8], sizeof(node.reservationData));
            groupId = DWCi_LEtoHl(data[9]);
            if (!DWCi_GetMatchCnt()->meshConnecting) {
                ownNode = DWCi_GetLocalNode();
                ownNode->aid = DWCi_LEtoHl(data[10]);
            }
            DWCi_GetMatchCnt()->serverNode = node;
            DWC_Printf(DWC_REPORTFLAG_DEBUG, "Server IP:%x, port:%d\n", node.publicIP, node.privatePort);

            if (DWCi_GetMatchCnt()->matchType == DWC_MATCH_TYPE_SC_CL) {
                DWCi_GetMatchCnt()->groupID = groupId;
                DWCi_GetMatchCnt()->qr2NumEntry = maxNodeNum;
                DWC_Printf(DWC_REPORTFLAG_DEBUG, "Recv Server AID:%d\n", node.aid);
                DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "Recv GroupID:%u.\n", DWCi_GetMatchCnt()->groupID);
                DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "Recv Max Entry:%d.\n", DWCi_GetMatchCnt()->qr2NumEntry);
                DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "Recv User Data: 0[%d] 1[%d] 2[%d] 3[%d].\n",
                           DWCi_GetMatchCnt()->serverNode.reservationData[0],
                            DWCi_GetMatchCnt()->serverNode.reservationData[1],
                                DWCi_GetMatchCnt()->serverNode.reservationData[2],
                            DWCi_GetMatchCnt()->serverNode.reservationData[3]);
                if (ownNode != NULL) {
                    DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "My AID:%d.\n", ownNode->aid);
                }
            }

            if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_FRIEND && DWCi_GetMatchCnt()->evalCallback != NULL &&
                !DWCi_GetMatchCnt()->meshConnecting && !DWCi_GetMatchCnt()->groupReconnect) {
                DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_SEARCH_EVAL_HOST);
                if (DWCi_HandleSBError(DWCi_SBUpdateAsync(profileId))) {
                    return FALSE;
                }
            } else {
                DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_NN);
                nnError = DWCi_NNStartupAsync(FALSE, 0, &DWCi_GetMatchCnt()->serverNode);
                if (DWCi_HandleNNError(nnError)) {
                    return FALSE;
                }
            }
            break;
        }

        case DWC_MATCH_COMMAND_RESV_DENY:
            if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_WAIT_RESV &&
                profileId == DWCi_GetMatchCnt()->reqProfileID) {
                u32 reason;

                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Reservation was denied by %u.\n", profileId);
                reason = DWCi_LEtoHl(data[0]);
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "%s\n", DWCi_GetReservationDenyReason(reason));
                if (DWCi_StopMeshMaking() == TRUE) {
                    DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAITING);
                    break;
                }
                if (DWCi_GetMatchCnt()->groupReconnect || DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_CL) {
                    int error = 24;

                    if (reason == DWC_MATCH_RESV_DENY_REASON_SV_FULL) {
                        error = DWC_ERROR_SERVER_FULL;
                    }
                    DWCi_StopMatching(error, 0);
                    return FALSE;
                }
                return DWCi_RetryReserving(DWCi_GetMatchCnt()->reqProfileID);
            }
            break;

        case DWC_MATCH_COMMAND_RESV_WAIT:
            if (DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_CL_WAIT_RESV) {
                break;
            }
            if (DWCi_StopMeshMaking() == TRUE) {
                DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAITING);
                break;
            }
            if (DWCi_GetMatchCnt()->groupReconnect) {
                if (profileId == DWCi_GetMatchCnt()->reqProfileID && gpIsBuddy(DWCi_GetMatchCnt()->pGpObj, profileId)) {
                    DWCi_GetMatchCnt()->serverReservationRetryLimit = 1;
                    DWCi_GetMatchCnt()->scResvRetryCount = 0;
                    DWCi_GetMatchCnt()->cmdTimeoutTime = 12000;
                    DWCi_GetMatchCnt()->cmdTimeoutStartTick = DWCi_Np_GetTick();
                }
            } else if (profileId == DWCi_GetMatchCnt()->reqProfileID) {
                DWCi_GetMatchCnt()->cmdTimeoutStartTick = DWCi_Np_GetTick();
                DWCi_GetMatchCnt()->resvWaitCount = 0;
                if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_ANYBODY) {
                    DWCi_TempNewNodeInfo_Clear();
                    DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_SEARCH_HOST);
                    DWCi_GetMatchCnt()->sbUpdateFlag = 1;
                    DWCi_GetMatchCnt()->sbUpdateTick = DWCi_Np_GetTick();
                } else if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_FRIEND) {
                    DWCi_TempNewNodeInfo_Clear();
                    DWCi_SendResvCommandToFriend(TRUE, FALSE, 0);
                } else if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_CL) {
                    DWCi_GetMatchCnt()->serverReservationRetryLimit = 1;
                    DWCi_GetMatchCnt()->scResvRetryCount = 0;
                    DWCi_GetMatchCnt()->cmdTimeoutTime = 12000;
                    DWCi_GetMatchCnt()->cmdTimeoutStartTick = DWCi_Np_GetTick();
                }
            }
            break;

        case DWC_MATCH_COMMAND_RESV_CANCEL:
            if (DWCi_GetMatchCnt()->qr2IsReserved && profileId == DWCi_GetMatchCnt()->qr2Reservation) {
                if (DWCi_StopMeshMaking() == TRUE) {
                    DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAITING);
                    break;
                }
                if (DWCi_GetMatchCnt()->matchType == DWC_MATCH_TYPE_SC_SV &&
                    DWCi_GetMatchCnt()->serverNode.profileID != 0 &&
                    DWCi_GetGT2ConnectionByProfileID(DWCi_GetMatchCnt()->serverNode.profileID, FALSE) != NULL &&
                    profileId == DWCi_GetMatchCnt()->serverNode.profileID) {
                    gt2CloseAllConnectionsHard(*DWCi_GetMatchCnt()->pGt2Socket);
                }
                if (!DWCi_CancelPendingServer(profileId)) {
                    return FALSE;
                }
            }
            break;

        case DWC_MATCH_COMMAND_TELL_ADDR: {
            struct sockaddr_in address;

            serverIp = data[0];
            serverPort = DWCi_LEtoHl(data[1]);

            if (DWCi_GetMatchCnt()->serverNode.profileID == 0) {
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "new node info is invaild. ignore.\n");
                break;
            }
            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "NN parent is behind same NAT as me. Received IP %x & port %d\n",
                       serverIp,
                        serverPort);
            if (DWCi_GetMatchCnt()->topology != 2 && DWCi_GetMatchCnt()->matchType == DWC_MATCH_TYPE_SC_CL &&
                !DWCi_GetMatchCnt()->meshConnecting) {
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "I'm client. not in mesh making..ignore.\n");
                break;
            }

            if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_WAITING) {
                DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_NN);
            } else if ((DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_CL_NN &&
                        DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_SV_OWN_NN) ||
                       profileId != DWCi_GetMatchCnt()->qr2Reservation) {
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "But already canceled reservation.\n");
                break;
            }

            DWCi_GetMatchCnt()->cmdCnt.command = DWC_MATCH_COMMAND_DUMMY;
            address.sin_addr.s_addr = serverIp;
            address.sin_port = htons(serverPort);
            DWCi_GetMatchCnt()->nnInfo.isQR2 = TRUE;
            DWCi_NNCompletedCallback(nr_success, gt2GetSocketSOCKET(*DWCi_GetMatchCnt()->pGt2Socket), &address,
                                     &DWCi_GetMatchCnt()->nnInfo);
            DWCi_GetMatchCnt()->nnFinishTime = 0;
            break;
        }

        case DWC_MATCH_COMMAND_NEW_PID_AID: {
            if (DWCi_StopMeshMaking() == TRUE) {
                DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAITING);
            }
            if (DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_CL_WAITING ||
                DWCi_NodeInfoList_GetServerNodeInfo() == NULL ||
                profileId != DWCi_NodeInfoList_GetServerNodeInfo()->profileID ||
                DWCi_LEtoHl(data[1]) >= DWC_MAX_CONNECTIONS) {
                DWC_Printf(DWC_REPORTFLAG_DEBUG, "Ignore delayed NEW_PID_AID command.\n");
                break;
            }

            clientProfileId = DWCi_LEtoHl(data[0]);
            aid = DWCi_LEtoHl(data[1]);
            if (DWCi_GetMatchCnt()->newClientNode.profileID != 0) {
                DWC_Printf(DWC_REPORTFLAG_DEBUG, "Ignore dup NEW_PID_AID command. I'm waiting pid(%u)..\n",
                            DWCi_GetMatchCnt()->newClientNode.profileID);
                break;
            }
            DWCi_GetMatchCnt()->serverDownAckBitmap = 0;
            if (DWCi_GetMatchCnt()->topology == 2) {
                DWCi_GetMatchCnt()->serverNode.profileID = clientProfileId;
                DWCi_GetMatchCnt()->serverNode.aid = aid;
            } else {
                DWCi_GetMatchCnt()->newClientNode.profileID = clientProfileId;
            }
            if (DWCi_GetMatchCnt()->newClientCallback != NULL) {
                DWCi_GetMatchCnt()->newClientCallback(DWCi_GetFriendListIndex(clientProfileId),
                                                      DWCi_GetMatchCnt()->newClientParam);
            }
            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Received new client's profileID = %u & aid = %d.\n", clientProfileId,
                       aid);
            break;
        }

        case DWC_MATCH_COMMAND_LINK_CLS_SUC: {
            DWCNodeInfo* node =
                DWCi_NodeInfoList_GetNodeInfoForIndex(DWCi_GetMatchCnt()->nodeList.count - 1 - DWCi_GetMatchCnt()->clLinkProgress);

            if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SV_WAIT_CL_LINK && node != NULL &&
                node->profileID == DWCi_LEtoHl(data[0])) {
                DWCi_GetMatchCnt()->clLinkProgress++;
                DWCi_PostProcessConnection(DWC_PP_CONNECTION_SV_CONNECT);
            } else {
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Ignore delayed LINK_CLS_SUC command %d.\n",
                           DWC_MATCH_COMMAND_LINK_CLS_SUC);
            }
            break;
        }

        case DWC_MATCH_COMMAND_LINK_CLS_REQ: {
            DWCNodeInfo* node;

            if (DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_CL_WAITING ||
                profileId != DWCi_GetMatchCnt()->serverNode.profileID ||
                DWCi_LEtoHl(data[2]) >= DWC_MAX_CONNECTIONS) {
                DWC_Printf(DWC_REPORTFLAG_DEBUG, "Ignore delayed LINK_CLS_REQ command.\n");
                break;
            }

            node = &DWCi_GetMatchCnt()->serverNode;
            clientProfileId = DWCi_LEtoHl(data[0]);
            aid = DWCi_LEtoHl(data[2]);
            if (DWCi_GetGT2Connection(aid) != NULL) {
                u32 reply = DWCi_HtoLEl(clientProfileId);

                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Resend command %d for delayed command %d.\n",
                           DWC_MATCH_COMMAND_LINK_CLS_SUC,
                            DWC_MATCH_COMMAND_LINK_CLS_REQ);
                if (DWCi_HandleMatchCommandError(DWCi_SendMatchCommand(DWC_MATCH_COMMAND_LINK_CLS_SUC, profileId,
                                                                       node->publicIP, node->publicPort,
                                                 &reply, 1))) {
                    return FALSE;
                }
            } else {
                struct in_addr address;

                DWCi_GetMatchCnt()->newClientNode = DWCi_GetMatchCnt()->serverNode;
                node->profileID = clientProfileId;
                node->aid = aid;
                node->publicIP = data[3];
                node->publicPort = DWCi_LEtoHl(data[4]);
                node->privateIP = data[5];
                node->privatePort = DWCi_LEtoHl(data[6]);
                node->hasPrivateAddress = DWCi_LEtoHl(data[7]);
                memcpy(node->reservationData, &data[8], sizeof(node->reservationData));
                address.s_addr = node->publicIP;
                DWC_Printf(DWC_REPORTFLAG_DEBUG, "Client IP:%s, port:%d\n", inet_ntoa(address), node->publicPort);
                DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_NN);
                DWCi_GetMatchCnt()->cmdTimeoutTime = 0;
                DWCi_GetMatchCnt()->cmdResendFlag = FALSE;
                DWCi_NNStartupAsync(FALSE, 0, node);
            }
            break;
        }

        case DWC_MATCH_COMMAND_LINK_CLS_REP: {
            if (DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_CL_WAITING ||
                DWCi_NodeInfoList_GetServerNodeInfo() == NULL ||
                profileId != DWCi_NodeInfoList_GetServerNodeInfo()->profileID ||
                DWCi_LEtoHl(data[1]) >= DWC_MAX_CONNECTIONS) {
                DWC_Printf(DWC_REPORTFLAG_DEBUG, "Ignore delayed LINK_CLS_REP command.\n");
                break;
            }

            clientProfileId = DWCi_LEtoHl(data[0]);
            aid = DWCi_LEtoHl(data[1]);
            if (clientProfileId != DWCi_GetMatchCnt()->serverNode.profileID ||
                aid != DWCi_GetMatchCnt()->serverNode.aid) {
                DWC_Printf(DWC_REPORTFLAG_INFO, "LINK_CLS_REP: recovery aid(%d->%d) and profileid(%d->%d).\n",
                            DWCi_GetMatchCnt()->serverNode.aid, aid, DWCi_GetMatchCnt()->serverNode.profileID,
                                clientProfileId);
                DWCi_GetMatchCnt()->serverNode.aid = aid;
                DWCi_GetMatchCnt()->serverNode.profileID = clientProfileId;
            } else {
                DWC_Printf(DWC_REPORTFLAG_INFO, "LINK_CLS_REP: client info is valid.\n");
            }
            break;
        }

        case DWC_MATCH_COMMAND_CANCEL:
            if (profileId != DWCi_GetMatchCnt()->serverNode.profileID) {
                DWC_Printf(DWC_REPORTFLAG_DEBUG, "Ignore delayed CANCEL command.\n");
                break;
            }
            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Received cancel command from %u data[0] = %d.\n", profileId,
                       DWCi_LEtoHl(data[0]));
            if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_ANYBODY ||
                DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_FRIEND) {
                if (!DWCi_CancelPreConnectedClientProcess(profileId)) {
                    return FALSE;
                }
            } else if (DWCi_GetMatchCnt()->matchType == DWC_MATCH_TYPE_SC_CL) {
                DWCi_GetMatchCnt()->cbEventPid = profileId;
                DWCi_CloseAllConnectionsByTimeout();
                DWCi_RestartFromCancel(DWC_MATCH_RESET_ALL);
            }
            break;

        case DWC_MATCH_COMMAND_CANCEL_SYN:
        case DWC_MATCH_COMMAND_CANCEL_SYN_ACK:
        case DWC_MATCH_COMMAND_CANCEL_ACK:
            if (!DWCi_ProcessCancelMatchSynCommand(profileId, command, DWCi_LEtoHl(data[0]))) {
                return FALSE;
            }
            break;

        case DWC_MATCH_COMMAND_SC_CLOSE_CL: {
            DWCNodeInfo* server = DWCi_NodeInfoList_GetServerNodeInfo();
            u8 isClosing;

            if (server == NULL) {
                DWC_Printf(DWC_REPORTFLAG_DEBUG, "server node is NULL!!\n");
                return TRUE;
            }
            if (profileId != server->profileID) {
                return TRUE;
            }

            DWC_Printf(DWC_REPORTFLAG_DEBUG, "Close shutdown client.\n");
            isClosing = DWCi_GetMatchCnt()->closeState;
            DWCi_GetMatchCnt()->closeState = TRUE;
            for (i = 0; i < dataNum; i++) {
                DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForProfileID(DWCi_LEtoHl(data[i]));

                if (node == NULL && DWCi_GetMatchCnt()->newClientNode.profileID == (int)DWCi_LEtoHl(data[i])) {
                    DWCi_CloseConnectionHard(DWCi_GetMatchCnt()->newClientNode.aid);
                    DWCi_GetMatchCnt()->newClientNode.profileID = 0;
                } else if (node != NULL) {
                    DWCi_CloseConnectionHard(node->aid);
                }
            }
            DWCi_GetMatchCnt()->closeState = isClosing;
            break;
        }

        case DWC_MATCH_COMMAND_CL_WAIT_POLL:
            if (DWCi_GetMatchCnt()->serverNode.profileID != 0 &&
                profileId == DWCi_GetMatchCnt()->serverNode.profileID) {
                if (DWCi_HandleMatchCommandError(DWCi_SendMatchCommand(DWC_MATCH_COMMAND_SV_KA_TO_CL, profileId, ip,
                                                                       port, NULL, 0))) {
                    return FALSE;
                }
            }
            break;

        case DWC_MATCH_COMMAND_SV_KA_TO_CL:
            break;

        case DWC_MATCH_COMMAND_SVDOWN_QUERY:
            if (DWCi_GetMatchCnt()->matchingComplete) {
                BOOL isDown;
                u8 ownAid;

                if (DWCi_IsBackupMine()) {
                    DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "WARN!! SVDOWNQUERY to Next server!!\n");
                    return FALSE;
                }
                ownAid = DWCi_GetNodeAIDFromProfileID(DWCi_GetMatchCnt()->profileID);
                if (ownAid == INVALID_AID) {
                    return FALSE;
                }
                if (DWCi_GetNodeAIDFromProfileID(profileId) == INVALID_AID) {
                    DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "already next server downed[%u].\n", profileId);
                    return FALSE;
                }

                if (profileId != DWCi_NodeInfoList_GetNodeInfoForIndex(0)->profileID) {
                    isDown = FALSE;
                } else {
                    isDown = (DWCi_GetMatchCnt()->serverDownAckBitmap & (1 << ownAid)) != 0;
                }
                if (DWCi_HandleMatchCommandError(DWCi_SendMatchCommand(isDown ? DWC_MATCH_COMMAND_SVDOWN_ACK
                                                                       : DWC_MATCH_COMMAND_SVDOWN_NAK, profileId, ip,
                                                                           port,
                                                 NULL, 0))) {
                    return FALSE;
                }
                DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "Send ServerDown is %s:%u.\n", isDown ? "down" : "alive",
                           profileId);
                DWCi_GetMatchCnt()->clWaitTime = DWCi_Np_GetTick();
                if (isDown && DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_SVDOWN_2) {
                    DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAITING);
                    DWCi_ResetNodePacketReceiveTicks();
                }
            }
            break;

        case DWC_MATCH_COMMAND_SVDOWN_ACK:
            if (DWCi_GetMatchCnt()->matchingComplete) {
                if (DWCi_IsBackupMine()) {
                    u8 aid = DWCi_GetNodeAIDFromProfileID(profileId);
                    int error;

                    if (aid == INVALID_AID) {
                        DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "WARN!! idx of PID %u is 0xff.\n", profileId);
                        return FALSE;
                    }
                    DWCi_GetMatchCnt()->serverDownAckBitmap |= 1 << aid;
                    DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "Recv ServerDown State: ACK:%u.\n", profileId);
                    error = DWCi_SendMatchCommand(DWC_MATCH_COMMAND_SVDOWN_ACK, profileId, ip, port, NULL, 0);
                    DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "Send ACK to [%u]: IP:%d Port:%d\n", profileId, ip, port);
                    if (DWCi_HandleMatchCommandError(error)) {
                        DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "Send Failed!\n");
                        return FALSE;
                    }
                } else {
                    DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "Recv ACK From Backup.\n");
                }
            }
            break;

        case DWC_MATCH_COMMAND_SVDOWN_NAK:
            if (DWCi_GetMatchCnt()->matchingComplete) {
                if (++DWCi_GetMatchCnt()->serverDownNakCount > DWCi_NodeInfoList_GetCount() * 5) {
                    DWC_CloseAllConnectionsHard();
                } else {
                    DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "Recv ServerDown State: NAK:%u.\n", profileId);
                    DWCi_GetMatchCnt()->clWaitTime = DWCi_Np_GetTick();
                }
            }
            break;

        case DWC_MATCH_COMMAND_SVDOWN_KEEP:
            if (DWCi_GetMatchCnt()->matchingComplete) {
                DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "recv SVDOWN_KEEP.\n");
            }
            break;

        case DWC_MATCH_COMMAND_RETRY_SB_SEARCH:
            DWCi_SBUpdateAsync(0);
            DWCi_GetMatchCnt()->clWaitTimeoutCount = 0;
            DWCi_GetMatchCnt()->clWaitTime = DWCi_Np_GetTick();
            DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_SEARCH_GROUPID_HOST);
            DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "Retry SB Search.\n");
            break;

        case DWC_MATCH_COMMAND_SUSPEND_MATCH: {
            int fromProfileId = DWCi_LEtoHl(data[0]);
            u8 isFromServer = DWCi_LEtoHl(data[1]);
            u8 suspend = DWCi_LEtoHl(data[2]);

            if (DWCi_NodeInfoList_GetNodeInfoForProfileID(fromProfileId) == NULL) {
                DWC_Printf(DWC_REPORTFLAG_DEBUG, "Ignore suspend cmd(from [%u] who isn't in list).\n", fromProfileId);
                break;
            }

            if (DWCi_GetHostState() == DWC_MATCH_ROLE_SERVER) {
                u8 aid = DWCi_LEtoHl(data[3]);

                if (isFromServer == TRUE) {
                    DWC_Printf(DWC_REPORTFLAG_DEBUG, "Ignore suspend cmd(from SV[%u],I'm SV).\n", fromProfileId);
                    break;
                }
                if (aid >= DWC_MAX_CONNECTIONS || DWCi_NodeInfoList_GetNodeInfoForAID(aid) == NULL) {
                    DWC_Printf(DWC_REPORTFLAG_DEBUG, "Ignore suspend cmd(unknown aid %u).\n", aid);
                    break;
                }
                DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "Server: AID(%u) suspend(%u).\n", aid, suspend);
                DWCi_ProcessRequestMatch(aid, suspend, 1);
            } else if (DWCi_GetHostState() == DWC_MATCH_ROLE_CLIENT) {
                if (!isFromServer) {
                    DWC_Printf(DWC_REPORTFLAG_DEBUG, "Ignore suspend cmd(from CL[%u],I'm CL).\n", fromProfileId);
                    break;
                }
                if (dataNum == 2) {
                    if (DWCi_GetMatchCnt()->suspendRequestAcknowledged != TRUE) {
                        DWCi_GetMatchCnt()->suspendRequestAcknowledged = TRUE;
                        DWCi_GetMatchCnt()->suspendRetryInterval = 8000;
                        DWCi_GetMatchCnt()->lastSuspendRequestTick = DWCi_Np_GetTick();
                        DWC_Printf(DWC_REPORTFLAG_DEBUG, "*** DWC_MATCH_COMMAND_SUSPEND_MATCH: get server responce.\n");
                    } else {
                        DWC_Printf(DWC_REPORTFLAG_DEBUG,
                                   "*** DWC_MATCH_COMMAND_SUSPEND_MATCH: It has not completed it yet.\n");
                    }
                } else {
                    u32 bitmap;

                    DWCi_GetMatchCnt()->suspendRequestAcknowledged = TRUE;
                    bitmap = DWCi_LEtoHl(data[3]);
                    DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "Client: suspend(%u). Bitmap(%u)\n", suspend, bitmap);
                    DWCi_GetMatchCnt()->suspendAIDBitmap = bitmap;
                }
            }
            break;
        }

        case DWC_MATCH_COMMAND_SERVER_POLL:
            DWCi_ProcessMatchPollingPacket(data);
            break;

        default:
            DWC_Printf(DWC_REPORTFLAG_ERROR, "Received unexpected matching command 0x%02x.\n", command);
            break;
    }
    return TRUE;
}

// TRUE if the console is a member of the match that is not connected yet.
static BOOL DWCi_IsMeshConnectionPending(int profileId) {
    DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForProfileID(profileId);

    if (node == NULL) {
        return FALSE;
    }
    if (node == DWCi_GetLocalNode()) {
        return FALSE;
    }
    return DWCi_GetGT2Connection(node->aid) == NULL;
}

u8 DWCi_CheckResvCommand(int profileId, u32 qr2Ip, u32 qr2Port, u32 matchType, BOOL isGroupId, u32 connectionType,
                u8* userData, BOOL isMesh) {
    u8 result;

    DWCi_GetMatchCnt()->reservationDenyReason = 1;
    switch (DWCi_GetMatchCnt()->hostState) {
        case DWC_MATCH_ROLE_CLIENT:
            if (DWCi_IsMeshConnectionPending(profileId)) {
                if (!DWCi_GetMatchCnt()->meshConnecting) {
                    if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_WAITING) {
                        if (DWCi_GetMatchCnt()->newClientNode.profileID == 0) {
                            DWCi_GetMatchCnt()->meshConnecting = TRUE;
                            DWCi_GetMatchCnt()->meshState = DWC_MATCH_STATE_INIT;
                            memset(&DWCi_GetMatchCnt()->meshNode, 0, sizeof(DWCi_GetMatchCnt()->meshNode));
                            result = 2;
                            DWCi_GetMatchCnt()->cmdCnt.sendTime = DWCi_Np_GetTick();
                            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "*** 1-A\n");
                        } else {
                            result = 4;
                            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "*** 1-B\n");
                        }
                    } else {
                        result = 4;
                        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "*** 2\n");
                    }
                } else if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_WAIT_RESV) {
                    DWCNodeInfo* ownNode = DWCi_GetLocalNode();

                    if (profileId == DWCi_GetMatchCnt()->serverNode.profileID) {
                        if (ownNode->profileID < profileId) {
                            result = 2;
                            DWCi_GetMatchCnt()->cmdCnt.sendTime = DWCi_Np_GetTick();
                            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "*** 3\n");
                        } else {
                            result = 0xFF;
                            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "*** 4\n");
                        }
                    } else {
                        result = 4;
                        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "*** 5\n");
                    }
                } else {
                    result = 4;
                    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "*** 6\n");
                }
            } else {
                result = 3;
                DWCi_GetMatchCnt()->reservationDenyReason = DENY_CLIENT;
            }
            break;
        case DWC_MATCH_ROLE_NONE:
        case DWC_MATCH_ROLE_SERVER:
            result = DWCi_CheckResvCommand_Sub(profileId, qr2Ip, qr2Port, matchType, isGroupId, connectionType, userData, isMesh);
            break;
    }
    return result;
}

static BOOL DWCi_IsFriendByIdxList(int profileId) {
    int i;

    if (DWCi_GetMatchCnt()->friendList == NULL) {
        return FALSE;
    }
    for (i = 0; i < DWCi_GetMatchCnt()->friendIdxListLen; i++) {
        int friendProfileId = DWCi_GetProfileIDFromList(DWCi_GetMatchCnt()->friendIdxList[i]);

        if (friendProfileId > 0 && friendProfileId == profileId) {
            return TRUE;
        }
    }
    return FALSE;
}

u8 DWCi_CheckResvCommand_Sub(int profileId, u32 qr2Ip, u32 qr2Port, u32 matchType, BOOL isGroupId, u32 connectionType,
                u8* userData, BOOL isMesh) {
    u8 result;
    int connectedNum;
    int maxNum;

    if (DWCi_IsMatchLocked()) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "*** this server is locked!!!\n");
        DWCi_GetMatchCnt()->reservationDenyReason = DENY_LOCKED;
        return 3;
    }
    if (isMesh) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "*** illegal mesh reserve command(%u).\n", profileId);
        DWCi_GetMatchCnt()->reservationDenyReason = DENY_MESH;
        return 3;
    }

    if (!isGroupId) {
        if ((matchType == DWC_MATCH_TYPE_ANYBODY && DWCi_GetMatchCnt()->qr2MatchType != DWC_MATCH_TYPE_ANYBODY) ||
            (matchType == DWC_MATCH_TYPE_FRIEND && DWCi_GetMatchCnt()->qr2MatchType != DWC_MATCH_TYPE_FRIEND) ||
            (matchType == DWC_MATCH_TYPE_SC_CL && DWCi_GetMatchCnt()->qr2MatchType != DWC_MATCH_TYPE_SC_SV)) {
            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "*** my match type(%d) resv match type(%d).\n",
                       DWCi_GetMatchCnt()->qr2MatchType, matchType);
            DWCi_GetMatchCnt()->reservationDenyReason = DENY_CONDITION;
            return 3;
        }

        if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_FRIEND) {
            if (!gpIsBuddy(DWCi_GetMatchCnt()->pGpObj, profileId) || DWCi_GetFriendListIndex(profileId) == -1) {
                return 0xFF;
            }
            if (!DWCi_IsFriendByIdxList(profileId)) {
                DWCi_GetMatchCnt()->reservationDenyReason = DENY_NOT_IN_LIST;
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "This friend doesn't exist in friendIdxList.\n");
                return 3;
            }
        } else if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_SV) {
            if (!gpIsBuddy(DWCi_GetMatchCnt()->pGpObj, profileId) || DWCi_GetFriendListIndex(profileId) == -1) {
                return 0xFF;
            }
        }
    }

    connectedNum = DWC_GetNumConnectionHost();
    maxNum = DWCi_GetMatchCnt()->qr2NumEntry + 1;
    if (maxNum == connectedNum) {
        DWCi_GetMatchCnt()->reservationDenyReason = DWC_MATCH_RESV_DENY_REASON_SV_FULL;
        result = 3;
    } else if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SEARCH_OWN) {
        result = 4;
    } else if (DWC_GetSuspendMatch() || DWCi_GetMatchCnt()->suspendRequestPending) {
        DWCi_GetMatchCnt()->reservationDenyReason = DENY_CLOSED;
        result = 3;
    } else if (connectionType != DWCi_GetMatchCnt()->topology) {
        result = 3;
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "*** my topology(%d) resv topology(%d).\n", DWCi_GetMatchCnt()->topology,
                    connectionType);
        DWCi_GetMatchCnt()->reservationDenyReason = DENY_CONDITION;
    } else if (DWCi_NodeInfoList_GetNodeInfoForProfileID(profileId) != NULL) {
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "*** pid(%u) has already been in list.\n", profileId);
        result = 0xFF;
    } else if ((DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_SV_WAITING &&
                DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_CL_SEARCH_HOST &&
                DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_CL_WAIT_RESV) ||
               (DWCi_GetMatchCnt()->qr2IP == 0 && DWCi_GetMatchCnt()->qr2Port == 0) || (qr2Ip == 0 && qr2Port == 0)) {
        if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SV_OWN_NN &&
            profileId == DWCi_GetMatchCnt()->qr2Reservation) {
            result = 0xFF;
        } else {
            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "please wait: qr2IP:%u qr2Port:%u qr2IPM:%u qr2PortM: %u\n", qr2Ip,
                       qr2Port,
                        DWCi_GetMatchCnt()->qr2IP, DWCi_GetMatchCnt()->qr2Port);
            result = 4;
        }
    } else if (DWCi_GetMatchCnt()->matchType != DWC_MATCH_TYPE_SC_SV && DWCi_GetMatchCnt()->reqProfileID != 0) {
        // two consoles that want to connect to each other
        if (profileId == DWCi_GetMatchCnt()->reqProfileID) {
            if (DWCi_GetMatchCnt()->profileID < profileId) {
                result = 2;
            } else {
                result = 0xFF;
            }
        } else {
            DWCi_GetMatchCnt()->reservationDenyReason = DENY_OTHER_HOST;
            result = 3;
        }
    } else {
        result = 2;
    }

    if (result == 2) {
        if (DWCi_GetMatchCnt()->reservationCallback != NULL &&
            !DWCi_GetMatchCnt()->reservationCallback(userData, DWCi_GetMatchCnt()->reservationParam)) {
            DWCi_GetMatchCnt()->reservationDenyReason = DENY_REJECTED;
            return 3;
        }
        if (DWCi_GetHostState() == DWC_MATCH_ROLE_NONE) {
            DWCi_SetupGameServer_InterChange(TRUE);
        }
    }
    return result;
}

static u8 DWCi_GetUnusedAID(void) {
    u8 aid;
    int i;

    if (DWCi_GetMatchCnt()->nodeList.count == DWC_MAX_CONNECTIONS) {
        return INVALID_AID;
    }

    for (aid = 0; aid < DWC_MAX_CONNECTIONS; aid++) {
        for (i = 0; i < DWCi_GetMatchCnt()->nodeList.count; i++) {
            if (aid == DWCi_GetMatchCnt()->nodeList.nodes[i].aid) {
                break;
            }
        }
        if (i == DWCi_GetMatchCnt()->nodeList.count) {
            return aid;
        }
    }
    return INVALID_AID;
}

int DWCi_ProcessResvOK(int profileId, u32 ip, u16 port) {
    if (DWCi_GetMatchCnt()->qr2IsReserved && profileId == DWCi_GetMatchCnt()->qr2Reservation) {
        return 0;
    }

    DWCi_GetMatchCnt()->qr2IsReserved = TRUE;
    DWCi_GetMatchCnt()->qr2Reservation = profileId;
    DWCi_GetMatchCnt()->cmdResendFlag = FALSE;
    DWCi_GetMatchCnt()->cmdTimeoutTime = 0;
    qr2_send_statechanged(DWCi_GetMatchCnt()->qr2Obj);
    DWCi_GetMatchCnt()->reqProfileID = 0;
    DWCi_GetMatchCnt()->serverNode.aid = DWCi_GetUnusedAID();

    if (!DWCi_GetMatchCnt()->meshConnecting) {
        u32 data[16];
        DWCNodeInfo* ownNode;
        int i;

        data[0] = DWCi_HtoLEl(DWCi_GetMatchCnt()->serverNode.profileID);
        data[1] = DWCi_HtoLEl(DWCi_GetMatchCnt()->serverNode.aid);
        ownNode = DWCi_GetLocalNode();
        for (i = 0; i < DWCi_GetMatchCnt()->nodeList.count; i++) {
            DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForIndex(i);

            if (ownNode->profileID != node->profileID) {
                int error = DWCi_SendMatchCommand(DWC_MATCH_COMMAND_NEW_PID_AID, node->profileID, node->publicIP,
                                                  node->publicPort, data, 2);

                if (error != DWC_ERROR_NONE) {
                    return error;
                }
            }
        }
    }
    return 0;
}

// Writes the reservation of this console. Returns the number of words.
static int DWCi_MakeReservationCommand(u32* data) {
    int dataNum = 0;
    DWCNodeInfo* ownNode = DWCi_GetLocalNode();

    data[dataNum++] = DWCi_HtoLEl(DWCi_GetMatchCnt()->qr2MatchType);
    data[dataNum++] = ownNode->publicIP;
    data[dataNum++] = DWCi_HtoLEl(ownNode->publicPort);
    data[dataNum++] = ownNode->privateIP;
    data[dataNum++] = DWCi_HtoLEl(ownNode->privatePort);
    data[dataNum++] = DWCi_HtoLEl(ownNode->hasPrivateAddress);
    data[dataNum++] = DWCi_HtoLEl(DWCi_GetMatchCnt()->groupReconnect);
    data[dataNum++] = DWCi_HtoLEl(DWCi_GetMatchCnt()->topology);
    data[dataNum++] = *(const u32*)DWCi_GetMatchCnt()->reservationData;
    DWCi_GetMatchCnt()->reservationRequestID = DWCi_GetMathRand32(0xFFFFFFFE) + 1;
    data[dataNum++] = DWCi_HtoLEl(DWCi_GetMatchCnt()->reservationRequestID);
    data[dataNum++] = DWCi_HtoLEl(DWCi_GetMatchCnt()->meshConnecting ? 1 : 0);
    return dataNum;
}

int DWCi_SendResvCommand(int profileId, BOOL isDelayed) {
    u32 data[16];
    u32 ip = 0;
    u16 port = 0;

    if (isDelayed || (DWCi_GetMatchCnt()->qr2IP == 0 && DWCi_GetMatchCnt()->qr2Port == 0)) {
        DWCi_GetMatchCnt()->cmdResendFlag = TRUE;
        DWCi_GetMatchCnt()->cmdResendTick = DWCi_Np_GetTick();
        DWCi_GetMatchCnt()->reqProfileID = 0;
        if (!isDelayed) {
            DWC_Printf(DWC_REPORTFLAG_DEBUG, "Delay ResvCommand - qr2IP & qr2Port = 0.\n");
        }
        return 0;
    }

    if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_ANYBODY) {
        ip = DWCi_GetMatchCnt()->serverNode.publicIP;
        port = DWCi_GetMatchCnt()->serverNode.publicPort;
        DWCi_GetMatchCnt()->reqProfileID = profileId;
    } else {
        DWCi_GetMatchCnt()->reqProfileID = profileId;
        if (!gpIsBuddy(DWCi_GetMatchCnt()->pGpObj, profileId)) {
            ip = DWCi_GetMatchCnt()->serverNode.publicIP;
            port = DWCi_GetMatchCnt()->serverNode.publicPort;
        }
    }

    if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_CL ||
        (DWCi_GetMatchCnt()->groupReconnect && gpIsBuddy(DWCi_GetMatchCnt()->pGpObj, profileId))) {
        DWCi_GetMatchCnt()->serverReservationRetryLimit = 0;
        DWCi_GetMatchCnt()->cmdTimeoutTime = 30000;
    } else {
        DWCi_GetMatchCnt()->serverReservationRetryLimit = 5;
        DWCi_GetMatchCnt()->cmdTimeoutTime = 12000;
    }
    DWCi_GetMatchCnt()->cmdTimeoutStartTick = DWCi_Np_GetTick();
    DWCi_GetMatchCnt()->cmdResendFlag = FALSE;

    return DWCi_SendMatchCommand(DWC_MATCH_COMMAND_RESERVATION, profileId, ip, port, data,
                                 DWCi_MakeReservationCommand(data));
}

int DWCi_SendResvCommandToFriend(BOOL isDelayed, BOOL keepIndex, int lastProfileId) {
    int profileId;
    int i;
    BOOL isFound = FALSE;

    if (!keepIndex) {
        DWCi_GetMatchCnt()->friendCount++;
        DWCi_GetMatchCnt()->friendCount = DWCi_GetMatchCnt()->friendCount % DWCi_GetMatchCnt()->friendIdxListLen;
    }

    DWCi_GetMatchCnt()->matchType = DWC_MATCH_TYPE_SC_CL;
    i = 0;
    while (i < DWCi_GetMatchCnt()->friendIdxListLen) {
        profileId = DWC_GetGsProfileId(DWCi_GetUserData(),
                                &DWCi_GetMatchCnt()->friendList[DWCi_GetMatchCnt()->friendIdxList[DWCi_GetMatchCnt()->friendCount]]);
        if (profileId != 0 && profileId != -1 &&
            DWCi_Acc_IsValidFriendData(&DWCi_GetMatchCnt()->friendList[DWCi_GetMatchCnt()->friendIdxList[DWCi_GetMatchCnt()->friendCount]]) &&
            DWCi_NodeInfoList_GetNodeInfoForProfileID(profileId) == NULL) {
            GPBuddyStatus status;
            int index;
            GPResult result;

            result = gpGetBuddyIndex(DWCi_GetMatchCnt()->pGpObj, profileId, &index);
            result |= gpGetBuddyStatus(DWCi_GetMatchCnt()->pGpObj, index, &status);
            if (DWCi_IsLockedBuddyStatus(&status)) {
                DWC_Printf(DWC_REPORTFLAG_DEBUG, "this buddy is locked. search next buddy...\n");
            } else if (result == GP_NO_ERROR && status.status == DWC_STATUS_MATCH_FRIEND) {
                isFound = TRUE;
                break;
            }
        }
        i++;
        DWCi_GetMatchCnt()->friendCount = (DWCi_GetMatchCnt()->friendCount + i) % DWCi_GetMatchCnt()->friendIdxListLen;
    }

    if (isFound) {
        if (profileId == lastProfileId) {
            isDelayed = TRUE;
        }
        memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
        DWCi_GetMatchCnt()->serverNode.aid = INVALID_AID;
        DWCi_GetMatchCnt()->serverNode.profileID = profileId;
        return DWCi_SendResvCommand(profileId, isDelayed);
    }

    DWCi_GetMatchCnt()->cmdTimeoutTime = 3000;
    DWCi_GetMatchCnt()->cmdTimeoutStartTick = DWCi_Np_GetTick();
    DWCi_GetMatchCnt()->cmdResendFlag = FALSE;
    return 0;
}

BOOL DWCi_RetryReserving(int lastProfileId) {
    DWCi_GetMatchCnt()->reqProfileID = 0;
    DWCi_GetMatchCnt()->resvWaitCount = 0;
    DWCi_GetMatchCnt()->cmdTimeoutStartTick = DWCi_Np_GetTick();
    memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));

    if (DWCi_GetMatchCnt()->groupReconnect) {
        DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_SEARCH_GROUPID_HOST);
        if (DWCi_HandleSBError(DWCi_SBUpdateAsync(0))) {
            return FALSE;
        }
    } else if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_ANYBODY) {
        DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_SEARCH_HOST);
        if (lastProfileId != 0) {
            DWCi_GetMatchCnt()->sbUpdateFlag = TRUE;
            DWCi_GetMatchCnt()->sbUpdateTick = DWCi_Np_GetTick();
        } else if (DWCi_HandleSBError(DWCi_SBUpdateAsync(0))) {
            return FALSE;
        }
    } else if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_FRIEND) {
        if (DWCi_HandleMatchCommandError(DWCi_SendResvCommandToFriend(TRUE, FALSE, lastProfileId))) {
            return FALSE;
        }
    } else if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_CL) {
        DWCi_StopMatching(DWC_ERROR_NETWORK, DWC_ECODE_SEQ_MATCH + DWC_ECODE_TYPE_OTHER);
        return FALSE;
    }
    return TRUE;
}

static void DWCi_CancelMatchNegotiation(void) {
    if (DWCi_GetMatchCnt()->nnInfo.cookie != 0) {
        NNCancel(DWCi_GetMatchCnt()->nnInfo.cookie);
        DWCi_GetMatchCnt()->nnInfo.cookie = 0;
    }
}

// type: number of the message in the handshake
static BOOL DWCi_SendCancelMatchSynCommand(int profileId, u8 command) {
    u32 data;
    int dataNum;
    DWCNodeInfo* node;

    DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "Sent CANCEL SYN %d command to %u.\n", command - DWC_MATCH_COMMAND_CANCEL_SYN,
               profileId);
    if (command == DWC_MATCH_COMMAND_CANCEL_SYN) {
        data = DWCi_HtoLEl(DWCi_GetMatchCnt()->cbEventPid);
        dataNum = 1;
    } else {
        dataNum = 0;
    }

    node = DWCi_NodeInfoList_GetNodeInfoForProfileID(profileId);
    if (node == NULL) {
        DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "DWCi_NodeInfoList_GetNodeInfoForProfileID is NULL\n");
        return FALSE;
    }
    if (DWCi_HandleMatchCommandError(DWCi_SendMatchCommand(command, profileId, node->publicIP, node->publicPort, &data,
                                                           dataNum))) {
        return FALSE;
    }

    DWCi_GetMatchCnt()->lastCancelSynSent = DWCi_Np_GetTick();
    return TRUE;
}

// TRUE if there was a connection
static BOOL DWCi_CloseCancelHostAsync(int profileId) {
    GT2Connection* connection;

    DWCi_GetMatchCnt()->cbEventPid = profileId;
    connection = DWCi_GetGT2ConnectionByProfileID(profileId, FALSE);
    if (connection != NULL) {
        DWCi_GetMatchCnt()->closeState = TRUE;
        gt2CloseConnectionHard(*connection);
        DWCi_GetMatchCnt()->closeState = FALSE;
        DWCi_NodeInfoList_RemoveProfileID(profileId);
        return TRUE;
    }
    DWCi_NodeInfoList_RemoveProfileID(profileId);
    return FALSE;
}

BOOL DWCi_CancelPreConnectedServerProcessWithResetLevel(int profileId, int level) {
    if (DWCi_GetMatchCnt()->serverNode.profileID != 0) {
        memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
    }
    DWCi_GetMatchCnt()->cmdCnt.command = DWC_MATCH_COMMAND_DUMMY;
    DWCi_CancelMatchNegotiation();
    DWCi_GetMatchCnt()->reqProfileID = 0;

    if (DWCi_GetHostState() == DWC_MATCH_ROLE_SERVER) {
        int i;

        DWC_Printf(DWC_REPORTFLAG_DEBUG, "DWCi_CancelPreConnectedServerProcess : server\n");
        DWCi_GetMatchCnt()->qr2IsReserved = FALSE;
        DWCi_GetMatchCnt()->qr2Reservation = 0;
        DWCi_SetMatchStatus(DWC_MATCH_STATE_SV_CANCEL_SYN);
        DWCi_GetMatchCnt()->cancelSynAckBit = 0;
        DWCi_GetMatchCnt()->cancelBaseLatency = 0;
        DWCi_CloseCancelHostAsync(profileId);
        for (i = 1; i < DWCi_GetMatchCnt()->nodeList.count; i++) {
            if (!DWCi_SendCancelMatchSynCommand(DWCi_NodeInfoList_GetNodeInfoForIndex(i)->profileID,
                                                DWC_MATCH_COMMAND_CANCEL_SYN)) {
                return FALSE;
            }
        }
        if (DWCi_GetMatchCnt()->nodeList.count == 1) {
            DWCi_RestartFromCancel(level);
        }
    } else {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "DWCi_CancelPreConnectedServerProcess : client\n");
        DWCi_StopMeshMaking();
    }
    return TRUE;
}

static void DWCi_RestartFromTimeout(void) {
    if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_SV ||
        DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_CL) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "DWCi_RestartFromTimeout() shouldn't be called.\n");
        return;
    }
    DWCi_CloseAllConnectionsByTimeout();
    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Closed all connections and restart matching.\n");
    DWCi_RestartFromCancel(DWC_MATCH_RESET_RESTART);
}

BOOL DWCi_CancelPreConnectedClientProcess(int profileId) {
    BOOL result = TRUE;

    if (DWCi_GetMatchCnt()->groupReconnect || DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_CL) {
        if (DWCi_GetMatchCnt()->nodeList.count > 1) {
            DWCi_CloseAllConnectionsByTimeout();
        }
        if (DWCi_GetMatchCnt()->groupReconnect) {
            DWCi_StopMatching(25, -80432);
        } else {
            DWCi_StopMatching(25, DWC_ECODE_SEQ_MATCH + DWC_ECODE_TYPE_SC_CL_FAIL);
        }
        return FALSE;
    }

    if (DWCi_StopMeshMaking() == TRUE) {
        return TRUE;
    }
    if (DWCi_GetMatchCnt()->newClientNode.profileID != 0) {
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Clear temp new client info.\n");
        DWCi_GetMatchCnt()->newClientNode.profileID = 0;
    }
    DWCi_CancelMatchNegotiation();

    if ((DWCi_GetMatchCnt()->topology == 2 && DWCi_GetMatchCnt()->clientLinkPending) ||
        (DWCi_GetMatchCnt()->serverNode.profileID != 0 &&
         DWCi_GetGT2ConnectionByProfileID(DWCi_GetMatchCnt()->serverNode.profileID, TRUE) != NULL) ||
        DWCi_GetMatchCnt()->nodeList.count > 1) {
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Close all connection and restart matching.\n");
        DWCi_RestartFromTimeout();
    } else {
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Cancel and restart client process.\n");
        DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAIT_RESV);
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Cancel and retry to reserve.\n");
        result = DWCi_RetryReserving(0);
    }
    return result;
}

void DWCi_PostProcessConnection(DWCPostProcessConnection type) {
    switch (type) {
        case DWC_PP_CONNECTION_SV_CONNECT:
            if (DWCi_GetMatchCnt()->topology == 2) {
                DWCi_PostProcessSVConnectionFullmesh();
            } else {
                DWCi_PostProcessSVConnectionHybrid();
            }
            break;
        case DWC_PP_CONNECTION_CL_GT2_CONNECT:
            DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAITING);
            if (DWCi_GetMatchCnt()->matchType == DWC_MATCH_TYPE_SC_CL) {
                DWCi_GetMatchCnt()->cbEventPid = DWCi_GetMatchCnt()->serverNode.profileID;
            }
            break;
        case DWC_PP_CONNECTION_CL_GT2_ACCEPT:
            DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAITING);
            if (DWCi_StopMeshMaking() == TRUE) {
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Mesh create completed.\n");
                DWCi_GetMatchCnt()->meshState = DWC_MATCH_STATE_INIT;
                memset(&DWCi_GetMatchCnt()->meshNode, 0, sizeof(DWCi_GetMatchCnt()->meshNode));
                break;
            }
            DWCi_SetHostState(DWC_MATCH_ROLE_CLIENT);
            DWCi_GetMatchCnt()->matchType = DWC_MATCH_TYPE_SC_CL;
            if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_ANYBODY ||
                DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_FRIEND) {
                DWCi_GetMatchCnt()->qr2IsReserved = TRUE;
                DWCi_GetMatchCnt()->qr2Reservation = DWCi_GetMatchCnt()->profileID;
            }
            DWCi_GetMatchCnt()->clWaitTimeoutCount = 0;
            DWCi_GetMatchCnt()->clWaitTime = DWCi_Np_GetTick();
            if (DWCi_GetMatchCnt()->topology == 2) {
                if (DWCi_GetMatchCnt()->newClientNode.profileID != 0) {
                    u32 profileId = DWCi_LEtoHl(DWCi_GetMatchCnt()->serverNode.profileID);
                    int error;

                    DWCi_PrependNode(&DWCi_GetMatchCnt()->serverNode);
                    DWCi_GetMatchCnt()->serverNode = DWCi_GetMatchCnt()->newClientNode;
                    error = DWCi_SendMatchCommand(DWC_MATCH_COMMAND_LINK_CLS_SUC,
                                                  DWCi_GetMatchCnt()->serverNode.profileID,
                                                      DWCi_GetMatchCnt()->serverNode.publicIP,
                                        DWCi_GetMatchCnt()->serverNode.publicPort, &profileId, 1);
                    memset(&DWCi_GetMatchCnt()->newClientNode, 0, sizeof(DWCi_GetMatchCnt()->newClientNode));
                    if (DWCi_HandleMatchCommandError(error)) {
                        return;
                    }
                }
                DWCi_GetMatchCnt()->clientLinkPending = TRUE;
            }
            break;
        case DWC_PP_CONNECTION_SYN_FINISH:
            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Accepted connectionCompleted matching!\n");
            DWCi_GetMatchCnt()->matchingComplete = TRUE;
            DWCi_GetMatchCnt()->nnFailureCount = 0;
            if (DWCi_GetMatchCnt()->topology == 2) {
                DWCi_CommitConnectedNode();
                DWCi_GetMatchCnt()->clientLinkPending = FALSE;
            } else {
                DWCi_CommitConnectedNode();
            }
            DWCi_GetMatchCnt()->groupReconnect = FALSE;
            qr2_send_statechanged(DWCi_GetMatchCnt()->qr2Obj);
            DWCi_GetMatchCnt()->matchedCallback(0, FALSE, DWCi_GetMatchCnt()->cbEventPid == 0 ? TRUE : FALSE, FALSE,
                                       DWCi_GetFriendListIndex(DWCi_GetMatchCnt()->cbEventPid),
                                           DWCi_GetMatchCnt()->matchedParam);
            if (DWCi_GetMatchCnt()->matchType == DWC_MATCH_TYPE_SC_SV) {
                if (DWCi_HandleGPError(DWCi_GPSetServerStatus(DWC_GP_STATUS_NO_CHANGE))) {
                    return;
                }
                DWCi_SetMatchStatus(DWC_MATCH_STATE_SV_WAITING);
            } else {
                DWCi_GPSetServerStatus(DWC_STATUS_PLAYING);
                DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAITING);
            }
            DWCi_GetMatchCnt()->cbEventPid = 0;
            DWCi_GetMatchCnt()->cancelState = FALSE;
            DWCi_ResetNodePacketReceiveTicks();
            break;
    }

    if (DWCi_GetMatchCnt()->sbObj != NULL) {
        ServerBrowserClear(DWCi_GetMatchCnt()->sbObj);
        DWCi_GetMatchCnt()->sbUpdateRequestTick = 0;
    }
}

void DWCi_CommitConnectedNode(void) {
    if (DWCi_GetMatchCnt()->matchType == DWC_MATCH_TYPE_SC_SV) {
        if (DWCi_GetMatchCnt()->serverNode.profileID != 0) {
            DWCi_AppendNode(&DWCi_GetMatchCnt()->serverNode);
            memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
        }
    } else if (DWCi_GetMatchCnt()->nodeList.count == 1) {
        DWCi_PrependNode(&DWCi_GetMatchCnt()->serverNode);
        memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
    } else if (DWCi_GetMatchCnt()->newClientNode.profileID != 0) {
        DWCNodeInfo* nextNode = &DWCi_GetMatchCnt()->newClientNode;
        DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForProfileID(nextNode->profileID);

        if (node != NULL) {
            DWC_Printf(DWC_REPORTFLAG_DEBUG, "*** WARNING *** pid(%u) aid(%d) is in list..close\n", node->profileID,
                       node->aid);
            DWCi_CloseConnectionHard(node->aid);
        }
        node = DWCi_NodeInfoList_GetNodeInfoForAID(nextNode->aid);
        if (node != NULL) {
            DWC_Printf(DWC_REPORTFLAG_DEBUG, "*** WARNING *** pid(%u) aid(%d) is in list..close\n", node->profileID,
                       node->aid);
            DWCi_CloseConnectionHard(node->aid);
        }
        DWCi_AppendNode(nextNode);
        nextNode->profileID = 0;
    }
}

BOOL DWCi_PostProcessSVConnectionHybrid(void) {
    BOOL result = FALSE;
    int i;

    if (DWCi_GetMatchCnt()->meshConnecting || DWCi_GetMatchCnt()->meshState == DWC_MATCH_STATE_SV_OWN_GT2) {
        DWCi_GetMatchCnt()->qr2IsReserved = FALSE;
        DWCi_GetMatchCnt()->qr2Reservation = 0;
        DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAITING);
        DWCi_StopMeshMaking();
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Mesh create completed.\n");
        return FALSE;
    }

    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Tell new client completion of matching.\n");
    DWCi_GetMatchCnt()->qr2IsReserved = FALSE;
    DWCi_GetMatchCnt()->qr2Reservation = 0;
    if (!DWCi_GetMatchCnt()->matchingComplete && DWCi_GetMatchCnt()->nodeList.count == 1) {
        DWCi_GetMatchCnt()->lastServerPollTick = DWCi_Np_GetTick();
    }
    qr2_send_statechanged(DWCi_GetMatchCnt()->qr2Obj);
    if (DWCi_GetMatchCnt()->matchType == DWC_MATCH_TYPE_SC_SV) {
        DWCi_GetMatchCnt()->cbEventPid = DWCi_GetMatchCnt()->serverNode.profileID;
    }
    DWCi_SetMatchStatus(DWC_MATCH_STATE_SV_SYN);
    DWCi_GetMatchCnt()->synAckBit = 0;
    for (i = 1; i < DWCi_GetMatchCnt()->nodeList.count; i++) {
        DWCi_SendMatchSynPacket(DWCi_NodeInfoList_GetNodeInfoForIndex(i)->aid, DWC_SEND_TYPE_MATCH_SYN);
    }
    DWCi_SendMatchSynPacket(DWCi_GetMatchCnt()->serverNode.aid, DWC_SEND_TYPE_MATCH_SYN);
    if (DWCi_GetMatchCnt()->matchType != DWC_MATCH_TYPE_SC_SV) {
        result = TRUE;
    }
    return result;
}

BOOL DWCi_PostProcessSVConnectionFullmesh(void) {
    u32 data[16];
    DWCNodeInfo newNode = DWCi_GetMatchCnt()->serverNode;
    DWCNodeInfo* node;
    u8 index;
    int dataNum = 0;
    int nodeNum = DWCi_GetMatchCnt()->nodeList.count;

    if (DWCi_GetMatchCnt()->clLinkProgress < nodeNum - 1) {
        index = nodeNum - 1 - DWCi_GetMatchCnt()->clLinkProgress;
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Send client-client link request(%d).\n", index);
        DWCi_SetMatchStatus(DWC_MATCH_STATE_SV_WAIT_CL_LINK);
        node = DWCi_NodeInfoList_GetNodeInfoForIndex(index);
        data[dataNum++] = DWCi_HtoLEl(node->profileID);
        data[dataNum++] = DWCi_HtoLEl(index);
        data[dataNum++] = DWCi_HtoLEl(node->aid);
        data[dataNum++] = node->publicIP;
        data[dataNum++] = DWCi_HtoLEl(node->publicPort);
        data[dataNum++] = node->privateIP;
        data[dataNum++] = DWCi_HtoLEl(node->privatePort);
        data[dataNum++] = DWCi_HtoLEl(node->hasPrivateAddress);
        data[dataNum++] = *(const u32*)node->reservationData;
    } else {
        DWCi_GetMatchCnt()->clLinkProgress = 0;
        return DWCi_PostProcessSVConnectionHybrid();
    }

    if (DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_SV_SYN) {
        if (DWCi_HandleMatchCommandError(DWCi_SendMatchCommand(DWC_MATCH_COMMAND_LINK_CLS_REQ, newNode.profileID,
                                                               newNode.publicIP,
                                         newNode.publicPort, data, dataNum))) {
            return FALSE;
        }
        node = DWCi_NodeInfoList_GetNodeInfoForIndex(index);
        dataNum = 0;
        data[dataNum++] = DWCi_HtoLEl(newNode.profileID);
        data[dataNum++] = DWCi_HtoLEl(newNode.aid);
        if (DWCi_HandleMatchCommandError(
                DWCi_SendMatchCommand(DWC_MATCH_COMMAND_LINK_CLS_REP, node->profileID, node->publicIP, node->publicPort,
                                      data, dataNum))) {
            return FALSE;
        }
        DWCi_GetMatchCnt()->cmdCnt.count = 0;
    }
    return FALSE;
}

static int DWCi_CancelReservation(void) {
    int error;

    if (DWCi_GetMatchCnt()->serverNode.profileID == 0) {
        return 0;
    }
    error = DWCi_SendMatchCommand(DWC_MATCH_COMMAND_RESV_CANCEL, DWCi_GetMatchCnt()->serverNode.profileID,
                                  DWCi_GetMatchCnt()->serverNode.publicIP,
                        DWCi_GetMatchCnt()->serverNode.publicPort, NULL, 0);
    DWCi_GetMatchCnt()->reqProfileID = 0;
    return error;
}

// Tells the console that got the reservation of this server.
static int DWCi_InvalidateReservation(void) {
    u32 data = 0;
    int error = DWC_ERROR_NONE;

    if (DWCi_GetMatchCnt()->qr2IsReserved && DWCi_GetMatchCnt()->qr2Reservation != 0 &&
        DWCi_GetMatchCnt()->qr2Reservation != DWCi_GetMatchCnt()->profileID) {
        error = DWCi_SendMatchCommand(DWC_MATCH_COMMAND_CANCEL, DWCi_GetMatchCnt()->qr2Reservation,
                                      DWCi_GetMatchCnt()->serverNode.publicIP,
                            DWCi_GetMatchCnt()->serverNode.publicPort, &data, 1);
        DWCi_GetMatchCnt()->qr2IsReserved = FALSE;
        DWCi_GetMatchCnt()->qr2Reservation = 0;
        memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
    }
    return error;
}

static void DWCi_FinishCancelMatching(void) {
    if (DWCi_HandleGPError(DWCi_GPSetServerStatus(DWC_STATUS_ONLINE))) {
        return;
    }

    DWCi_CloseMatch();
    DWCi_GetMatchCnt()->matchedCallback(0, TRUE, DWCi_GetMatchCnt()->cbEventPid == 0 ? TRUE : FALSE,
                               DWCi_GetMatchCnt()->cbEventPid != 0 ? TRUE
                                   : DWCi_GetMatchCnt()->matchType == DWC_MATCH_TYPE_SC_SV,
                               DWCi_GetFriendListIndex(DWCi_GetMatchCnt()->cbEventPid),
                                   DWCi_GetMatchCnt()->matchedParam);
    DWCi_GetMatchCnt()->cancelState = FALSE;
}

void DWCi_DoCancelMatch(void) {
    BOOL isConnected;

    DWC_Printf(DWC_REPORTFLAG_DEBUG, "CANCEL! state %d, numHost=%d.\n", DWCi_GetMatchCnt()->state,
               DWCi_GetMatchCnt()->nodeList.count);
    DWCi_GetMatchCnt()->cbEventPid = 0;
    if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SEARCH_OWN) {
        DWCi_FinishCancelMatching();
        return;
    }

    isConnected = DWCi_GT2GetConnectionListIdx() != 0;
    DWCi_GetMatchCnt()->cancelState = TRUE;
    if (DWCi_GetMatchCnt()->matchType == DWC_MATCH_TYPE_SC_CL) {
        DWCi_CancelMatchNegotiation();
        DWCi_GetMatchCnt()->cancelState = TRUE;
        if (isConnected) {
            gt2CloseAllConnectionsHard(*DWCi_GetMatchCnt()->pGt2Socket);
        } else if (DWCi_HandleMatchCommandError(DWCi_CancelReservation())) {
            return;
        }
        DWCi_FinishCancelMatching();
        return;
    }

    if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_WAIT_RESV ||
        DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_SEARCH_EVAL_HOST ||
        DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_NN || DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_GT2 ||
        DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SV_OWN_NN ||
            DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SV_OWN_GT2) {
        if (DWCi_GetMatchCnt()->reqProfileID != 0) {
            if (DWCi_HandleMatchCommandError(DWCi_CancelReservation())) {
                return;
            }
        }
        if (DWCi_HandleMatchCommandError(DWCi_InvalidateReservation())) {
            return;
        }
    }

    DWCi_CancelMatchNegotiation();
    if (isConnected) {
        DWCi_GetMatchCnt()->cancelState = TRUE;
        gt2CloseAllConnectionsHard(*DWCi_GetMatchCnt()->pGt2Socket);
    }
    DWCi_FinishCancelMatching();
}

void DWCi_RestartFromCancel(DWCMatchResetLevel level) {
    if (level == DWC_MATCH_RESET_ALL) {
        DWCi_FinishCancelMatching();
        return;
    }

    DWCi_ResetMatchParam(level);
    if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_SV ||
        DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_CL) {
        DWCi_GetMatchCnt()->matchedCallback(0, TRUE, DWCi_GetMatchCnt()->cbEventPid == 0 ? TRUE : FALSE, FALSE,
                                   DWCi_GetFriendListIndex(DWCi_GetMatchCnt()->cbEventPid),
                                       DWCi_GetMatchCnt()->matchedParam);
    } else if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_ANYBODY) {
        if (DWCi_GetMatchCnt()->matchingComplete) {
            DWCi_GetMatchCnt()->matchedCallback(0, TRUE, DWCi_GetMatchCnt()->cbEventPid == 0 ? TRUE : FALSE, FALSE,
                                       DWCi_GetFriendListIndex(DWCi_GetMatchCnt()->cbEventPid),
                                           DWCi_GetMatchCnt()->matchedParam);
        }
        if (level == DWC_MATCH_RESET_RESTART) {
            DWCi_SetHostState(DWC_MATCH_ROLE_NONE);
            DWCi_SetMatchStatus(DWC_MATCH_STATE_SEARCH_OWN);
            if (DWCi_HandleSBError(DWCi_SBUpdateAsync(DWCi_GetMatchCnt()->profileID))) {
                return;
            }
        }
    } else if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_FRIEND) {
        if (DWCi_GetMatchCnt()->matchingComplete) {
            DWCi_GetMatchCnt()->matchedCallback(0, TRUE, DWCi_GetMatchCnt()->cbEventPid == 0 ? TRUE : FALSE, FALSE,
                                       DWCi_GetFriendListIndex(DWCi_GetMatchCnt()->cbEventPid),
                                           DWCi_GetMatchCnt()->matchedParam);
        }
        if (level == DWC_MATCH_RESET_RESTART) {
            DWCi_SetHostState(DWC_MATCH_ROLE_NONE);
            DWCi_GetMatchCnt()->groupReconnect = FALSE;
            DWCi_SetMatchStatus(DWC_MATCH_STATE_SEARCH_OWN);
            if (DWCi_HandleSBError(DWCi_SBUpdateAsync(DWCi_GetMatchCnt()->profileID))) {
                return;
            }
        }
    } else {
        DWC_Printf(DWC_REPORTFLAG_ERROR, "ERROR - DWCi_RestartFromCancel : matchType %d, level %d\n",
                   DWCi_GetMatchCnt()->matchType, level);
    }
}

static u8 DWCi_GetNodeAIDFromProfileID(int profileId) {
    DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForProfileID(profileId);

    if (node == NULL) {
        return INVALID_AID;
    }
    return node->aid;
}

// Closes the connections to all consoles that are not in the bitmap.
BOOL DWCi_CloseShutdownClientSC(u32 bitmap) {
    u32 deadProfileIds[DWC_MAX_CONNECTIONS];
    int profileIds[DWC_MAX_CONNECTIONS];
    int deadNum = 0;
    int num = 0;
    BOOL isNewNodeDead = FALSE;
    BOOL result = TRUE;
    int i;

    for (i = 1; i < DWCi_GetMatchCnt()->nodeList.count; i++) {
        DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForIndex(i);

        if (node != NULL) {
            if (bitmap & (1 << node->aid)) {
                profileIds[num] = node->profileID;
                num++;
            } else {
                deadProfileIds[deadNum] = DWCi_LEtoHl(node->profileID);
                deadNum++;
            }
        }
    }
    if (DWCi_GetMatchCnt()->serverNode.profileID != 0) {
        if (bitmap & (1 << DWCi_GetMatchCnt()->serverNode.aid)) {
            profileIds[num] = DWCi_GetMatchCnt()->serverNode.profileID;
            num++;
        } else {
            isNewNodeDead = TRUE;
            deadProfileIds[deadNum] = DWCi_LEtoHl(DWCi_GetMatchCnt()->serverNode.profileID);
            deadNum++;
        }
    }

    for (i = 0; i < num; i++) {
        DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForProfileID(profileIds[i]);

        if (DWCi_GetMatchCnt()->serverNode.profileID != 0 && node == NULL &&
            profileIds[i] == DWCi_GetMatchCnt()->serverNode.profileID) {
            node = &DWCi_GetMatchCnt()->serverNode;
        }
        if (node != NULL &&
            DWCi_HandleMatchCommandError(DWCi_SendMatchCommand(DWC_MATCH_COMMAND_SC_CLOSE_CL, profileIds[i],
                                                               node->publicIP,
                                                         node->publicPort, deadProfileIds, deadNum))) {
            result = FALSE;
        }
    }

    DWCi_GetMatchCnt()->closeState = TRUE;
    if (isNewNodeDead) {
        DWCi_CloseConnectionHard(DWCi_GetMatchCnt()->serverNode.aid);
        memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
    }
    for (i = 0; i < deadNum; i++) {
        u8 aid = DWCi_GetNodeAIDFromProfileID(DWCi_LEtoHl(deadProfileIds[i]));

        if (aid != INVALID_AID) {
            DWCi_CloseConnectionHard(aid);
        }
    }
    DWCi_GetMatchCnt()->closeState = FALSE;
    return result;
}

// Writes a console from data[index] on. Returns the index behind it.
static int DWCi_WriteNodePacket(u32* data, int index, const DWCNodeInfo* node) {
    data[index++] = DWCi_HtoLEl((node->hasPrivateAddress << 16) | node->aid);
    data[index++] = DWCi_HtoLEl(node->profileID);
    data[index++] = node->publicIP;
    data[index++] = node->privateIP;
    data[index++] = DWCi_HtoLEl((node->publicPort << 16) | node->privatePort);
    data[index++] = *(const u32*)node->reservationData;
    return index;
}

void DWCi_SendMatchSynPacket(u8 aid, u16 type) {
    u8 buffer[2 * sizeof(u32)];
    int size = sizeof(u32);
    u8* packet = buffer;

    DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "Sent SYN %d packet to aid %d.\n", type - DWC_SEND_TYPE_MATCH_SYN, aid);
    switch (type) {
        case DWC_SEND_TYPE_MATCH_SYN:
            if (DWCi_GetMatchCnt()->serverNode.profileID != 0 && aid == DWCi_GetMatchCnt()->serverNode.aid) {
                *(u32*)packet = DWCi_HtoLEl(1);
            } else {
                u32* data;

                size = 7 * sizeof(u32);
                data = DWC_Alloc(DWC_ALLOCTYPE_BASE, size);
                if (data == NULL) {
                    return;
                }
                data[0] = DWCi_HtoLEl(0);
                packet = (u8*)data;
                DWCi_WriteNodePacket(data, 1, &DWCi_GetMatchCnt()->serverNode);
            }
            break;
        case DWC_SEND_TYPE_MATCH_SYN_ACK:
            packet[0] = DWCi_GetMatchCnt()->baseLatency;
            packet[1] = (DWCi_GetMatchCnt()->baseLatency >> 8) & 0xFF;
            break;
        case DWC_SEND_TYPE_MATCH_ACK:
            if (DWCi_GetMatchCnt()->serverNode.profileID != 0 && aid == DWCi_GetMatchCnt()->serverNode.aid) {
                int num;

                if (DWCi_GetMatchCnt()->topology == 2) {
                    num = 0;
                } else {
                    num = DWCi_GetMatchCnt()->nodeList.count - 1;
                }

                if (num == 0) {
                    packet[0] = 0;
                    packet[1] = 0;
                    packet[2] = 0;
                    packet[3] = 0;
                    size = 2 * sizeof(u32);
                    ((u32*)packet)[1] = DWCi_HtoLEl(DWCi_GetMatchCnt()->serverPollingUID);
                } else {
                    u32* data;
                    u8 i;
                    int index;

                    size = num * (6 * sizeof(u32)) + 2 * sizeof(u32);
                    data = DWC_Alloc(DWC_ALLOCTYPE_BASE, size);
                    if (data == NULL) {
                        return;
                    }
                    data[0] = DWCi_HtoLEl(num);
                    index = 1;
                    for (i = 0; i < num; i++) {
                        const DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForIndex(i + 1);

                        data[index++] = DWCi_HtoLEl((node->hasPrivateAddress << 16) | node->aid);
                        data[index++] = DWCi_HtoLEl(node->profileID);
                        data[index++] = node->publicIP;
                        data[index++] = node->privateIP;
                        data[index++] = DWCi_HtoLEl((node->publicPort << 16) | node->privatePort);
                        data[index++] = *(const u32*)node->reservationData;
                    }
                    packet = (u8*)data;
                    data[index] = DWCi_HtoLEl(DWCi_GetMatchCnt()->serverPollingUID);
                }
            } else {
                packet[0] = 0;
                packet[1] = 0;
                packet[2] = 0;
                packet[3] = 0;
                size = 2 * sizeof(u32);
                ((u32*)packet)[1] = DWCi_HtoLEl(DWCi_GetMatchCnt()->serverPollingUID);
            }
            break;
    }

    DWCi_SendReliable(type, aid, packet, size);
    if (packet != buffer) {
        DWC_Free(DWC_ALLOCTYPE_BASE, packet, 0);
    }
    DWCi_GetMatchCnt()->lastSynSent = DWCi_Np_GetTick();
}

BOOL DWCi_ProcessMatchSynTimeout(void) {
    u64 time;
    int i;

    if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_SYN || DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SV_SYN ||
        DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SV_SYN_CLOSE_WAIT ||
            DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SV_SYN_WAIT) {
        time = DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->lastSynSent);
    } else {
        return TRUE;
    }

    switch (DWCi_GetMatchCnt()->state) {
        case DWC_MATCH_STATE_CL_SYN:
            if (time > DWCi_GetMatchCnt()->clWaitTime) {
                DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "Timeout: [SYN] Connection to server was shut down.\n");
                DWCi_GetMatchCnt()->newClientNode.profileID = 0;
                if (!DWCi_CancelPreConnectedClientProcess(DWCi_NodeInfoList_GetServerNodeInfo()->profileID)) {
                    return FALSE;
                }
            }
            break;
        case DWC_MATCH_STATE_SV_SYN:
            if (time > DWC_MATCH_SYN_ACK_WAIT_TIME) {
                DWCi_GetMatchCnt()->synResendCount++;
                if (DWCi_GetMatchCnt()->synResendCount > DWC_MATCH_CMD_RETRY_MAX) {
                    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Timeout: wait SYN-ACK (aidbitmap 0x%x). Restart matching.\n",
                                DWCi_GetMatchCnt()->synAckBit);
                    DWCi_GetMatchCnt()->synResendCount = 0;
                    DWCi_GetMatchCnt()->lastSynSent = DWCi_Np_GetTick();
                    if (DWCi_CloseShutdownClientSC(DWCi_GetMatchCnt()->synAckBit)) {
                        if (DWCi_GetMatchCnt()->nodeList.count > 1 || DWCi_GetMatchCnt()->serverNode.profileID != 0) {
                            DWC_Printf(DWC_REPORTFLAG_DEBUG, "DWCi_ServerSynTimeoutExec: Continue Syn exec.\n");
                            DWCi_GetMatchCnt()->lastSynSent = DWCi_Np_GetTick();
                            DWCi_SetMatchStatus(DWC_MATCH_STATE_SV_SYN_CLOSE_WAIT);
                        } else {
                            DWC_Printf(DWC_REPORTFLAG_DEBUG, "DWCi_ServerSynTimeoutExec: Restart match.\n");
                            DWCi_CancelPendingServer(DWCi_GetMatchCnt()->cbEventPid);
                        }
                    }
                } else {
                    DWCNodeInfo* node;

                    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "** Timeout: resent SYN-ACK...(%d/%d)\n",
                               DWCi_GetMatchCnt()->synResendCount, DWC_MATCH_CMD_RETRY_MAX);
                    for (i = 1; i < DWCi_GetMatchCnt()->nodeList.count; i++) {
                        node = DWCi_NodeInfoList_GetNodeInfoForIndex(i);
                        if (!(DWCi_GetMatchCnt()->synAckBit & (1 << node->aid))) {
                            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "resent SYN-ACK to aid(%d).\n", node->aid);
                            DWCi_SendMatchSynPacket(node->aid, DWC_SEND_TYPE_MATCH_SYN);
                        }
                    }
                    node = &DWCi_GetMatchCnt()->serverNode;
                    if (!(DWCi_GetMatchCnt()->synAckBit & (1 << node->aid))) {
                        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "resent SYN-ACK to aid(%d)(new client).\n", node->aid);
                        DWCi_SendMatchSynPacket(node->aid, DWC_SEND_TYPE_MATCH_SYN);
                    }
                }
            }
            break;
        case DWC_MATCH_STATE_SV_SYN_CLOSE_WAIT:
            if (time > 3000) {
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "DWC_MATCH_STATE_SV_SYN_CLOSE_WAIT: send ack command.\n");
                DWCi_SendTypeMatchAck();
            }
            break;
        case DWC_MATCH_STATE_SV_SYN_WAIT:
            if (time > DWCi_GetMatchCnt()->baseLatency) {
                DWCi_PostProcessConnection(DWC_PP_CONNECTION_SYN_FINISH);
            }
            break;
    }
    return TRUE;
}

BOOL DWCi_ProcessCancelMatchSynCommand(int profileId, int command, int clientProfileId) {
    DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "Received CANCEL SYN %d command from %u.\n",
               command - DWC_MATCH_COMMAND_CANCEL_SYN, profileId);
    if (DWC_GetState() != DWC_STATE_CONNECTED) {
        DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "Ignore delayed CANCEL SYN.\n");
        return TRUE;
    }

    switch (command) {
        case DWC_MATCH_COMMAND_CANCEL_SYN:
            if (DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_CL_CANCEL_SYN) {
                DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_CANCEL_SYN);
                DWCi_GetMatchCnt()->cbEventPid = clientProfileId;
                if (DWCi_GetMatchCnt()->newClientNode.profileID != 0) {
                    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Clear temp new client info.\n");
                    DWCi_GetMatchCnt()->newClientNode.profileID = 0;
                }
                memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
            }
            if (!DWCi_SendCancelMatchSynCommand(profileId, DWC_MATCH_COMMAND_CANCEL_SYN_ACK)) {
                return FALSE;
            }
            break;
        case DWC_MATCH_COMMAND_CANCEL_SYN_ACK:
            if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SV_CANCEL_SYN) {
                u64 time = DWCi_Np_GetTick();
                u32 bitmap;
                u8 aid;
                int i;

                time = DWCi_Np_TicksToMilliSeconds(time - DWCi_GetMatchCnt()->lastCancelSynSent) / 2;
                if (time > 300) {
                    u64 latency = time - 300;

                    if (latency > DWCi_GetMatchCnt()->cancelBaseLatency) {
                        DWCi_GetMatchCnt()->cancelBaseLatency = latency;
                    }
                }

                aid = DWCi_GetNodeAIDFromProfileID(profileId);
                if (aid != INVALID_AID) {
                    DWCi_GetMatchCnt()->cancelSynAckBit |= 1 << aid;
                }
                bitmap = DWCi_GetClientAIDBitmap(FALSE);
                if (bitmap == DWCi_GetMatchCnt()->cancelSynAckBit) {
                    for (i = 1; i < DWCi_GetMatchCnt()->nodeList.count; i++) {
                        if (!DWCi_SendCancelMatchSynCommand(DWCi_NodeInfoList_GetNodeInfoForIndex(i)->profileID,
                                                            DWC_MATCH_COMMAND_CANCEL_ACK)) {
                            return FALSE;
                        }
                    }
                    DWCi_SetMatchStatus(DWC_MATCH_STATE_SV_CANCEL_SYN_WAIT);
                    DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "Wait max latency %d msec.\n",
                               DWCi_GetMatchCnt()->cancelBaseLatency);
                }
            } else if (!DWCi_SendCancelMatchSynCommand(profileId, DWC_MATCH_COMMAND_CANCEL_ACK)) {
                return FALSE;
            }
            break;
        case DWC_MATCH_COMMAND_CANCEL_ACK:
            if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_CANCEL_SYN) {
                DWCi_RestartFromCancel(DWC_MATCH_RESET_CONTINUE);
            }
            break;
    }
    return TRUE;
}

BOOL DWCi_ProcessCancelMatchSynTimeout(void) {
    u64 time;
    int i;

    if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_CANCEL_SYN ||
        DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SV_CANCEL_SYN ||
        DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SV_CANCEL_SYN_WAIT) {
        time = DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->lastCancelSynSent);
    } else {
        return TRUE;
    }

    switch (DWCi_GetMatchCnt()->state) {
        case DWC_MATCH_STATE_CL_CANCEL_SYN:
            if (time > DWC_MATCH_CANCEL_SYN_ACK_WAIT_TIME) {
                if (!DWCi_SendCancelMatchSynCommand(DWCi_NodeInfoList_GetNodeInfoForIndex(0)->profileID,
                                                    DWC_MATCH_COMMAND_CANCEL_SYN_ACK)) {
                    return FALSE;
                }
            }
            break;
        case DWC_MATCH_STATE_SV_CANCEL_SYN:
            if (time > DWC_MATCH_CANCEL_SYN_ACK_WAIT_TIME) {
                DWCi_GetMatchCnt()->cancelSynResendCount++;
                if (DWCi_GetMatchCnt()->cancelSynResendCount > DWC_MATCH_CMD_RETRY_MAX) {
                    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Timeout: wait cancel SYN-ACK (aidbitmap 0x%x).\n",
                               DWCi_GetMatchCnt()->cancelSynAckBit);
                    if (!DWCi_CloseShutdownClientSC(DWCi_GetMatchCnt()->cancelSynAckBit)) {
                        return FALSE;
                    }
                    if (DWCi_GetMatchCnt()->nodeList.count > 1) {
                        DWCi_GetMatchCnt()->cancelSynResendCount = 0;
                        DWCi_GetMatchCnt()->lastCancelSynSent = DWCi_Np_GetTick();
                    } else {
                        DWCi_RestartFromCancel(DWC_MATCH_RESET_CONTINUE);
                    }
                } else {
                    for (i = 1; i < DWCi_GetMatchCnt()->nodeList.count; i++) {
                        DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForIndex(i);

                        if (!(DWCi_GetMatchCnt()->cancelSynAckBit & (1 << node->aid)) &&
                            !DWCi_SendCancelMatchSynCommand(node->profileID, DWC_MATCH_COMMAND_CANCEL_SYN)) {
                            return FALSE;
                        }
                    }
                }
            }
            break;
        case DWC_MATCH_STATE_SV_CANCEL_SYN_WAIT:
            if (time > DWCi_GetMatchCnt()->cancelBaseLatency) {
                DWCi_RestartFromCancel(DWC_MATCH_RESET_CONTINUE);
            }
            break;
    }
    return TRUE;
}

static GPResult DWCi_HandleGPError(GPResult result) {
    int code;
    DWCErrorType error;

    if (result == GP_NO_ERROR) {
        return 0;
    }

    DWC_Printf(DWC_REPORTFLAG_ERROR, "Match, GP error %d\n", result);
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
    DWCi_StopMatching(error, code + DWC_ECODE_SEQ_MATCH + DWC_ECODE_GS_GP);
    return result;
}

int DWCi_HandleSBError(int result) {
    int code;
    DWCErrorType error;

    if (result == sbe_noerror) {
        return 0;
    }

    DWC_Printf(DWC_REPORTFLAG_ERROR, "Match, SB error %d\n", result);
    switch (result) {
        case sbe_socketerror:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_SOCKET;
            break;
        case sbe_dnserror:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_DNS;
            break;
        case sbe_connecterror:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_SERVER;
            break;
        case sbe_dataerror:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_DATA;
            break;
        case sbe_allocerror:
            error = DWC_ERROR_FATAL;
            code = DWC_ECODE_TYPE_ALLOC;
            break;
        case sbe_paramerror:
            error = DWC_ERROR_FATAL;
            code = DWC_ECODE_TYPE_PARAM;
            break;
    }
    DWCi_StopMatching(error, code + DWC_ECODE_SEQ_MATCH + DWC_ECODE_GS_SB);
    return result;
}

int DWCi_HandleQR2Error(int result) {
    int code;
    DWCErrorType error;

    if (result == e_qrnoerror) {
        return 0;
    }

    DWC_Printf(DWC_REPORTFLAG_ERROR, "Match, QR2 error %d\n", result);
    switch (result) {
        case e_qrwsockerror:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_SOCKET;
            break;
        case e_qrbinderror:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_BIND;
            break;
        case e_qrdnserror:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_DNS;
            break;
        case e_qrconnerror:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_PEER;
            break;
        case e_qrnochallengeerror:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_SERVER;
            break;
    }

    switch (DWC_GetState()) {
        case 2:
            DWCi_StopLogin(error, code + DWC_ECODE_SEQ_LOGIN + DWC_ECODE_GS_QR2);
            break;
        case 4:
            DWCi_StopMatching(error, code + DWC_ECODE_SEQ_MATCH + DWC_ECODE_GS_QR2);
            break;
        default:
            DWCi_SetError(error, code + DWC_ECODE_SEQ_ETC + DWC_ECODE_GS_QR2);
            break;
    }
    return result;
}

static GT2Result DWCi_HandleGT2Error(GT2Result result) {
    int code;
    DWCErrorType error;

    if (result == GT2Success) {
        return 0;
    }

    DWC_Printf(DWC_REPORTFLAG_ERROR, "Match, GT2 error %d\n", result);
    switch (result) {
        case GT2OutOfMemory:
            error = DWC_ERROR_FATAL;
            code = DWC_ECODE_TYPE_ALLOC;
            break;
        case GT2Rejected:
        case GT2DuplicateAddress:
            error = DWC_ERROR_NONE;
            code = 0;
            result = 0;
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
        DWCi_StopMatching(error, code + DWC_ECODE_SEQ_MATCH + DWC_ECODE_GS_GT2);
    }
    return result;
}

static int DWCi_HandleNNError(int result) {
    int code;
    DWCErrorType error;

    if (result == ne_noerror) {
        return 0;
    }

    DWC_Printf(DWC_REPORTFLAG_ERROR, "Match, NN error %d\n", result);
    switch (result) {
        case ne_allocerror:
            error = DWC_ERROR_FATAL;
            code = DWC_ECODE_TYPE_ALLOC;
            break;
        case ne_socketerror:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_SOCKET;
            break;
        case ne_dnserror:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_DNS;
            break;
    }
    DWCi_StopMatching(error, code + DWC_ECODE_SEQ_MATCH + DWC_ECODE_GS_NN);
    return result;
}

// TRUE if the server reported the keys that every match needs.
static BOOL DWCi_CheckDWCServer(SBServer server) {
    if (SBServerGetIntValueA(server, "numplayers", -1) == -1) {
        return FALSE;
    }
    if (SBServerGetIntValueA(server, "maxplayers", -1) == -1) {
        return FALSE;
    }
    if (SBServerGetIntValueA(server, DWC_QR2_MATCH_TYPE_KEY_STR, -1) == -1) {
        return FALSE;
    }
    if (SBServerGetIntValueA(server, DWC_QR2_MATCH_VER_KEY_STR, -1) == -1) {
        return FALSE;
    }
    return SBServerGetIntValueA(server, DWC_QR2_PID_KEY_STR, 0);
}

static void DWCi_SetServerNode(SBServer server) {
    memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
    DWCi_GetMatchCnt()->serverNode.profileID = SBServerGetIntValueA(server, DWC_QR2_PID_KEY_STR, 0);
    DWCi_GetMatchCnt()->serverNode.aid = INVALID_AID;
    DWCi_GetMatchCnt()->serverNode.publicIP = SBServerGetPublicInetAddress(server);
    DWCi_GetMatchCnt()->serverNode.publicPort = SBServerGetPublicQueryPort(server);
    DWCi_GetMatchCnt()->serverNode.privateIP = SBServerGetPrivateInetAddress(server);
    DWCi_GetMatchCnt()->serverNode.privatePort = SBServerGetPrivateQueryPort(server);
    DWCi_GetMatchCnt()->serverNode.hasPrivateAddress = SBServerHasPrivateAddress(server);
}

// Joins the match of a server that the search for the group found.
static void DWCi_ConnectToGroupServer(SBServer server) {
    DWCMatchControl* control = DWCi_GetMatchCnt();
    int type = control->topology;
    int profileId = SBServerGetIntValueA(server, DWC_QR2_PID_KEY_STR, 0);

    DWCi_ConnectToGameServerAsync(type, profileId, control->matchedCallback, control->matchedParam,
                                  control->newClientCallback,
                                  control->newClientParam, control->reservationCallback, control->reservationData,
                                  control->reservationParam);
}

// Callback of the server browser
void DWCi_SBCallback(ServerBrowser browser, SBCallbackReason reason, SBServer server, void* param) {
    int i;

    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "SBCallback : reason %d (state = %d)\n", reason, DWCi_GetMatchCnt()->state);
    s_sbCallbackLevel++;

    if (DWCi_GetMatchCnt()->sbUpdateRequestTick != 0) {
        if (reason == sbc_updatecomplete || reason == sbc_queryerror) {
            DWCi_GetMatchCnt()->sbUpdateRequestTick = 0;
            DWC_Printf(DWC_REPORTFLAG_DEBUG, "ServerBrowserLimitUpdate timeout reset.(%s)\n", __FUNCTION__);
        } else {
            DWCi_GetMatchCnt()->sbUpdateRequestTick =
                DWCi_Np_GetTick() + DWCi_Np_MilliSecondsToTicks(DWC_SB_UPDATE_REQUEST_TIMEOUT);
            DWC_Printf(DWC_REPORTFLAG_DEBUG, "ServerBrowserLimitUpdate timeout update.(%s)\n", __FUNCTION__);
        }
    }

    switch (reason) {
        case sbc_serveradded:
            DWCi_SBPrintServerData(server);
            break;
        case sbc_updatecomplete:
            DWCi_GetMatchCnt()->sbUpdateRequestTick = 0;
            for (i = 0; i < ServerBrowserCount(browser); i++) {
                server = ServerBrowserGetServer(browser, i);
                if (!DWCi_CheckDWCServer(server)) {
                    ServerBrowserRemoveServer(browser, server);
                    DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "Deleted server [%d].\n", i);
                    i--;
                }
            }

            switch (DWCi_GetMatchCnt()->state) {
                case DWC_MATCH_STATE_SEARCH_OWN:
                    for (i = 0; i < ServerBrowserCount(browser); i++) {
                        server = ServerBrowserGetServer(browser, i);
                        if (DWCi_GetMatchCnt()->qr2IP != 0 &&
                            DWCi_GetMatchCnt()->qr2IP == SBServerGetPublicInetAddress(server) &&
                            DWCi_GetMatchCnt()->qr2Port != 0 &&
                                DWCi_GetMatchCnt()->qr2Port == SBServerGetPublicQueryPort(server)) {
                            break;
                        }
                    }

                    if (i < ServerBrowserCount(browser)) {
                        DWCNodeInfo node;

                        memset(&node, 0, sizeof(node));
                        node.profileID = DWCi_GetMatchCnt()->profileID;
                        node.aid = INVALID_AID;
                        node.publicIP = DWCi_GetMatchCnt()->qr2IP;
                        node.publicPort = DWCi_GetMatchCnt()->qr2Port;
                        node.privateIP = SBServerGetPrivateInetAddress(server);
                        node.privatePort = SBServerGetPrivateQueryPort(server);
                        node.hasPrivateAddress = SBServerHasPrivateAddress(server);
                        DWCi_Np_CPUCopyFast(node.reservationData, DWCi_GetMatchCnt()->reservationData,
                                            sizeof(node.reservationData));

                        if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_ANYBODY) {
                            DWCi_PrependNode(&node);
                            DWCi_StartMatch();
                        } else if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_FRIEND) {
                            DWCi_PrependNode(&node);
                            DWCi_StartMatch();
                        } else if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_SV) {
                            node.aid = DWCi_GetUnusedAID();
                            DWCi_PrependNode(&node);
                            DWCi_StartMatch();
                        } else if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_CL) {
                            DWCi_PrependNode(&node);
                            DWCi_StartMatch();
                        }
                    } else {
                        DWCi_GetMatchCnt()->sbUpdateFlag = 2;
                        DWCi_GetMatchCnt()->sbUpdateTick = DWCi_Np_GetTick();
                    }
                    break;
                case DWC_MATCH_STATE_CL_SEARCH_HOST:
                    DWCi_EvaluateServers(TRUE);
                    DWCi_RandomizeServers();
                    if (ServerBrowserCount(browser) != 0) {
                        SBServer selected = ServerBrowserGetServer(browser, 0);

                        DWCi_SetServerNode(selected);
                        DWCi_GetMatchCnt()->matchType = DWC_MATCH_TYPE_SC_CL;
                        if (DWCi_GetMatchCnt()->sbObj == NULL) {
                            DWCi_GetMatchCnt()->sbObj =
                                ServerBrowserNewA(DWCi_GetMatchCnt()->gameName, DWCi_GetMatchCnt()->gameName,
                                                  DWCi_GetMatchCnt()->secretKey, 0, 20,
                                                  QVERSION_QR2, SBFalse, DWCi_SBCallback, NULL);
                        }
                        if (DWCi_GetMatchCnt()->sbObj == NULL && DWCi_HandleSBError(sbe_allocerror)) {
                            break;
                        }
                        DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAIT_RESV);
                        if (DWCi_HandleMatchCommandError(DWCi_SendResvCommand(DWCi_GetMatchCnt()->serverNode.profileID,
                                                                              FALSE))) {
                            break;
                        }
                    } else {
                        DWCi_GetMatchCnt()->sbUpdateFlag = 2;
                        DWCi_GetMatchCnt()->sbUpdateTick = DWCi_Np_GetTick();
                        memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
                    }
                    break;
                case DWC_MATCH_STATE_CL_SEARCH_EVAL_HOST: {
                    struct in_addr address;

                    address.s_addr = DWCi_GetMatchCnt()->serverNode.publicIP;
                    DWC_Printf(DWC_REPORTFLAG_DEBUG, "searchIP: %s, searchPort: %d\n", inet_ntoa(address),
                                DWCi_GetMatchCnt()->serverNode.publicPort);
                    while (ServerBrowserCount(browser) != 0) {
                        server = ServerBrowserGetServer(browser, 0);
                        if (SBServerGetPublicInetAddress(server) == DWCi_GetMatchCnt()->serverNode.publicIP &&
                            SBServerGetPublicQueryPort(server) == DWCi_GetMatchCnt()->serverNode.publicPort) {
                            break;
                        }
                        ServerBrowserRemoveServer(browser, server);
                    }

                    if (ServerBrowserCount(browser) != 0) {
                        int profileId = SBServerGetIntValueA(ServerBrowserGetServer(browser, 0), DWC_QR2_PID_KEY_STR,
                                                             0);

                        if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_FRIEND) {
                            if (profileId != DWCi_GetMatchCnt()->reqProfileID) {
                                DWC_Printf(DWC_REPORTFLAG_MATCH_NN,
                                            "@@@@ @@@ BAD **** profileID != DWCi_GetMatchCnt()->reqProfileID ****.\n");
                            }
                            if (profileId != DWCi_GetMatchCnt()->reqProfileID || !DWCi_EvaluateServers(FALSE)) {
                                if (DWCi_HandleMatchCommandError(DWCi_CancelReservation())) {
                                    break;
                                }
                                DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAIT_RESV);
                                memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
                                if (DWCi_HandleMatchCommandError(DWCi_SendResvCommandToFriend(FALSE, FALSE,
                                    DWCi_GetMatchCnt()->reqProfileID))) {
                                    break;
                                }
                                break;
                            }
                        }

                        DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_NN);
                        ServerBrowserGetServer(browser, 0);
                        if (DWCi_HandleNNError(DWCi_NNStartupAsync(FALSE, 0, &DWCi_GetMatchCnt()->serverNode))) {
                            break;
                        }
                    } else {
                        DWCi_GetMatchCnt()->sbUpdateFlag = 2;
                        DWCi_GetMatchCnt()->sbUpdateTick = DWCi_Np_GetTick();
                    }
                    break;
                }
                case DWC_MATCH_STATE_CL_SEARCH_GROUPID_HOST: {
                    int num = ServerBrowserCount(browser);
                    int playerNum;
                    SBServer selected;

                    if (num != 0) {
                        selected = ServerBrowserGetServer(browser, 0);
                        if (num > 1) {
                            int maxPlayerNum = -1;

                            for (i = 0; i < num; i++) {
                                SBServer candidate = ServerBrowserGetServer(browser, i);
                                playerNum = SBServerGetIntValueA(candidate, "numplayers", -1);

                                DWC_Printf(DWC_REPORTFLAG_SB_UPDATE,
                                            "*** groupID search *** groupID: find server numplayers: %d.\n",
                                            playerNum);
                                if (maxPlayerNum < playerNum) {
                                    selected = candidate;
                                    maxPlayerNum = playerNum;
                                    DWC_Printf(DWC_REPORTFLAG_SB_UPDATE,
                                               "*** groupID search *** select this server(%d).\n",
                                                playerNum);
                                }
                            }
                        }

                        DWCi_SetServerNode(selected);
                        DWCi_GetMatchCnt()->qr2MatchType = SBServerGetIntValueA(selected, DWC_QR2_MATCH_TYPE_KEY_STR,
                                                                                -1);
                        DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "Find server num by groupID: %d.\n", num);
                        DWCi_ConnectToGroupServer(selected);
                    } else {
                        DWCi_GetMatchCnt()->sbUpdateFlag = 2;
                        DWCi_GetMatchCnt()->sbUpdateTick = DWCi_Np_GetTick();
                        DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "Find server: host not found.\n");
                    }
                    break;
                }
            }
            break;
    }

    s_sbCallbackLevel--;
}

void DWCi_SBPrintServerData(SBServer server) {
    int i;

    DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "SBServerGetPrivateAddress     = %s\n", SBServerGetPrivateAddress(server));
    DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "SBServerGetPrivateInetAddress = %x\n", SBServerGetPrivateInetAddress(server));
    DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "SBServerGetPrivateQueryPort   = %d\n", SBServerGetPrivateQueryPort(server));
    DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "SBServerGetPublicAddress      = %s\n", SBServerGetPublicAddress(server));
    DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "SBServerGetPublicInetAddres   = %x\n", SBServerGetPublicInetAddress(server));
    DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "SBServerGetPublicQueryPort    = %d\n", SBServerGetPublicQueryPort(server));
    DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "SBServerHasPrivateAddress     = %d\n", SBServerHasPrivateAddress(server));
    DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "numplayers  = %d\n", SBServerGetIntValueA(server, "numplayers", -1));
    DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "maxplayers  = %d\n", SBServerGetIntValueA(server, "maxplayers", -1));
    DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "%s     = %u\n", DWC_QR2_PID_KEY_STR,
               SBServerGetIntValueA(server, DWC_QR2_PID_KEY_STR, 0));
    DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "%s   = %d\n", DWC_QR2_MATCH_TYPE_KEY_STR,
               SBServerGetIntValueA(server, DWC_QR2_MATCH_TYPE_KEY_STR, -1));
    DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "%s   = %d\n", DWC_QR2_MATCH_VER_KEY_STR,
               SBServerGetIntValueA(server, DWC_QR2_MATCH_VER_KEY_STR, -1));
    DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "%s   = %d\n", DWC_QR2_GROUP_ID_KEY_STR,
               SBServerGetIntValueA(server, DWC_QR2_GROUP_ID_KEY_STR, -1));
    DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "%s   = %d\n", DWC_QR2_HOST_STATE_KEY_STR,
               SBServerGetIntValueA(server, DWC_QR2_HOST_STATE_KEY_STR, -1));
    DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "%s   = %d\n", DWC_QR2_SUSPEND_KEY_STR,
               SBServerGetIntValueA(server, DWC_QR2_SUSPEND_KEY_STR, -1));

    for (i = 0; i < DWC_QR2_GAME_RESERVED_KEYS; i++) {
        if (stGameMatchKeys[i].keyID != 0) {
            if (stGameMatchKeys[i].isStr) {
                DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "%s  = %s\n", stGameMatchKeys[i].keyStr,
                            SBServerGetStringValueA(server, stGameMatchKeys[i].keyStr, "NONE"));
            } else {
                DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "%s  = %d\n", stGameMatchKeys[i].keyStr,
                           SBServerGetIntValueA(server, stGameMatchKeys[i].keyStr, -1));
            }
        }
    }
}

BOOL DWCi_EvaluateServers(BOOL mustSort) {
    BOOL isDeleted = FALSE;
    int i;

    for (i = 0; i < ServerBrowserCount(DWCi_GetMatchCnt()->sbObj); i++) {
        SBServer server = ServerBrowserGetServer(DWCi_GetMatchCnt()->sbObj, i);

        if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_ANYBODY) {
            int profileId = SBServerGetIntValueA(server, DWC_QR2_PID_KEY_STR, 0);
            BOOL isMember = FALSE;

            if (DWCi_NodeInfoList_GetNodeInfoForProfileID(profileId) != NULL) {
                ServerBrowserRemoveServer(DWCi_GetMatchCnt()->sbObj, server);
                isMember = TRUE;
                i--;
            }
            if (isMember) {
                continue;
            }
        }

        if (DWCi_GetMatchCnt()->evalCallback != NULL) {
            int eval = DWCi_GetMatchCnt()->evalCallback(i, DWCi_GetMatchCnt()->evalParam);

            if (eval > 0) {
                if (eval > EVAL_MAX) {
                    eval = EVAL_MAX;
                }
                SBServerAddIntKeyValue(server, DWC_QR2_MATCH_EVAL_KEY_STR, DWCi_GetMathRand32(0x100) | (eval << 8));
            } else {
                ServerBrowserRemoveServer(DWCi_GetMatchCnt()->sbObj, server);
                DWC_Printf(DWC_REPORTFLAG_SB_UPDATE, "Deleted server [%d] (eval point is %d).\n", i, eval);
                isDeleted = TRUE;
                i--;
            }
        } else {
            SBServerAddIntKeyValue(server, DWC_QR2_MATCH_EVAL_KEY_STR, DWCi_GetMathRand32(0x80));
        }
    }

    if (mustSort && ServerBrowserCount(DWCi_GetMatchCnt()->sbObj) != 0) {
        ServerBrowserSortA(DWCi_GetMatchCnt()->sbObj, SBFalse, DWC_QR2_MATCH_EVAL_KEY_STR, sbcm_int);
    }
    if (isDeleted && ServerBrowserCount(DWCi_GetMatchCnt()->sbObj) == 0) {
        return FALSE;
    }
    return TRUE;
}

// Selects one of the servers by chance, the first ones more often.
void DWCi_RandomizeServers(void) {
    u32 random;
    int maxEval = 0;
    int sum = 0;
    int rates[6];
    int i;

    if (ServerBrowserCount(DWCi_GetMatchCnt()->sbObj) <= 1) {
        return;
    }

    for (i = 0; i < ServerBrowserCount(DWCi_GetMatchCnt()->sbObj); i++) {
        int eval = SBServerGetIntValueA(ServerBrowserGetServer(DWCi_GetMatchCnt()->sbObj, i),
                                        DWC_QR2_MATCH_EVAL_KEY_STR, -1);

        if (eval > maxEval) {
            maxEval = eval;
        }
        sum += stEvalRate[i];
    }

    random = DWCi_GetMathRand32(100);
    for (i = 0; i < ServerBrowserCount(DWCi_GetMatchCnt()->sbObj); i++) {
        if (i == ServerBrowserCount(DWCi_GetMatchCnt()->sbObj) - 1) {
            rates[i] = 100;
            break;
        }
        rates[i] = stEvalRate[i] * 100 / sum + (i > 0 ? rates[i - 1] : 0);
        if (random < rates[i]) {
            break;
        }
    }

    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Server[%d] is selected (%d/100: rand %d)\n", i, rates[i], random);
    if (maxEval < 0x7FFFFFFF) {
        maxEval++;
    }
    SBServerAddIntKeyValue(ServerBrowserGetServer(DWCi_GetMatchCnt()->sbObj, i), DWC_QR2_MATCH_EVAL_KEY_STR, maxEval);
    ServerBrowserSortA(DWCi_GetMatchCnt()->sbObj, SBFalse, DWC_QR2_MATCH_EVAL_KEY_STR, sbcm_int);
}

static const char* DWCi_QR2KeyName(int key) {
    switch (key) {
        case NUMPLAYERS_KEY:
            return "NUMPLAYERS";
        case MAXPLAYERS_KEY:
            return "MAXPLAYERS";
        case DWC_QR2_PID_KEY:
            return "PID";
        case DWC_QR2_MATCH_TYPE_KEY:
            return "TYPE";
        case DWC_QR2_MATCH_VER_KEY:
            return "VER";
        case DWC_QR2_MATCH_EVAL_KEY:
            return "EVAL";
        case DWC_QR2_GROUP_ID_KEY:
            return "GROUPID";
        case DWC_QR2_HOST_STATE_KEY:
            return "HOST";
        case DWC_QR2_SUSPEND_KEY:
            return "SUSPEND";
        default:
            return "Unknown";
    }
}

void DWCi_QR2ServerKeyCallback(int key, qr2_buffer_t buffer, void* param) {
    switch (key) {
        case NUMPLAYERS_KEY: {
            int num = DWCi_GetMatchCnt()->nodeList.count;

            num--;
            if (num < 0) {
                num = 0;
            }
            qr2_buffer_add_int(buffer, num);
            DWC_Printf(DWC_REPORTFLAG_QR2_REQ, "QR2, Received ServerKeyReq : keyID %d(%s) - %d\n", key,
                       DWCi_QR2KeyName(key),
                        num);
            break;
        }
        case MAXPLAYERS_KEY:
            qr2_buffer_add_int(buffer, DWCi_GetMatchCnt()->qr2NumEntry);
            DWC_Printf(DWC_REPORTFLAG_QR2_REQ, "QR2, Received ServerKeyReq : keyID %d(%s) - %d\n", key,
                       DWCi_QR2KeyName(key),
                        DWCi_GetMatchCnt()->qr2NumEntry);
            break;
        case DWC_QR2_PID_KEY:
            qr2_buffer_add_int(buffer, DWCi_GetMatchCnt()->profileID);
            DWC_Printf(DWC_REPORTFLAG_QR2_REQ, "QR2, Received ServerKeyReq : keyID %d(%s) - %d\n", key,
                       DWCi_QR2KeyName(key),
                        DWCi_GetMatchCnt()->profileID);
            break;
        case DWC_QR2_MATCH_TYPE_KEY:
            qr2_buffer_add_int(buffer, DWCi_GetMatchCnt()->qr2MatchType);
            DWC_Printf(DWC_REPORTFLAG_QR2_REQ, "QR2, Received ServerKeyReq : keyID %d(%s) - %d\n", key,
                       DWCi_QR2KeyName(key),
                        DWCi_GetMatchCnt()->qr2MatchType);
            break;
        case DWC_QR2_MATCH_VER_KEY:
            qr2_buffer_add_int(buffer, DWC_MATCHING_VERSION);
            DWC_Printf(DWC_REPORTFLAG_QR2_REQ, "QR2, Received ServerKeyReq : keyID %d(%s) - %d\n", key,
                       DWCi_QR2KeyName(key),
                        DWC_MATCHING_VERSION);
            break;
        case DWC_QR2_MATCH_EVAL_KEY:
            qr2_buffer_add_int(buffer, 1);
            DWC_Printf(DWC_REPORTFLAG_QR2_REQ, "QR2, Received ServerKeyReq : keyID %d(%s) - %d\n", key,
                       DWCi_QR2KeyName(key),
                        1);
            break;
        case DWC_QR2_GROUP_ID_KEY:
            qr2_buffer_add_int(buffer, DWCi_GetHostState() == DWC_MATCH_ROLE_SERVER ? DWCi_GetMatchCnt()->groupID : 0);
            DWC_Printf(DWC_REPORTFLAG_QR2_REQ, "QR2, Received ServerKeyReq : keyID %d(%s) - %d\n", key,
                       DWCi_QR2KeyName(key),
                        DWCi_GetHostState() == DWC_MATCH_ROLE_SERVER ? DWCi_GetMatchCnt()->groupID : 0);
            break;
        case DWC_QR2_HOST_STATE_KEY:
            qr2_buffer_add_int(buffer, DWCi_GetMatchCnt()->hostState);
            DWC_Printf(DWC_REPORTFLAG_QR2_REQ, "QR2, Received ServerKeyReq : keyID %d(%s) - %d\n", key,
                       DWCi_QR2KeyName(key),
                        DWCi_GetMatchCnt()->hostState);
            break;
        case DWC_QR2_SUSPEND_KEY: {
            BOOL isSuspended = DWCi_GetMatchCnt()->matchingSuspended;

            qr2_buffer_add_int(buffer, isSuspended);
            DWC_Printf(DWC_REPORTFLAG_QR2_REQ, "QR2, Received ServerKeyReq : keyID %d(%s) - %d\n", key,
                       DWCi_QR2KeyName(key),
                        isSuspended);
            break;
        }
        default:
            if (key >= DWC_QR2_GAME_KEY_START && key < DWC_QR2_GAME_KEY_START + DWC_QR2_GAME_RESERVED_KEYS &&
                stGameMatchKeys[key - DWC_QR2_GAME_KEY_START].keyID != 0) {
                if (stGameMatchKeys[key - DWC_QR2_GAME_KEY_START].isStr) {
                    qr2_buffer_add(buffer, (const char*)stGameMatchKeys[key - DWC_QR2_GAME_KEY_START].value);
                } else {
                    qr2_buffer_add_int(buffer, *(const int*)stGameMatchKeys[key - DWC_QR2_GAME_KEY_START].value);
                }
            }
            break;
    }
}

void DWCi_QR2PlayerKeyCallback(int key, int index, qr2_buffer_t buffer, void* param) {
}

void DWCi_QR2TeamKeyCallback(int key, int index, qr2_buffer_t buffer, void* param) {
}

void DWCi_QR2KeyListCallback(qr2_key_type type, qr2_keybuffer_t buffer, void* param) {
    int i;

    if (type == key_server) {
        qr2_keybuffer_add(buffer, NUMPLAYERS_KEY);
        qr2_keybuffer_add(buffer, MAXPLAYERS_KEY);
        qr2_keybuffer_add(buffer, DWC_QR2_PID_KEY);
        qr2_keybuffer_add(buffer, DWC_QR2_MATCH_TYPE_KEY);
        qr2_keybuffer_add(buffer, DWC_QR2_MATCH_VER_KEY);
        qr2_keybuffer_add(buffer, DWC_QR2_MATCH_EVAL_KEY);
        qr2_keybuffer_add(buffer, DWC_QR2_GROUP_ID_KEY);
        qr2_keybuffer_add(buffer, DWC_QR2_HOST_STATE_KEY);
        qr2_keybuffer_add(buffer, DWC_QR2_SUSPEND_KEY);
        for (i = 0; i < DWC_QR2_GAME_RESERVED_KEYS; i++) {
            if (stGameMatchKeys[i].keyID != 0) {
                qr2_keybuffer_add(buffer, stGameMatchKeys[i].keyID);
            }
        }
    }
    DWC_Printf(DWC_REPORTFLAG_QR2_REQ, "QR2, Received KeyListReq : keytype %d\n", type);
}

int DWCi_QR2CountCallback(qr2_key_type type, void* param) {
    return 0;
}

void DWCi_QR2AddErrorCallback(qr2_error_t error, char* message, void* param) {
    DWC_Printf(DWC_REPORTFLAG_ERROR, "QR2 Failed query addition to master server %d\n", error);
    DWC_Printf(DWC_REPORTFLAG_ERROR, "%s\n", message);
    DWCi_HandleQR2Error(error);
}

void DWCi_QR2PublicAddrCallback(unsigned int ip, unsigned short port, void* param) {
    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Got my query IP %s & port %d.\n", inet_ntoa(*(struct in_addr*)&ip), port);
    DWCi_GetMatchCnt()->qr2IP = ip;
    DWCi_GetMatchCnt()->qr2Port = port;
}

void DWCi_QR2NatnegCallback(int cookie, void* param) {
    int result;

    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Got NN request, cookie = %x.\n", cookie);
    if (!DWC_IsServerMyself() && DWCi_GetMatchCnt()->newClientNode.profileID != 0) {
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "But I'm waiting new client...\n", cookie);
        return;
    }

    if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_WAITING) {
        if (DWCi_GetMatchCnt()->topology == 2) {
            DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_NN);
        } else {
            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "I'm in CL_WAITING stat..ignore.\n");
            return;
        }
    } else if (DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_CL_NN &&
               DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_SV_OWN_NN) {
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "But already canceled reservation.\n");
        return;
    }

    if (cookie == DWCi_GetMatchCnt()->nnLastCookie) {
        DWCi_GetMatchCnt()->nnRecvCount++;
    } else {
        DWCi_GetMatchCnt()->nnRecvCount = 0;
        DWCi_GetMatchCnt()->nnLastCookie = cookie;
    }
    DWCi_GetMatchCnt()->nnFailedTime = 0;
    result = DWCi_NNStartupAsync(TRUE, cookie, &DWCi_GetMatchCnt()->serverNode);
    if (DWCi_HandleNNError(result) == 0) {
        DWCi_GetMatchCnt()->cmdCnt.command = DWC_MATCH_COMMAND_DUMMY;
    }
}

void DWCi_HandleGT2UnreliableMatchCommandMessage(const u8* message, u32 size) {
    DWCSBMessage command;

    if (DWC_GetState() != DWC_STATE_MATCHING &&
        !(DWC_GetState() == DWC_STATE_CONNECTED &&
            (DWCi_GetMatchCnt()->matchType == DWC_MATCH_TYPE_SC_SV ||
             DWCi_GetMatchCnt()->matchType == DWC_MATCH_TYPE_SC_CL))) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "Ignore delayed GT2 matching command.\n");
        return;
    }

    DWCi_Np_CPUCopyFast(&command, message, sizeof(DWCSBMessageHeader));
    command.header.version = DWCi_LEtoHl(command.header.version);
    command.header.qr2Port = DWCi_LEtoHs(command.header.qr2Port);
    command.header.profileID = DWCi_LEtoHl(command.header.profileID);
    if (command.header.version != DWC_MATCHING_VERSION) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "Got different version GT2 command.\n");
        return;
    }
    if (command.header.size > sizeof(command.data) || size != sizeof(DWCSBMessageHeader) + command.header.size) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "Got wrong data size GT2 command.\n");
        return;
    }

    DWCi_Np_CPUCopyFast(command.data, message + sizeof(DWCSBMessageHeader), command.header.size);
    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "<GT2> RECV-0x%02x <- [--------:-----] [pid=%u]\n", command.header.command,
                command.header.profileID);
    DWCi_ProcessRecvMatchCommand(command.header.command, command.header.profileID, command.header.qr2IP,
                                 command.header.qr2Port, command.data, command.header.size >> 2);
}

void DWCi_QR2ClientMsgCallback(char* message, int length, void* param) {
    int offset = 0;

    if (DWC_GetState() != DWC_STATE_MATCHING &&
        !(DWC_GetState() == DWC_STATE_CONNECTED &&
            (DWCi_GetMatchCnt()->matchType == DWC_MATCH_TYPE_SC_SV ||
             DWCi_GetMatchCnt()->matchType == DWC_MATCH_TYPE_SC_CL))) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "Ignore delayed SB matching command.\n");
        return;
    }

    while (offset + (int)sizeof(DWCSBMessageHeader) <= length) {
        // The game reads every command of a packet from the start of it, so only packets with one command work.
        const char* current = message + offset;
        DWCSBMessage command;

        DWCi_Np_CPUCopyFast(&command, current, sizeof(DWCSBMessageHeader));
        command.header.version = DWCi_LEtoHl(command.header.version);
        command.header.qr2Port = DWCi_LEtoHs(command.header.qr2Port);
        command.header.profileID = DWCi_LEtoHl(command.header.profileID);
        if (strncmp(command.header.identifier, DWC_SB_COMMAND_STRING, sizeof(command.header.identifier)) != 0) {
            DWC_Printf(DWC_REPORTFLAG_WARNING, "Got undefined SBcommand.\n");
            break;
        }
        if (command.header.version != DWC_MATCHING_VERSION) {
            DWC_Printf(DWC_REPORTFLAG_WARNING, "Got different version SBcommand.\n");
            break;
        }

        if (command.header.size > sizeof(command.data) ||
            command.header.size > length - offset - (int)sizeof(DWCSBMessageHeader)) {
            DWC_Printf(DWC_REPORTFLAG_WARNING, "Got wrong data size SBcommand.\n");
            break;
        }

        DWCi_Np_CPUCopyFast(command.data, current + sizeof(DWCSBMessageHeader), command.header.size);
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "<SB> RECV-0x%02x <- [%08x:%d] [pid=%u]\n", command.header.command,
                   command.header.qr2IP,
                    command.header.qr2Port, command.header.profileID);
        if (!DWCi_ProcessRecvMatchCommand(command.header.command, command.header.profileID, command.header.qr2IP,
                                          command.header.qr2Port, command.data,
                         command.header.size >> 2)) {
            break;
        }
        offset += sizeof(DWCSBMessageHeader) + command.header.size;
    }
}

void DWCi_NNProgressCallback(NegotiateState state, void* param) {
    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "NN, Got state update: %d\n", state);
}

static void DWCi_AbortMeshNegotiation(int profileId) {
    DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForProfileID(profileId);

    if (node != NULL) {
        node->meshRetries++;
    }
    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Mesh NN Count++.\n");
    DWCi_StopMeshMaking();
    DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAITING);
}

static int DWCi_HandleNNResult(int result) {
    DWCErrorType error;
    int code;

    if (result == nr_success) {
        return 0;
    }

    DWC_Printf(DWC_REPORTFLAG_WARNING, "Match, NN result %d\n", result);
    switch (result) {
        case nr_deadbeatpartner:
            return nr_deadbeatpartner;
        case nr_inittimeout:
            return nr_inittimeout;
        case nr_pingtimeout:
            return nr_pingtimeout;
        default:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_UNEXPECTED;
            break;
    }
    if (error != DWC_ERROR_NONE) {
        DWCi_StopMatching(error, code + DWC_ECODE_SEQ_MATCH + DWC_ECODE_GS_NN);
    }
    return result;
}

// Counts the failed negotiations; FALSE if there were too many.
static BOOL DWCi_ProcessNNFailure(const struct sockaddr_in* address) {
    if (DWCi_GetMatchCnt()->qr2MatchType != DWC_MATCH_TYPE_SC_CL) {
        DWCi_GetMatchCnt()->nnFailureCount++;
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "NN failure %d/%d.\n", DWCi_GetMatchCnt()->nnFailureCount,
                   DWC_MATCH_NN_FAILURE_MAX);
    }
    if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_CL || DWCi_GetMatchCnt()->groupReconnect ||
        DWCi_GetMatchCnt()->nnFailureCount >= DWC_MATCH_NN_FAILURE_MAX) {
        if (address != NULL) {
            s_sbCallbackLevel++;
        }
        DWCi_StopMatching(DWC_ERROR_NETWORK, DWC_ECODE_SEQ_MATCH + DWC_ECODE_GS_NN + DWC_ECODE_TYPE_MUCH_FAILURE);
        if (address != NULL) {
            s_sbCallbackLevel--;
        }
        return FALSE;
    }
    return TRUE;
}

void DWCi_NNCompletedCallback(NegotiateResult result, SOCKET socket, struct sockaddr_in* address, void* param) {
    DWCNNInfo* info = (DWCNNInfo*)param;
    int error;

    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "NN, Complete NAT Negotiation. result : %d\n", result);
    if (info != NULL) {
        DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "NN cookie = %x.\n", info->cookie);
    }
    if ((DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_CL_NN &&
         DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_SV_OWN_NN) || info == NULL) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "Ignore delayed NN after cancel.\n");
        return;
    }

    if (result == nr_success) {
        if (address != NULL) {
            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "NN, remote address : %s\n",
                        gt2AddressToString(address->sin_addr.s_addr, ntohs(address->sin_port), NULL));
        }

        if (info->isQR2) {
            char message[24];

            DWCi_GetMatchCnt()->serverNode.connectionIP = address->sin_addr.s_addr;
            DWCi_GetMatchCnt()->serverNode.connectionPort = ntohs(address->sin_port);
            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "NN child finished Nat Negotiation.\n");
            DWCi_GetMatchCnt()->nnRecvCount = 0;
            DWCi_GetMatchCnt()->nnLastCookie = 0;
            DWCi_GetMatchCnt()->nnFailedTime = 0;
            if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SV_OWN_NN) {
                DWCi_SetMatchStatus(DWC_MATCH_STATE_SV_OWN_GT2);
            } else {
                DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_GT2);
            }
            DWCi_GetMatchCnt()->gt2ConnectCount = 0;
            DWC_Printf(DWC_REPORTFLAG_MATCH_GT2, "gt2Connect() to (%s)\n",
                        gt2AddressToString(DWCi_GetMatchCnt()->serverNode.connectionIP,
                                           DWCi_GetMatchCnt()->serverNode.connectionPort, NULL));
            snprintf(message, sizeof(message), "%u", DWCi_GetMatchCnt()->profileID);
            error = gt2Connect(*DWCi_GetMatchCnt()->pGt2Socket, NULL,
                               gt2AddressToString(DWCi_GetMatchCnt()->serverNode.connectionIP,
                                                  DWCi_GetMatchCnt()->serverNode.connectionPort, NULL),
                               (const GT2Byte*)message, -1, DWC_GT2_CONNECT_TIMEOUT, DWCi_GetMatchCnt()->gt2Callbacks,
                                   GT2False);
            if (DWCi_GetMatchCnt()->meshConnecting && error != GT2Success) {
                DWCi_AbortMeshNegotiation(DWCi_GetMatchCnt()->serverNode.profileID);
                return;
            }
            if (error == GT2OutOfMemory) {
                DWCi_HandleGT2Error(error);
            } else if (error != GT2Success) {
                if (!DWCi_CancelPendingServer(DWCi_GetMatchCnt()->serverNode.profileID)) {
                    return;
                }
            }
        } else {
            DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "NN parent finished Nat Negotiation.\n");
            if (address != NULL) {
                DWCi_GetMatchCnt()->serverNode.connectionIP = address->sin_addr.s_addr;
                DWCi_GetMatchCnt()->serverNode.connectionPort = ntohs(address->sin_port);
            }
            DWCi_GetMatchCnt()->nnFinishTime = DWCi_Np_GetTick();
            DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_GT2);
        }
        return;
    }

    if (info->cookie == 0) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "Ignore delayed NN error after cancel.\n");
        return;
    }
    if (DWCi_GetMatchCnt()->meshConnecting) {
        DWCi_AbortMeshNegotiation(DWCi_GetMatchCnt()->serverNode.profileID);
        return;
    }

    error = DWCi_HandleNNResult(result);
    switch (error) {
        case nr_deadbeatpartner:
        case nr_inittimeout:
        case nr_pingtimeout:
            if (!info->isQR2) {
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Failed %d/%d NN send.\n", info->retryCount,
                           DWC_MAX_MATCH_NN_RETRY);
                if (error == nr_deadbeatpartner || error == nr_pingtimeout ||
                    (error == nr_inittimeout && info->retryCount >= DWC_MAX_MATCH_NN_RETRY)) {
                    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Abort NN.\n");
                    NNCancel(DWCi_GetMatchCnt()->nnInfo.cookie);
                    info->cookie = 0;
                    if (DWCi_ProcessNNFailure(address)) {
                        if (!DWCi_CancelPreConnectedClientProcess(DWCi_GetMatchCnt()->serverNode.profileID)) {
                            return;
                        }
                    }
                } else {
                    info->retryCount++;
                    if (DWCi_HandleNNError(DWCi_DoNatNegotiationAsync(info))) {
                        return;
                    }
                }
            } else {
                DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Failed %d/%d NN recv.\n", DWCi_GetMatchCnt()->nnRecvCount,
                           DWC_MAX_MATCH_NN_RETRY);
                DWCi_GetMatchCnt()->nnFailedTime = DWCi_Np_GetTick();
                if (error == nr_deadbeatpartner || error == nr_pingtimeout ||
                    (error == nr_inittimeout && DWCi_GetMatchCnt()->nnRecvCount >= DWC_MAX_MATCH_NN_RETRY)) {
                    DWC_Printf(DWC_REPORTFLAG_MATCH_NN, "Abort NN.\n");
                    NNCancel(DWCi_GetMatchCnt()->nnInfo.cookie);
                    info->cookie = 0;
                    if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_CL ||
                        DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_SV ||
                        DWCi_ProcessNNFailure(address)) {
                        DWCi_GetMatchCnt()->nnRecvCount = 0;
                        DWCi_GetMatchCnt()->nnLastCookie = 0;
                        DWCi_GetMatchCnt()->nnFailedTime = 0;
                        if (!DWCi_CancelPendingServer(DWCi_GetMatchCnt()->serverNode.profileID)) {
                            return;
                        }
                    }
                }
            }
            break;
    }
}

// Tells the clients which consoles the server reaches.
BOOL DWCi_SendServerDownQuery(void) {
    int i;
    int num = DWCi_GetMatchCnt()->nodeList.count;

    for (i = 1; i < num; i++) {
        DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForIndex(i);
        u32 bitmap = DWCi_LEtoHl(DWC_GetAIDBitmap());
        u8 command;

        if ((1 << node->aid) & DWCi_GetMatchCnt()->serverDownAckBitmap) {
            command = DWC_MATCH_COMMAND_SVDOWN_KEEP;
        } else {
            command = DWC_MATCH_COMMAND_SVDOWN_QUERY;
        }
        if (DWCi_HandleMatchCommandError(
                DWCi_SendMatchCommand(command, node->profileID, node->publicIP, node->publicPort, &bitmap, 1))) {
            return FALSE;
        }
    }
    DWCi_GetMatchCnt()->clWaitTimeoutCount = 0;
    DWCi_GetMatchCnt()->clWaitTime = DWCi_Np_GetTick();
    return TRUE;
}

BOOL DWCi_IsBackupMine(void) {
    DWCNodeInfo* server = DWCi_NodeInfoList_GetNodeInfoForIndex(0);

    if (server == NULL) {
        DWC_Printf(DWC_REPORTFLAG_INFO, "*** DWCi_IsBackupMine. ignored(state=%d)\n", DWCi_GetMatchStatus());
        return FALSE;
    }
    return server->profileID == DWCi_GetMatchCnt()->profileID;
}

// This console becomes the server.
void DWCi_SetupGameServer_InterChange(BOOL isNewGroup) {
    int status;

    if (isNewGroup) {
        DWCi_SetGroupID(DWCi_GenerateGroupID());
        DWCi_GetLocalNode()->aid = 0;
        DWCi_GetMatchCnt()->acceptNewClients = TRUE;
    }

    DWCi_GetMatchCnt()->matchType = DWC_MATCH_TYPE_SC_SV;
    DWCi_SetMatchStatus(DWC_MATCH_STATE_SV_WAITING);
    DWCi_SetHostState(DWC_MATCH_ROLE_SERVER);
    DWCi_GetMatchCnt()->qr2Reservation = 0;
    DWCi_GetMatchCnt()->qr2IsReserved = FALSE;
    if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_ANYBODY) {
        status = DWC_STATUS_MATCH_ANYBODY;
    } else if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_FRIEND) {
        status = DWC_STATUS_MATCH_FRIEND;
    } else {
        status = DWC_STATUS_MATCH_SC_SV;
    }
    if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_CL) {
        DWCi_GetMatchCnt()->qr2MatchType = DWC_MATCH_TYPE_SC_SV;
    }
    DWCi_HandleGPError(DWCi_GPSetServerStatus(status));
    DWCi_GetMatchCnt()->reqProfileID = 0;
}

int DWCi_SendServerPolling(BOOL isForced) {
    if (!DWC_IsServerMyself()) {
        return 1;
    }
    if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SV_SYN ||
        DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SV_SYN_WAIT) {
        return 1;
    }

    if (isForced ||
        DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->lastServerPollTick) > POLLING_INTERVAL) {
        u32 data[3];
        int i;

        data[0] = DWCi_HtoLEl(DWCi_GetMatchCnt()->profileID);
        data[1] = DWCi_HtoLEl(DWC_GetAIDBitmap());
        data[2] = DWCi_HtoLEl(DWCi_GetMatchCnt()->serverPollingUID);
        for (i = 0; i < DWCi_GetMatchCnt()->nodeList.count; i++) {
            DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForIndex(i);

            if (node != DWCi_GetLocalNode() &&
                DWCi_HandleMatchCommandError(
                    DWCi_SendMatchCommand(DWC_MATCH_COMMAND_SERVER_POLL, node->profileID, node->publicIP,
                                          node->publicPort, data, 3))) {
                return -1;
            }
        }
        DWCi_GetMatchCnt()->lastServerPollTick = DWCi_Np_GetTick();
    }
    return 1;
}

BOOL DWCi_ProcessRequestMatch(u8 aid, BOOL suspend, int reply) {
    DWCNodeInfo* server = DWCi_NodeInfoList_GetNodeInfoForIndex(0);
    u8 serverAid = server->aid;
    u32 oldBitmap = DWCi_GetMatchCnt()->suspendAIDBitmap;
    u32 bitmap;
    BOOL isSuspended;
    BOOL isCompleted;
    u32 data[4];

    if (suspend) {
        DWCi_GetMatchCnt()->suspendAIDBitmap |= 1 << aid;
    } else {
        DWCi_GetMatchCnt()->suspendAIDBitmap &= ~(1 << aid);
    }
    if (oldBitmap != DWCi_GetMatchCnt()->suspendAIDBitmap) {
        if (aid == serverAid) {
            DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "**Server** AID(%u) suspend(%u) bitmap(%u->%u).\n", aid, suspend,
                       oldBitmap,
                        DWCi_GetMatchCnt()->suspendAIDBitmap);
        }
        DWCi_GPSetServerStatus(DWC_GP_STATUS_NO_CHANGE);
    }

    bitmap = DWCi_GetMatchCnt()->suspendAIDBitmap;
    if (!DWCi_IsReadyToSuspend()) {
        bitmap &= ~(1 << DWC_GetMyAID());
    }

    isSuspended = DWC_GetSuspendMatch();
    isCompleted = TRUE;
    if ((suspend && isSuspended) == FALSE && (suspend || isSuspended) != FALSE) {
        isCompleted = FALSE;
    }

    if (reply == 1) {
        DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForAID(aid);
        int dataNum = 2;

        data[0] = DWCi_HtoLEl(DWCi_GetMatchCnt()->profileID);
        data[1] = DWCi_HtoLEl(1);
        if (isCompleted && DWCi_GetMatchCnt()->suspendRequestAcknowledged) {
            data[2] = DWCi_HtoLEl(suspend);
            data[3] = DWCi_HtoLEl(bitmap);
            dataNum = 4;
        }
        if (DWCi_HandleMatchCommandError(DWCi_SendMatchCommand(DWC_MATCH_COMMAND_SUSPEND_MATCH, node->profileID,
                                                               node->publicIP, node->publicPort,
                                         data, dataNum))) {
            return FALSE;
        }
    }

    if (isCompleted && DWCi_GetMatchCnt()->suspendRequestAcknowledged != TRUE) {
        int i;

        DWCi_GetMatchCnt()->suspendRequestAcknowledged = TRUE;
        data[0] = DWCi_HtoLEl(DWCi_GetMatchCnt()->profileID);
        data[1] = DWCi_HtoLEl(1);
        data[2] = DWCi_HtoLEl(suspend);
        data[3] = DWCi_HtoLEl(bitmap);
        for (i = 0; i < DWCi_GetMatchCnt()->nodeList.count; i++) {
            DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForIndex(i);

            if (node != server &&
                DWCi_HandleMatchCommandError(DWCi_SendMatchCommand(DWC_MATCH_COMMAND_SUSPEND_MATCH, node->profileID,
                                                                   node->publicIP,
                                                               node->publicPort, data, 4))) {
                return FALSE;
            }
        }
    }
    return TRUE;
}

// Continues with the search after this console found itself.
BOOL DWCi_StartMatch(void) {
    if (DWCi_GetMatchCnt()->sbObj != NULL) {
        ServerBrowserClear(DWCi_GetMatchCnt()->sbObj);
    }

    if (DWCi_GetMatchCnt()->groupReconnect) {
        DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_SEARCH_GROUPID_HOST);
    } else if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_ANYBODY) {
        DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_SEARCH_HOST);
    } else if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_FRIEND) {
        DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAIT_RESV);
        if (DWCi_HandleMatchCommandError(DWCi_SendResvCommandToFriend(FALSE, TRUE, 0))) {
            return FALSE;
        }
        return TRUE;
    } else if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_SV) {
        DWCi_SetMatchStatus(DWC_MATCH_STATE_SV_WAITING);
        DWCi_GetMatchCnt()->matchingComplete = TRUE;
        return TRUE;
    } else if (DWCi_GetMatchCnt()->qr2MatchType == DWC_MATCH_TYPE_SC_CL) {
        if (gpIsBuddy(DWCi_GetMatchCnt()->pGpObj, DWCi_GetMatchCnt()->serverNode.profileID)) {
            DWCi_SetMatchStatus(DWC_MATCH_STATE_CL_WAIT_RESV);
            if (DWCi_HandleMatchCommandError(DWCi_SendResvCommand(DWCi_GetMatchCnt()->serverNode.profileID, FALSE))) {
                return FALSE;
            }
        }
        return TRUE;
    }

    DWCi_GetMatchCnt()->reqProfileID = 0;
    return DWCi_HandleSBError(DWCi_SBUpdateAsync(DWCi_GetMatchCnt()->reqProfileID)) == 0;
}

static void DWCi_StartSuspendRequest(int suspend, DWCSuspendCallback callback, void* param) {

    DWCi_GetMatchCnt()->suspendRequestAcknowledged = FALSE;
    DWCi_GetMatchCnt()->requestedSuspendState = suspend;
    DWCi_GetMatchCnt()->suspendCallback = callback;
    DWCi_GetMatchCnt()->suspendParam = param;
    DWCi_GetMatchCnt()->lastSuspendRequestTick = 0;
    DWCi_GetMatchCnt()->suspendStartTick = DWCi_Np_GetTick();
    DWCi_GetMatchCnt()->suspendRequestPending = TRUE;
}

BOOL DWCi_RequestSuspendMatchAsync(BOOL suspend, DWCSuspendCallback callback, void* param) {
    if (DWCi_IsError() || stpMatchCnt == NULL || DWCi_GetHostState() == DWC_MATCH_ROLE_NONE ||
        (DWC_GetState() != DWC_STATE_MATCHING && DWC_GetState() != DWC_STATE_CONNECTED) ||
            DWCi_GetHostState() == DWC_MATCH_ROLE_NONE ||
        (DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_SV_WAITING &&
         DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_CL_WAITING) ||
        callback == NULL || !DWCi_GetMatchCnt()->matchingComplete) {
        DWC_Printf(DWC_REPORTFLAG_ERROR, "but ignored.\n");
        return FALSE;
    }

    if (DWCi_GetMatchCnt()->suspendRequestPending) {
        DWC_Printf(DWC_REPORTFLAG_ERROR, "***<SUSPEND> suspend process(%s) has not ended yet!\n",
                    DWCi_GetMatchCnt()->requestedSuspendState ? "TRUE" : "FALSE");
        return FALSE;
    }
    if (suspend != DWCi_GetMatchCnt()->requestedSuspendState) {
        DWCi_StartSuspendRequest(suspend, callback, param);
    }
    return TRUE;
}

BOOL DWCi_RequestSuspendMatchProcess(void) {
    int request;
    BOOL isSuspended;

    if (!DWCi_GetMatchCnt()->suspendRequestPending) {
        return FALSE;
    }
    if (DWCi_GetMatchCnt()->restartSuspendRequest) {
        DWCi_StartSuspendRequest(DWCi_GetMatchCnt()->requestedSuspendState, DWCi_GetMatchCnt()->suspendCallback,
                                 DWCi_GetMatchCnt()->suspendParam);
        DWCi_GetMatchCnt()->restartSuspendRequest = FALSE;
    }

    request = DWCi_GetMatchCnt()->requestedSuspendState;
    if (request == SUSPEND_NONE) {
        return FALSE;
    }

    isSuspended = DWC_GetSuspendMatch();
    if ((request && isSuspended) || (!request && !isSuspended)) {
        DWC_Printf(DWC_REPORTFLAG_RECV_INFO, "suspend Match(%s) completed!\n", request ? "TRUE" : "FALSE");
        if (DWCi_GetMatchCnt()->suspendCallback != NULL) {
            DWCi_GetMatchCnt()->suspendCallback(0, DWCi_GetMatchCnt()->requestedSuspendState,
                                                DWCi_GetMatchCnt()->suspendParam);
        }
        qr2_send_statechanged(DWCi_GetMatchCnt()->qr2Obj);
        DWCi_GetMatchCnt()->requestedSuspendState = SUSPEND_NONE;
        DWCi_GetMatchCnt()->suspendRequestPending = FALSE;
        return TRUE;
    }

    DWCi_RequestSuspendMatch(request);
    return TRUE;
}

BOOL DWCi_RequestSuspendMatch(BOOL suspend) {
    if (DWCi_GetHostState() == DWC_MATCH_ROLE_SERVER) {
        return DWCi_ProcessRequestMatch(DWCi_GetLocalNode()->aid, suspend, 0);
    }
    if (DWCi_GetMatchCnt()->state != DWC_MATCH_STATE_CL_WAITING) {
        return TRUE;
    }
    if (DWCi_GetMatchCnt()->suspendRequestAcknowledged &&
        DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->lastSuspendRequestTick) < DWCi_GetMatchCnt()->suspendRetryInterval) {
        return TRUE;
    }

    if (DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - DWCi_GetMatchCnt()->lastSuspendRequestTick) > 3000) {
        const DWCMatchControl* control = DWCi_GetMatchCnt();
        DWCNodeInfo* ownNode = DWCi_NodeInfoList_GetNodeInfoForProfileID(control->profileID);
        DWCNodeInfo* server = DWCi_NodeInfoList_GetNodeInfoForIndex(0);
        u32 data[4];

        data[0] = DWCi_HtoLEl(control->profileID);
        data[1] = 0;
        data[2] = DWCi_HtoLEl(suspend);
        data[3] = DWCi_HtoLEl(ownNode->aid);
        if (DWCi_HandleMatchCommandError(DWCi_SendMatchCommand(DWC_MATCH_COMMAND_SUSPEND_MATCH, server->profileID,
                                                               server->publicIP,
                                         server->publicPort, data, 4))) {
            return FALSE;
        }
        DWCi_GetMatchCnt()->lastSuspendRequestTick = DWCi_Np_GetTick();
        DWCi_GetMatchCnt()->suspendRetryInterval = 3000;
    }
    return TRUE;
}

// TRUE while the clients look for a new server.
BOOL DWCi_IsServerChanging(void) {
    return DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_SVDOWN_1 ||
        DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_SVDOWN_2 ||
           DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_SVDOWN_3;
}

void DWCi_SetMatchStatus(DWCMatchState state) {
    DWCMatchControl* control = DWCi_GetMatchCnt();

    if (control->state != state) {
        DWCMatchState oldState = DWCi_GetMatchCnt()->state;
        s64 oldTime = stStateChangedTick;
        int time;
        int seconds;

        stStateChangedTick = DWCi_Np_GetTick();
        time = DWCi_Np_TicksToMilliSeconds(stStateChangedTick - oldTime);
        seconds = time / 1000;
        time = (time - seconds + 50) / 100;
        DWC_Printf(DWC_REPORTFLAG_INFO, "status changed %s(%d.%d sec) -> %s\n", DWCi_GetMatchStateName(oldState),
                   seconds, time, DWCi_GetMatchStateName(state));
    }
    DWCi_GetMatchCnt()->state = state;
}

BOOL DWCi_IsServerChangeEnabled(void) {
    return DWCi_GetMatchCnt()->topology != 1;
}

void DWCi_NodeInfoList_Clear(void) {
    memset(&DWCi_GetMatchCnt()->nodeList, 0, sizeof(DWCi_GetMatchCnt()->nodeList));
}

int DWCi_NodeInfoList_GetCount(void) {
    return DWCi_GetMatchCnt()->nodeList.count;
}

BOOL DWCi_NodeInfoList_RemoveAID(u8 aid) {
    int i;
    int j;

    if (DWCi_GetMatchCnt()->nodeList.count == 0) {
        return FALSE;
    }

    for (i = 0; i < DWCi_GetMatchCnt()->nodeList.count; i++) {
        if (aid == DWCi_GetMatchCnt()->nodeList.nodes[i].aid) {
            break;
        }
    }
    if (i == DWCi_GetMatchCnt()->nodeList.count) {
        return FALSE;
    }

    for (j = i; j < DWCi_GetMatchCnt()->nodeList.count - 1; j++) {
        DWCi_GetMatchCnt()->nodeList.nodes[j] = DWCi_GetMatchCnt()->nodeList.nodes[j + 1];
    }
    DWCi_GetMatchCnt()->nodeList.count--;
    return TRUE;
}

BOOL DWCi_NodeInfoList_RemoveProfileID(int profileId) {
    int i;
    int j;

    if (DWCi_GetMatchCnt()->nodeList.count == 0) {
        return FALSE;
    }

    for (i = 0; i < DWCi_GetMatchCnt()->nodeList.count; i++) {
        if (profileId == DWCi_GetMatchCnt()->nodeList.nodes[i].profileID) {
            break;
        }
    }
    if (i == DWCi_GetMatchCnt()->nodeList.count) {
        return FALSE;
    }

    for (j = i; j < DWCi_GetMatchCnt()->nodeList.count - 1; j++) {
        DWCi_GetMatchCnt()->nodeList.nodes[j] = DWCi_GetMatchCnt()->nodeList.nodes[j + 1];
    }
    DWCi_GetMatchCnt()->nodeList.count--;
    return TRUE;
}

DWCNodeInfo* DWCi_NodeInfoList_GetServerNodeInfo(void) {
    if (DWCi_GetMatchCnt()->nodeList.count >= 1) {
        return &DWCi_GetMatchCnt()->nodeList.nodes[0];
    }
    return NULL;
}

DWCNodeInfo* DWCi_NodeInfoList_GetNodeInfoForIndex(int index) {
    if (index >= 0 && index < DWCi_GetMatchCnt()->nodeList.count) {
        return &DWCi_GetMatchCnt()->nodeList.nodes[index];
    }
    return NULL;
}

DWCNodeInfo* DWCi_NodeInfoList_GetNodeInfoForProfileID(int profileId) {
    int i;

    for (i = 0; i < DWCi_GetMatchCnt()->nodeList.count; i++) {
        if (profileId == DWCi_GetMatchCnt()->nodeList.nodes[i].profileID) {
            return &DWCi_GetMatchCnt()->nodeList.nodes[i];
        }
    }
    return NULL;
}

DWCNodeInfo* DWCi_NodeInfoList_GetNodeInfoForAID(u8 aid) {
    int i;

    for (i = 0; i < DWCi_GetMatchCnt()->nodeList.count; i++) {
        if (aid == DWCi_GetMatchCnt()->nodeList.nodes[i].aid) {
            return &DWCi_GetMatchCnt()->nodeList.nodes[i];
        }
    }
    return NULL;
}

// Time at which this console gives up the server; later for the consoles that joined last.
s64 DWCi_GetNextMeshMakeTryTick(void) {
    DWCNodeInfo* ownNode = DWCi_GetLocalNode();
    s64 time = DWCi_Np_GetTick();
    int connectedNum = 0;
    int ownIndex = 0;

    time += DWCi_Np_MilliSecondsToTicks(3000);
    if (DWCi_GetMatchCnt()->nodeList.count > 2) {
        int i;

        for (i = 1; i < DWCi_GetMatchCnt()->nodeList.count; i++) {
            DWCNodeInfo* node = DWCi_NodeInfoList_GetNodeInfoForIndex(i);

            if (ownNode == node) {
                ownIndex = i;
            } else {
                DWCi_GetGT2Connection(node->aid);
                if (DWCi_GetGT2Connection(node->aid) != NULL) {
                    connectedNum++;
                }
            }
        }
    }
    time += connectedNum * DWCi_Np_MilliSecondsToTicks(3000);
    time += DWCi_Np_MilliSecondsToTicks((DWCi_GetMatchCnt()->nodeList.count - 1 - ownIndex) * 6000);
    return time;
}

// Ends the connection between two clients. TRUE if there was one.
BOOL DWCi_StopMeshMaking(void) {
    DWC_Printf(DWC_REPORTFLAG_INFO, "mesh making stat(%d)\n", DWCi_GetMatchCnt()->meshConnecting);
    if (!DWCi_GetMatchCnt()->meshConnecting) {
        return FALSE;
    }

    DWCi_GetMatchCnt()->meshConnecting = FALSE;
    DWCi_GetMatchCnt()->meshState = DWCi_GetMatchCnt()->state;
    DWC_Printf(DWC_REPORTFLAG_INFO, "temp new node info validity(%d)\n", DWCi_GetMatchCnt()->serverNode.profileID != 0
               ? 1 : 0);
    if (DWCi_GetMatchCnt()->serverNode.profileID != 0) {
        DWC_Printf(DWC_REPORTFLAG_INFO, "stop mesh create.(aid:%2d pid:%u)\n", DWCi_GetMatchCnt()->serverNode.aid,
                    DWCi_GetMatchCnt()->serverNode.profileID);
        DWCi_GetMatchCnt()->meshNode = DWCi_GetMatchCnt()->serverNode;
    } else {
        memset(&DWCi_GetMatchCnt()->meshNode, 0, sizeof(DWCi_GetMatchCnt()->meshNode));
    }

    if (DWCi_GetMatchCnt()->nnInfo.cookie != 0) {
        NNCancel(DWCi_GetMatchCnt()->nnInfo.cookie);
        DWCi_GetMatchCnt()->nnInfo.cookie = 0;
        DWCi_GetMatchCnt()->nnRecvCount = 0;
        DWCi_GetMatchCnt()->nnLastCookie = 0;
        DWCi_GetMatchCnt()->nnFailedTime = 0;
    }

    if (DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_WAIT_RESV ||
        DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_NN ||
        DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_CL_GT2 || DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SV_OWN_NN ||
        DWCi_GetMatchCnt()->state == DWC_MATCH_STATE_SV_OWN_GT2) {
        if (DWCi_GetMatchCnt()->reqProfileID != 0 && DWCi_HandleMatchCommandError(DWCi_CancelReservation())) {
            memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
            return TRUE;
        }
        DWCi_GetMatchCnt()->qr2IsReserved = FALSE;
        DWCi_GetMatchCnt()->qr2Reservation = 0;
    }
    memset(&DWCi_GetMatchCnt()->serverNode, 0, sizeof(DWCi_GetMatchCnt()->serverNode));
    return TRUE;
}

static const char* DWCi_GetMatchStateName(DWCMatchState state) {
    static const char* sNames[DWC_MATCH_STATE_NUM] = {
        "DWC_MATCH_STATE_INIT",
        "DWC_MATCH_STATE_CL_WAITING",
        "DWC_MATCH_STATE_CL_SEARCH_HOST",
        "DWC_MATCH_STATE_CL_WAIT_RESV",
        "DWC_MATCH_STATE_CL_SEARCH_EVAL_HOST",
        "DWC_MATCH_STATE_CL_NN",
        "DWC_MATCH_STATE_CL_GT2",
        "DWC_MATCH_STATE_CL_CANCEL_SYN",
        "DWC_MATCH_STATE_CL_SYN",
        "DWC_MATCH_STATE_CL_SVDOWN_1",
        "DWC_MATCH_STATE_CL_SVDOWN_2",
        "DWC_MATCH_STATE_CL_SVDOWN_3",
        "DWC_MATCH_STATE_CL_SEARCH_GROUPID_HOST",
        "DWC_MATCH_STATE_SV_WAITING",
        "DWC_MATCH_STATE_SV_OWN_NN",
        "DWC_MATCH_STATE_SV_OWN_GT2",
        "DWC_MATCH_STATE_SV_WAIT_CL_LINK",
        "DWC_MATCH_STATE_SV_CANCEL_SYN",
        "DWC_MATCH_STATE_SV_CANCEL_SYN_WAIT",
        "DWC_MATCH_STATE_SV_SYN",
        "DWC_MATCH_STATE_SV_SYN_WAIT",
        "DWC_MATCH_STATE_WAIT_CLOSE",
        "DWC_MATCH_STATE_SEARCH_OWN",
        "DWC_MATCH_STATE_SV_SYN_CLOSE_WAIT",
    };

    return sNames[state];
}

BOOL DWCi_IsFullMesh(void) {
    return DWCi_GetMatchCnt()->topology == 2;
}

BOOL DWCi_IsLockedBuddyStatus(const GPBuddyStatus* status) {
    char value[4] = { 0 };

    if (DWC_GetCommonValueString("LCK", value, sizeof(value), status->statusString, '/') > 0) {
        return (u8)strtoul(value, NULL, 10);
    }
    return FALSE;
}

void DWCi_SetMatchProfileID(int profileId) {
    DWCi_GetMatchCnt()->profileID = profileId;
}

void DWCi_RegisterMatchQR2Keys(void) {
    qr2_register_keyA(DWC_QR2_PID_KEY, DWC_QR2_PID_KEY_STR);
    qr2_register_keyA(DWC_QR2_MATCH_TYPE_KEY, DWC_QR2_MATCH_TYPE_KEY_STR);
    qr2_register_keyA(DWC_QR2_MATCH_VER_KEY, DWC_QR2_MATCH_VER_KEY_STR);
    qr2_register_keyA(DWC_QR2_MATCH_EVAL_KEY, DWC_QR2_MATCH_EVAL_KEY_STR);
    qr2_register_keyA(DWC_QR2_GROUP_ID_KEY, DWC_QR2_GROUP_ID_KEY_STR);
    qr2_register_keyA(DWC_QR2_HOST_STATE_KEY, DWC_QR2_HOST_STATE_KEY_STR);
    qr2_register_keyA(DWC_QR2_SUSPEND_KEY, DWC_QR2_SUSPEND_KEY_STR);
}

DWCMatchControl* stpMatchCnt = NULL;

void DWCi_FreeNegotiateList(void) {
    NNCancel(DWCi_GetMatchCnt()->nnInfo.cookie);
    if (!s_nnProcessing) {
        NNFreeNegotiateList();
    } else {
        s_needNNFree = TRUE;
    }
}
