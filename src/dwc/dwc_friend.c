// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "dwc/dwc_friend.h"

#include "dwc/dwc_common.h"
#include "dwc/dwc_error.h"
#include "dwc/dwc_login.h"
#include "dwc/dwc_match.h"
#include "dwc/dwc_memfunc.h"
#include "dwc/dwc_nonport.h"
#include "dwc/dwc_report.h"

#include "gpi.h"
#include "gstats.h"
#include "gpersist.h"
#include <stdlib.h>
#include <string.h>


static DWCFriendControl* stpFriendCnt;
static int stPersState;
static BOOL s_bInPersistThink;
static BOOL s_bNeedCloseStatsConnection;
static BOOL s_bInCloseStatsConnection;

static void DWCi_UpdateFriendReq(DWCAccount* list, int listLength);
static BOOL DWCi_RefreshFriendListForth(DWCAccount* list, int index, int profileId);
static int DWCi_RefreshFriendListAll(DWCAccount* list, int listLength, int profileId);
static GPResult DWCi_HandleGPError(GPResult result);
static int DWCi_HandlePersError(int result);
static void DWCi_GPProfileSearchCallback(GPConnection* connection, GPProfileSearchResponseArg* arg, void* param);
static void DWCi_GPGetInfoCallback_RecvBuddyRequest(GPConnection* connection, GPGetInfoResponseArg* arg, void* param);
static void DWCi_GPGetInfoCallback_RecvAuthMessage(GPConnection* connection, GPGetInfoResponseArg* arg, void* param);
static void DWCi_PersAuthCallback(int localId, int profileId, int authenticated, char* message, void* instance);
static void DWCi_PersDataSaveCallback(int localId, int profileId, persisttype_t type, int index, int success, time_t modified,
                        void* instance);
static void DWCi_GPGetReverseBuddiesCallback(GPConnection* connection, GPGetReverseBuddiesListResponseArg* arg,
                                             void* param);

// Ends the update of the servers without a result.
static void DWCi_CloseFriendProcess(void) {
    if (stpFriendCnt == NULL) {
        return;
    }

    stpFriendCnt->state = DWC_FRIEND_STATE_INIT;
    stpFriendCnt->buddyUpdateState = DWC_BUDDY_UPDATE_STATE_WAIT;
    stpFriendCnt->svUpdateComplete = 0;
}

// Lets the GP connection work, but not too often.
static GPResult DWCi_GPProcess(void) {
    GPResult result = GP_NO_ERROR;

    if (DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - stpFriendCnt->lastGpProcess) >= DWC_GP_PROCESS_INTERVAL) {
        stpFriendCnt->gpProcessCount++;
        result = gpProcess(stpFriendCnt->pGpObj);
        stpFriendCnt->lastGpProcess = DWCi_Np_GetTick();
    }

    return result;
}

static void DWCi_GPSendBuddyRequest(int profileId) {
    DWCi_HandleGPError(gpSendBuddyRequest(stpFriendCnt->pGpObj, profileId, ""));
    DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, "Send buddy request to %u\n", profileId);
}

// Removes an entry of the list because it is the same friend as another one.
static void DWCi_DeleteFriendFromList(DWCAccount* list, int index, int sourceIndex) {
    if (stpFriendCnt == NULL) {
        return;
    }

    memset(&list[index], 0, sizeof(DWCAccount));
    if (stpFriendCnt->deleteCallback != NULL) {
        stpFriendCnt->deleteCallback(index, sourceIndex, stpFriendCnt->deleteParam);
    }
}

static void DWCi_CallBuddyFriendCallback(int index) {
    DWCi_SetFriendAuthorized(&stpFriendCnt->friendList[index], TRUE);
    if (DWC_IsBuddyFriendData(&stpFriendCnt->friendList[index])) {
        DWCi_SetMutualBuddyFlag(&stpFriendCnt->friendList[index], TRUE);
    }

    if (stpFriendCnt->buddyCallback != NULL && stpFriendCnt->state != DWC_FRIEND_STATE_PERS_LOGIN) {
        stpFriendCnt->buddyCallback(index, stpFriendCnt->buddyParam);
    }

    if (stpFriendCnt->statusCallback != NULL) {
        GPBuddyStatus status;
        u8 state = DWC_GetFriendStatusSC(&stpFriendCnt->friendList[index], NULL, NULL, status.locationString);

        stpFriendCnt->statusCallback(index, state, status.locationString, stpFriendCnt->statusParam);
    }
}

static void DWCi_EndUpdateServers(void) {
    stpFriendCnt->updateCallback(DWC_ERROR_NONE, stpFriendCnt->friendListChanged, stpFriendCnt->updateParam);
    stpFriendCnt->state = DWC_FRIEND_STATE_LOGON;
}

static void DWCi_AddPersCallbackLevel(void) {
    if (stpFriendCnt->persCallbackLevel == -1) {
        DWCi_StopFriendProcess(DWC_ERROR_FATAL, DWC_ECODE_SEQ_FRIEND + DWC_ECODE_TYPE_UNEXPECTED);
    } else {
        stpFriendCnt->persCallbackLevel++;
    }
}

static void DWCi_SubPersCallbackLevel(void) {
    if (stpFriendCnt->persCallbackLevel == 0) {
        DWCi_StopFriendProcess(DWC_ERROR_FATAL, DWC_ECODE_SEQ_FRIEND + DWC_ECODE_TYPE_UNEXPECTED);
    } else {
        stpFriendCnt->persCallbackLevel--;
    }
}

u8 DWC_GetFriendStatus(const DWCAccount* account, char* statusString) {
    return DWC_GetFriendStatusSC(account, NULL, NULL, statusString);
}

u8 DWC_GetFriendStatusSC(const DWCAccount* account, u8* maxEntry, u8* numEntry, char* statusString) {
    GPBuddyStatus buddyStatus;
    char text[4];

    if (DWCi_GetFriendBuddyStatus(account, &buddyStatus)) {
        u8 status;

        if (buddyStatus.status == 6) {
            if (maxEntry != NULL) {
                if (DWC_GetCommonValueString(DWC_GP_SSTR_KEY_MATCH_SC_MAX, text, sizeof(text), buddyStatus.statusString,
                                             '/') > 0) {
                    *maxEntry = (u8)strtoul(text, NULL, 10);
                } else {
                    *maxEntry = 0;
                }
            }
            if (numEntry != NULL) {
                if (DWC_GetCommonValueString(DWC_GP_SSTR_KEY_MATCH_SC_NUM, text, sizeof(text), buddyStatus.statusString,
                                             '/') > 0) {
                    *numEntry = (u8)strtoul(text, NULL, 10);
                } else {
                    *numEntry = 0;
                }
            }
        } else {
            if (maxEntry != NULL) {
                *maxEntry = 0;
            }
            if (numEntry != NULL) {
                *numEntry = 0;
            }
        }

        if (statusString != NULL) {
            strcpy(statusString, buddyStatus.locationString);
        }

        status = (u8)buddyStatus.status;
        if (DWCi_IsLockedBuddyStatus(&buddyStatus)) {
            status = 2;
        }
        return status;
    }

    if (maxEntry != NULL) {
        *maxEntry = 0;
    }
    if (numEntry != NULL) {
        *numEntry = 0;
    }
    return 0;
}

BOOL DWC_SetOwnStatusString(const char* statusString) {
    if (stpFriendCnt == NULL || !DWCi_CheckLogin()) {
        return FALSE;
    }

    return DWCi_SetGPStatus(DWC_GP_STATUS_NO_CHANGE, NULL, statusString) == GP_NO_ERROR;
}

BOOL DWC_GetOwnStatusString(char* statusString) {
    if (stpFriendCnt == NULL || *stpFriendCnt->pGpObj == NULL || statusString == NULL) {
        return FALSE;
    }

    strcpy(statusString, ((GPIConnection*)*stpFriendCnt->pGpObj)->lastLocationString);
    return TRUE;
}

BOOL DWC_CanChangeFriendList(void) {
    if (stpFriendCnt != NULL &&
        (stpFriendCnt->buddyUpdateState == DWC_BUDDY_UPDATE_STATE_CHECK ||
         stpFriendCnt->buddyUpdateState == DWC_BUDDY_UPDATE_STATE_PSEARCH)) {
        return FALSE;
    }

    return TRUE;
}

void DWC_DeleteBuddyFriendData(DWCAccount* account) {
    int profileId;

    if (stpFriendCnt != NULL && DWCi_CheckLogin() && DWCi_GetUserData() != NULL &&
        (profileId = DWC_GetGsProfileId(DWCi_GetUserData(), account)) != 0 && profileId != -1 &&
        gpIsBuddy(stpFriendCnt->pGpObj, profileId)) {
        gpDeleteBuddy(stpFriendCnt->pGpObj, profileId);
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "DWC_DeleteBuddyFriendData : Deleted buddy.\n");
    } else {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "DWC_DeleteBuddyFriendData : Only clear data.\n");
    }

    memset(account, 0, sizeof(DWCAccount));
}

BOOL DWC_SetBuddyFriendCallback(DWCBuddyFriendCallback callback, void* param) {
    if (stpFriendCnt == NULL) {
        return FALSE;
    }

    stpFriendCnt->buddyCallback = callback;
    stpFriendCnt->buddyParam = param;
    return TRUE;
}

// Removed by the linker. Reconstructed from its two helpers, DWCi_HandlePersError and DWCi_PersAuthCallback, which
// need a caller; the name and body are not proven. Logs in to the server for the data of the players.
BOOL DWC_LoginToStorageServerAsync(const char* authToken, const char* partnerChallenge) {
    char response[33];

    if (stpFriendCnt == NULL || DWCi_IsError() || !DWCi_CheckLogin() || stPersState != DWC_PERS_STATE_INIT) {
        return FALSE;
    }

    if (DWCi_HandlePersError(InitStatsConnection(0)) != GE_NOERROR) {
        return FALSE;
    }

    stPersState = DWC_PERS_STATE_LOGIN;
    GenerateAuth(GetChallenge(NULL), partnerChallenge, response);
    PreAuthenticatePlayerPartner(0, authToken, response, DWCi_PersAuthCallback, NULL);
    return TRUE;
}

static inline void DWCi_SetPersistDataValuesAsync(int profileId, persisttype_t type, int index, char* data,
                                                  void* param) {
    DWCi_AddPersCallbackLevel();

    SetPersistDataValues(0, profileId, type, index, data, DWCi_PersDataSaveCallback, param);
}

BOOL DWC_SavePublicDataAsync(char* data, void* param) {
    if (stPersState != DWC_PERS_STATE_CONNECTED || DWCi_IsError() || stpFriendCnt == NULL) {
        return FALSE;
    }

    DWCi_SetPersistDataValuesAsync(stpFriendCnt->profileID, pd_public_rw, 0, data, param);
    return TRUE;
}

void DWCi_FriendInit(DWCFriendControl* control, GPConnection* connection, const wchar_t* playerName, DWCAccount* list,
                 int listLength) {
    int i;

    stpFriendCnt = control;
    stpFriendCnt->state = DWC_FRIEND_STATE_INIT;
    stpFriendCnt->pGpObj = connection;
    stpFriendCnt->gpProcessCount = 0;
    stpFriendCnt->lastGpProcess = 0;
    stpFriendCnt->friendListLen = listLength;
    stpFriendCnt->friendList = list;
    stpFriendCnt->buddyUpdateIdx = 0;
    stpFriendCnt->friendListChanged = FALSE;
    stpFriendCnt->buddyUpdateState = DWC_BUDDY_UPDATE_STATE_WAIT;
    stpFriendCnt->svUpdateComplete = 0;
    stpFriendCnt->persCallbackLevel = 0;
    stpFriendCnt->profileID = 0;
    stpFriendCnt->playerName = playerName;
    stpFriendCnt->updateCallback = NULL;
    stpFriendCnt->updateParam = NULL;
    stpFriendCnt->statusCallback = NULL;
    stpFriendCnt->statusParam = NULL;
    stpFriendCnt->deleteCallback = NULL;
    stpFriendCnt->deleteParam = NULL;
    stpFriendCnt->buddyCallback = NULL;
    stpFriendCnt->buddyParam = NULL;
    stpFriendCnt->persLoginCallback = NULL;
    stpFriendCnt->persLoginParam = NULL;
    stpFriendCnt->saveCallback = NULL;
    stpFriendCnt->loadCallback = NULL;
    stpFriendCnt->reverseBuddyTargets = NULL;

    for (i = 0; i < listLength; i++) {
        DWCi_SetFriendRequestSent(&stpFriendCnt->friendList[i], FALSE);
    }
}

void DWCi_FriendProcess(void) {
    int count;
    int i;
    int j;

    if (stpFriendCnt == NULL || DWCi_IsError()) {
        return;
    }

    if (stpFriendCnt->friendList == NULL) {
        if (stpFriendCnt->pGpObj != NULL && *stpFriendCnt->pGpObj != NULL) {
            DWCi_GPProcess();
        }
        return;
    }

    if (stpFriendCnt->persCallbackLevel != 0 || IsStatsConnected()) {
        s_bInPersistThink = TRUE;
        s_bNeedCloseStatsConnection = FALSE;
        if (!PersistThink()) {
            s_bInPersistThink = FALSE;
            DWC_Printf(DWC_REPORTFLAG_WARNING, "Connection to the stats server was lost\n");
        }
        s_bInPersistThink = FALSE;
        if (s_bNeedCloseStatsConnection == TRUE) {
            s_bNeedCloseStatsConnection = FALSE;
            CloseStatsConnection();
        }
    }

    if (stpFriendCnt->pGpObj != NULL && *stpFriendCnt->pGpObj != NULL) {
        if (DWCi_GPProcess() != GP_NO_ERROR) {
            return;
        }
        if (stpFriendCnt->state == DWC_FRIEND_STATE_INIT) {
            return;
        }

        if (stpFriendCnt->friendList != NULL && stpFriendCnt->buddyUpdateState != DWC_BUDDY_UPDATE_STATE_COMPLETE &&
            stpFriendCnt->gpProcessCount > DWC_FRIEND_UPDATE_WAIT_COUNT) {
            if (stpFriendCnt->buddyUpdateState == DWC_BUDDY_UPDATE_STATE_WAIT ||
                stpFriendCnt->buddyUpdateState == DWC_BUDDY_UPDATE_STATE_CHECK) {
                DWCi_UpdateFriendReq(stpFriendCnt->friendList, stpFriendCnt->friendListLen);
            }
            if (stpFriendCnt->buddyUpdateIdx >= stpFriendCnt->friendListLen) {
                stpFriendCnt->buddyUpdateState = DWC_BUDDY_UPDATE_STATE_COMPLETE;
                stpFriendCnt->svUpdateComplete++;
            }
        }
    }

    if (stpFriendCnt->svUpdateComplete >= 2) {
        if (stpFriendCnt->pGpObj != NULL && *stpFriendCnt->pGpObj != NULL) {
            count = 0;
            for (i = 0; i < stpFriendCnt->friendListLen; i++) {
                if (DWC_GetFriendDataType(&stpFriendCnt->friendList[i]) == DWC_FRIENDDATA_GS_PROFILE_ID) {
                    count++;
                }
            }

            if (count == 0) {
                stpFriendCnt->svUpdateComplete = 0;
                DWCi_EndUpdateServers();
                return;
            }

            stpFriendCnt->reverseBuddyTargets = DWC_Alloc(DWC_ALLOCTYPE_BASE, count * sizeof(GPProfile));
            if (stpFriendCnt->reverseBuddyTargets == NULL) {
                DWC_Printf(DWC_REPORTFLAG_DEBUG, "DWC_Alloc Error\n");
                DWCi_StopFriendProcess(DWC_ERROR_FATAL, DWC_ECODE_SEQ_FRIEND + DWC_ECODE_TYPE_ALLOC);
                return;
            }

            j = 0;
            for (i = 0; i < stpFriendCnt->friendListLen; i++) {
                if (DWC_GetFriendDataType(&stpFriendCnt->friendList[i]) == DWC_FRIENDDATA_GS_PROFILE_ID) {
                    stpFriendCnt->reverseBuddyTargets[j] = DWC_GetGsProfileId(DWCi_GetUserData(),
                                                                              &stpFriendCnt->friendList[i]);
                    j++;
                }
            }

            if (DWCi_HandleGPError(gpGetReversBuddiesList(stpFriendCnt->pGpObj, stpFriendCnt->reverseBuddyTargets,
                                                          count, GP_NON_BLOCKING,
                                                          (GPCallback)DWCi_GPGetReverseBuddiesCallback, NULL)) !=
                GP_NO_ERROR) {
                return;
            }
        }
        stpFriendCnt->svUpdateComplete = 0;
    }
}

BOOL DWCi_IsUpdatingServers(void) {
    return stpFriendCnt != NULL && stpFriendCnt->state == DWC_FRIEND_STATE_PERS_LOGIN;
}

void DWCi_UpdateServersAsync(const char* authToken, const char* partnerChallenge, DWCUpdateServersCallback updateCallback, void* updateParam,
                 DWCFriendStatusCallback statusCallback, void* statusParam, DWCDeleteFriendListCallback deleteCallback,
                 void* deleteParam) {
    stpFriendCnt->updateCallback = updateCallback;
    stpFriendCnt->updateParam = updateParam;
    stpFriendCnt->statusCallback = statusCallback;
    stpFriendCnt->statusParam = statusParam;
    stpFriendCnt->deleteCallback = deleteCallback;
    stpFriendCnt->deleteParam = deleteParam;
    stpFriendCnt->friendListChanged = FALSE;
    stpFriendCnt->buddyUpdateState = DWC_BUDDY_UPDATE_STATE_WAIT;
    stpFriendCnt->svUpdateComplete = 0;
    stpFriendCnt->buddyUpdateIdx = 0;
    stpFriendCnt->state = DWC_FRIEND_STATE_PERS_LOGIN;
    if (stpFriendCnt->friendList == NULL) {
        stpFriendCnt->svUpdateComplete++;
    }
    stpFriendCnt->svUpdateComplete++;
}

void DWCi_StopFriendProcess(int error, int code) {
    if (stpFriendCnt == NULL || error == DWC_ERROR_NONE) {
        return;
    }

    DWCi_SetError(error, code);
    if (DWCi_IsUpdatingServers()) {
        if (stpFriendCnt->reverseBuddyTargets != NULL) {
            DWC_Free(DWC_ALLOCTYPE_BASE, stpFriendCnt->reverseBuddyTargets, 0);
            stpFriendCnt->reverseBuddyTargets = NULL;
        }
        stpFriendCnt->updateCallback(error, stpFriendCnt->friendListChanged, stpFriendCnt->updateParam);
    }
    DWCi_CloseFriendProcess();
}

void DWCi_GPRecvBuddyRequestCallback(GPConnection* connection, GPRecvBuddyRequestArg* arg, void* param) {
    DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, "Received buddy request from %u\n", arg->profile);
    if (stpFriendCnt->friendList != NULL) {
        DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, "Begin to search gpInfo.\n");
        gpGetInfo(connection, arg->profile, GP_DONT_CHECK_CACHE, GP_NON_BLOCKING, (GPCallback)DWCi_GPGetInfoCallback_RecvBuddyRequest, NULL);
    }
}

BOOL DWCi_GPRecvBuddyAuthCallback(GPConnection* connection, GPRecvBuddyAuthArg* arg, void* param) {
    DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, "Received buddy authenticated message from %u.\n", arg->profile);
    DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, "Begin to search gpInfo.\n");
    gpGetInfo(connection, arg->profile, GP_DONT_CHECK_CACHE, GP_NON_BLOCKING, (GPCallback)DWCi_GPGetInfoCallback_RecvAuthMessage, NULL);
    return TRUE;
}

void DWCi_GPRecvBuddyStatusCallback(GPConnection* connection, GPRecvBuddyStatusArg* arg, void* param) {
    GPBuddyStatus status;
    int index;

    DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, "RECV update friend status. p:%d\n", arg->profile);

    index = DWCi_GetFriendListIndex(arg->profile);
    if (index == -1) {
        DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, " But from already deleted friend.\n");
        if (gpIsBuddy(connection, arg->profile)) {
            gpDeleteBuddy(connection, arg->profile);
            DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, " delete friend again.\n");
        }
    } else if (stpFriendCnt->statusCallback != NULL) {
        gpGetBuddyStatus(connection, arg->index, &status);
        stpFriendCnt->statusCallback(index, (u8)status.status, status.locationString, stpFriendCnt->statusParam);
    }
}

int DWCi_GetProfileIDFromList(int index) {
    int profileId;

    if (stpFriendCnt->friendList == NULL) {
        return 0;
    }

    profileId = DWC_GetGsProfileId(DWCi_GetUserData(), &stpFriendCnt->friendList[index]);
    if (!profileId || profileId == -1) {
        return 0;
    } else {
        return profileId;
    }
}

int DWCi_GetFriendListIndex(int profileId) {
    int i;

    if (stpFriendCnt == NULL || profileId == 0) {
        return -1;
    }

    for (i = 0; i < stpFriendCnt->friendListLen; i++) {
        if (profileId == DWCi_GetProfileIDFromList(i)) {
            return i;
        }
    }

    return -1;
}

void DWCi_InitGPProcessCount(void) {
    if (stpFriendCnt != NULL) {
        stpFriendCnt->gpProcessCount = 0;
        stpFriendCnt->lastGpProcess = DWCi_Np_GetTick();
    }
}

GPResult DWCi_SetGPStatus(int status, const char* statusString, const char* locationString) {
    if (stpFriendCnt == NULL || !DWCi_CheckLogin()) {
        return GP_NO_ERROR;
    }

    if (status == -1) {
        status = ((GPIConnection*)*stpFriendCnt->pGpObj)->lastStatusState;
    } else {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "Change GP status->status %d\n", status);
    }
    if (statusString == NULL) {
        statusString = ((GPIConnection*)*stpFriendCnt->pGpObj)->lastStatusString;
    } else {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "Change GP status->statusString %s\n", statusString);
    }
    if (locationString == NULL) {
        locationString = ((GPIConnection*)*stpFriendCnt->pGpObj)->lastLocationString;
    } else {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "Change GP status->locationString %s\n", locationString);
    }

    return gpSetStatus(stpFriendCnt->pGpObj, (GPEnum)status, statusString, locationString);
}

void DWCi_ShutdownFriend(void) {
    stpFriendCnt = NULL;
}

// Compares the friend list with the buddy list of the server and sends the requests that are missing.
static void DWCi_UpdateFriendReq(DWCAccount* list, int listLength) {
    GPBuddyStatus status;
    char userName[21];
    int numBuddies;
    int buddyIndex;
    int profileId;
    int j;

    if (stpFriendCnt->buddyUpdateState == DWC_BUDDY_UPDATE_STATE_WAIT) {
        DWCi_HandleGPError(gpGetNumBuddies(stpFriendCnt->pGpObj, &numBuddies));
        DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, "gpGetNumBuddies -> %d\n", numBuddies);

        for (buddyIndex = 0; buddyIndex < numBuddies; buddyIndex++) {
            DWCi_HandleGPError(gpGetBuddyStatus(stpFriendCnt->pGpObj, buddyIndex, &status));

            for (j = 0; j < listLength; j++) {
                if (status.profile == DWCi_GetProfileIDFromList(j)) {
                    if (!DWCi_IsBuddyFlagSet(&list[j])) {
                        DWC_SetGsProfileId(&list[j], status.profile);
                        DWCi_SetBuddyFriendData(&list[j]);
                        if (DWC_IsBuddyFriendData(&stpFriendCnt->friendList[j])) {
                            DWCi_SetMutualBuddyFlag(&stpFriendCnt->friendList[j], TRUE);
                        }
                        stpFriendCnt->friendListChanged = TRUE;
                    }
                    break;
                }
            }

            if (j == listLength) {
                DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, "Deleted buddy %u\n", status.profile);
                DWCi_HandleGPError(gpDeleteBuddy(stpFriendCnt->pGpObj, status.profile));
                numBuddies--;
                buddyIndex--;
            }
        }

        stpFriendCnt->buddyUpdateState = DWC_BUDDY_UPDATE_STATE_CHECK;
    }

    while (stpFriendCnt->buddyUpdateIdx < listLength) {
        if (!DWCi_IsFriendRequestSent(&list[stpFriendCnt->buddyUpdateIdx])) {
            profileId = DWCi_GetProfileIDFromList(stpFriendCnt->buddyUpdateIdx);
            if (profileId != 0) {
                if (!DWCi_RefreshFriendListForth(list, stpFriendCnt->buddyUpdateIdx, profileId)) {
                    DWCi_HandleGPError(gpGetBuddyIndex(stpFriendCnt->pGpObj, profileId, &buddyIndex));
                    if (buddyIndex == -1) {
                        DWCi_GPSendBuddyRequest(profileId);
                        DWCi_SetFriendRequestSent(&list[stpFriendCnt->buddyUpdateIdx], TRUE);
                    }
                }
            } else if (DWC_GetGsProfileId(DWCi_GetUserData(), &list[stpFriendCnt->buddyUpdateIdx]) == -1) {
                DWC_LoginIdToUserName(DWCi_GetUserData(), &list[stpFriendCnt->buddyUpdateIdx], userName);
                gpProfileSearch(stpFriendCnt->pGpObj, NULL, NULL, NULL, NULL, userName, 0, GP_NON_BLOCKING,
                                (GPCallback)DWCi_GPProfileSearchCallback, (void*)(intptr_t)stpFriendCnt->buddyUpdateIdx);
                DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, "Called gpProfileSearch().\n");
                stpFriendCnt->buddyUpdateState = DWC_BUDDY_UPDATE_STATE_PSEARCH;
                break;
            }
        }
        stpFriendCnt->buddyUpdateIdx++;
    }
}

// Deletes an entry if an earlier one is the same profile, or the other way round.
static BOOL DWCi_RefreshFriendListForth(DWCAccount* list, int index, int profileId) {
    int i;
    int otherId;

    if (DWC_GetFriendDataType(&list[index]) == DWC_FRIENDDATA_LOGIN_ID) {
        return FALSE;
    }

    for (i = 0; i < index; i++) {
        otherId = DWCi_GetProfileIDFromList(i);
        if (otherId != 0 && otherId == profileId) {
            DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, "Found same friend in the list [%d] & [%d], %d\n", i, index,
                        DWC_GetFriendDataType(&list[i]));
            if (DWCi_IsBuddyFlagSet(&list[index]) && !DWCi_IsBuddyFlagSet(&list[i])) {
                DWCi_DeleteFriendFromList(list, i, index);
            } else {
                DWCi_DeleteFriendFromList(list, index, i);
            }
            stpFriendCnt->friendListChanged = TRUE;
            return TRUE;
        }
    }

    return FALSE;
}

// Leaves one entry for each profile. Returns the index of the given profile.
static int DWCi_RefreshFriendListAll(DWCAccount* list, int listLength, int profileId) {
    int found = -1;
    int i;
    int j;
    int id;

    for (i = 0; i < listLength; i++) {
        id = DWCi_GetProfileIDFromList(i);
        if (id == 0) {
            continue;
        }

        if (id == profileId) {
            found = i;
        }

        for (j = i + 1; j < listLength; j++) {
            if (id == DWCi_GetProfileIDFromList(j)) {
                if (DWC_GetFriendDataType(&list[i]) == DWC_FRIENDDATA_FRIEND_KEY &&
                    DWC_GetFriendDataType(&list[j]) == DWC_FRIENDDATA_GS_PROFILE_ID) {
                    DWC_SetGsProfileId(&list[i], id);
                }
                if (DWCi_IsBuddyFlagSet(&list[j])) {
                    DWCi_SetBuddyFriendData(&list[i]);
                    if (DWC_IsBuddyFriendData(&stpFriendCnt->friendList[i])) {
                        DWCi_SetMutualBuddyFlag(&stpFriendCnt->friendList[i], TRUE);
                    }
                }
                DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, "Found same friend in the list [%d] & [%d], %d\n", i, j,
                            DWC_GetFriendDataType(&list[i]));
                DWCi_DeleteFriendFromList(list, j, i);
                stpFriendCnt->friendListChanged = TRUE;
            }
        }
    }

    return found;
}

BOOL DWCi_GetFriendBuddyStatus(const DWCAccount* account, GPBuddyStatus* status) {
    u8 ret;
    int buddyIdx = 0;
    int profileId;

    if (stpFriendCnt == NULL || !DWCi_CheckLogin()) {
        return FALSE;
    }

    profileId = DWC_GetGsProfileId(DWCi_GetUserData(), account);
    if (profileId > 0 && gpGetBuddyIndex(stpFriendCnt->pGpObj, profileId, &buddyIdx) != GP_NO_ERROR) {
        ret = FALSE;
    } else if (profileId <= 0 || buddyIdx == -1) {
        ret = FALSE;
    } else if (gpGetBuddyStatus(stpFriendCnt->pGpObj, buddyIdx, status) != GP_NO_ERROR) {
        ret = FALSE;
    } else {
        ret = TRUE;
    }
    return ret;
}

static GPResult DWCi_HandleGPError(GPResult result) {
    int error;
    int code;

    if (result == GP_NO_ERROR) {
        return GP_NO_ERROR;
    }

    DWC_Printf(DWC_REPORTFLAG_ERROR, "Friend, GP error %d\n", result);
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

    DWCi_StopFriendProcess(error, code + DWC_ECODE_SEQ_FRIEND + DWC_ECODE_GS_GP);
    return result;
}

// Removed by the linker. Reconstructed from the text at 0x807BD520; the name and body are not proven.
static int DWCi_HandlePersError(int result) {
    int error;
    int code;

    if (result == GE_NOERROR) {
        return GE_NOERROR;
    }

    DWC_Printf(DWC_REPORTFLAG_ERROR, "Friend, persistent error %d\n", result);
    switch (result) {
        case GE_NOSOCKET:
            error = DWC_ERROR_FATAL;
            code = DWC_ECODE_TYPE_ALLOC;
            break;
        case GE_NODNS:
        case GE_NOCONNECT:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_NETWORK;
            break;
        case GE_DATAERROR:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_SERVER;
            break;
        case GE_TIMEDOUT:
            error = DWC_ERROR_NETWORK;
            code = DWC_ECODE_TYPE_TIMEOUT;
            break;
    }

    DWCi_StopFriendProcess(error, code + DWC_ECODE_SEQ_FRIEND);
    return result;
}

static void DWCi_GPProfileSearchCallback(GPConnection* connection, GPProfileSearchResponseArg* arg, void* param) {
    int listIndex = (int)(intptr_t)param;
    int buddyIndex;
    int i;

    DWC_Printf(DWC_REPORTFLAG_DEBUG, "ProfileSearch: num:%d m:%x\n", arg->numMatches, arg->more);

    if (arg->result == GP_NO_ERROR && arg->numMatches != 0 &&
        DWC_GetFriendDataType(&stpFriendCnt->friendList[listIndex]) != DWC_FRIENDDATA_NODATA) {
        if (arg->numMatches > 1) {
            DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, "Happned to find %d profiles.\n", arg->numMatches);
        }

        if (stpFriendCnt->state != DWC_FRIEND_STATE_PERS_LOGIN) {
            return;
        }

        for (i = 0; i < arg->numMatches; i++) {
            if (DWCi_RefreshFriendListForth(stpFriendCnt->friendList, listIndex, arg->matches[i].profile)) {
                stpFriendCnt->buddyUpdateIdx++;
                stpFriendCnt->buddyUpdateState = DWC_BUDDY_UPDATE_STATE_CHECK;
                arg->more = GP_DONE;
                return;
            }
        }

        for (i = 0; i < arg->numMatches; i++) {
            DWCi_HandleGPError(gpGetBuddyIndex(connection, arg->matches[i].profile, &buddyIndex));
            if (buddyIndex == -1) {
                DWCi_GPSendBuddyRequest(arg->matches[i].profile);
                DWCi_SetFriendRequestSent(&stpFriendCnt->friendList[listIndex], TRUE);
            } else {
                DWC_SetGsProfileId(&stpFriendCnt->friendList[listIndex], arg->matches[0].profile);
                DWCi_SetBuddyFriendData(&stpFriendCnt->friendList[listIndex]);
                DWCi_CallBuddyFriendCallback(listIndex);
                stpFriendCnt->buddyUpdateIdx++;
                stpFriendCnt->buddyUpdateState = DWC_BUDDY_UPDATE_STATE_CHECK;
                arg->more = GP_DONE;
                stpFriendCnt->friendListChanged = TRUE;
                return;
            }
        }

        if (arg->more != GP_MORE) {
            stpFriendCnt->buddyUpdateIdx++;
            stpFriendCnt->buddyUpdateState = DWC_BUDDY_UPDATE_STATE_CHECK;
        } else {
            DWC_Printf(DWC_REPORTFLAG_DEBUG, "more profiles will come...\n");
        }
    } else {
        if (arg->result != GP_NO_ERROR) {
            if (DWCi_HandleGPError(arg->result) != GP_NO_ERROR) {
                return;
            }
        } else if (stpFriendCnt->state == DWC_FRIEND_STATE_PERS_LOGIN ||
                   DWC_GetFriendDataType(&stpFriendCnt->friendList[listIndex]) == DWC_FRIENDDATA_NODATA) {
            stpFriendCnt->buddyUpdateIdx++;
            stpFriendCnt->buddyUpdateState = DWC_BUDDY_UPDATE_STATE_CHECK;
        }
    }
}

static void DWCi_GPGetInfoCallback_RecvBuddyRequest(GPConnection* connection, GPGetInfoResponseArg* arg, void* param) {
    char userName[21];
    char gameCode[5];
    int i;
    BOOL found = FALSE;
    BOOL established = FALSE;

    if (arg->result != GP_NO_ERROR) {
        DWC_Printf(DWC_REPORTFLAG_LOGIN, " ERROR: GetInfo Req. why??? : %d\n", arg->result);
        return;
    }

    DWC_Printf(DWC_REPORTFLAG_DEBUG, "GetInfo Req: profileID %u, lastname '%s'.\n", arg->profile, arg->lastname);

    for (i = 0; i < stpFriendCnt->friendListLen; i++) {
        if (DWC_GetFriendDataType(&stpFriendCnt->friendList[i]) == DWC_FRIENDDATA_LOGIN_ID) {
            DWC_LoginIdToUserName(DWCi_GetUserData(), &stpFriendCnt->friendList[i], userName);
            if (strcmp(userName, arg->lastname) == 0) {
                if (DWC_IsBuddyFriendData(&stpFriendCnt->friendList[i])) {
                    established = TRUE;
                }
                gpAuthBuddyRequest(connection, arg->profile);
                DWC_SetGsProfileId(&stpFriendCnt->friendList[i], arg->profile);
                found = TRUE;
                DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, "Auth buddy request from %u, friend[%d]mp.\n", arg->profile, i);
            }
        } else if (DWC_GetFriendDataType(&stpFriendCnt->friendList[i]) == DWC_FRIENDDATA_GS_PROFILE_ID ||
                   DWC_GetFriendDataType(&stpFriendCnt->friendList[i]) == DWC_FRIENDDATA_FRIEND_KEY) {
            u32 code = DWCi_GetUserData()->mGameCode;

            snprintf(gameCode, sizeof(gameCode), "%c%c%c%c", code >> 24, (code >> 16) & 0xFF, (code >> 8) & 0xFF,
                     code & 0xFF);
            if (arg->profile == DWC_GetGsProfileId(DWCi_GetUserData(), &stpFriendCnt->friendList[i]) &&
                memcmp(gameCode, arg->lastname + 9, 4) == 0) {
                if (DWC_IsBuddyFriendData(&stpFriendCnt->friendList[i])) {
                    established = TRUE;
                }
                gpAuthBuddyRequest(connection, arg->profile);
                found = TRUE;
                DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, "Auth buddy request from %u, friend[%d]gs.\n", arg->profile, i);
            }
        }
    }

    if (found) {
        DWCi_GPSendBuddyRequest(arg->profile);
        i = DWCi_RefreshFriendListAll(stpFriendCnt->friendList, stpFriendCnt->friendListLen, arg->profile);
        DWCi_SetFriendAuthorized(&stpFriendCnt->friendList[i], TRUE);
        if (DWC_IsBuddyFriendData(&stpFriendCnt->friendList[i])) {
            DWCi_SetMutualBuddyFlag(&stpFriendCnt->friendList[i], TRUE);
            if (!established) {
                if (stpFriendCnt->buddyCallback != NULL && stpFriendCnt->state != DWC_FRIEND_STATE_PERS_LOGIN) {
                    stpFriendCnt->buddyCallback(i, stpFriendCnt->buddyParam);
                }
                if (stpFriendCnt->statusCallback != NULL) {
                    GPBuddyStatus status;
                    u8 state = DWC_GetFriendStatusSC(&stpFriendCnt->friendList[i], NULL, NULL, status.locationString);

                    stpFriendCnt->statusCallback(i, state, status.locationString, stpFriendCnt->statusParam);
                }
                stpFriendCnt->friendListChanged = TRUE;
            }
        }
    } else {
        gpDenyBuddyRequest(connection, arg->profile);
        DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, "Denied buddy request from %u.\n", arg->profile);
    }
}

static void DWCi_GPGetInfoCallback_RecvAuthMessage(GPConnection* connection, GPGetInfoResponseArg* arg, void* param) {
    char userName[21];
    int i;
    BOOL found = FALSE;
    BOOL already = FALSE;

    if (arg->result != GP_NO_ERROR) {
        DWC_Printf(DWC_REPORTFLAG_LOGIN, " ERROR: GetInfo Auth. why??? : %d\n", arg->result);
        return;
    }

    DWC_Printf(DWC_REPORTFLAG_DEBUG, "GetInfo Auth: profileID %u, lastname '%s'.\n", arg->profile, arg->lastname);

    for (i = 0; i < stpFriendCnt->friendListLen; i++) {
        if (DWC_GetFriendDataType(&stpFriendCnt->friendList[i]) == DWC_FRIENDDATA_LOGIN_ID) {
            DWC_LoginIdToUserName(DWCi_GetUserData(), &stpFriendCnt->friendList[i], userName);
            if (strcmp(userName, arg->lastname) == 0) {
                DWC_SetGsProfileId(&stpFriendCnt->friendList[i], arg->profile);
                DWCi_SetBuddyFriendData(&stpFriendCnt->friendList[i]);
                found = TRUE;
                DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, "Established buddy with %u, friend[%d]mp.\n", arg->profile, i);
            }
        } else if (DWC_GetFriendDataType(&stpFriendCnt->friendList[i]) == DWC_FRIENDDATA_GS_PROFILE_ID ||
                   DWC_GetFriendDataType(&stpFriendCnt->friendList[i]) == DWC_FRIENDDATA_FRIEND_KEY) {
            if (arg->profile == DWC_GetGsProfileId(DWCi_GetUserData(), &stpFriendCnt->friendList[i])) {
                if (DWCi_IsBuddyFlagSet(&stpFriendCnt->friendList[i]) == TRUE) {
                    DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, "This profile is already my friend[%d].\n", i);
                    already = TRUE;
                } else {
                    DWC_SetGsProfileId(&stpFriendCnt->friendList[i], arg->profile);
                    DWCi_SetBuddyFriendData(&stpFriendCnt->friendList[i]);
                    found = TRUE;
                    DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, "Established buddy with %u, friend[%d]gs.\n", arg->profile, i);
                }
            }
        }
    }

    if (found) {
        i = DWCi_RefreshFriendListAll(stpFriendCnt->friendList, stpFriendCnt->friendListLen, arg->profile);
        if (!already) {
            DWCi_CallBuddyFriendCallback(i);
        }
        stpFriendCnt->friendListChanged = TRUE;
    } else if (!already) {
        DWC_Printf(DWC_REPORTFLAG_UPDATE_SV, "Not Established buddy with %u.\n", arg->profile);
    }
}

// Removed by the linker. Reconstructed from the texts at 0x807BD760, 0x807BD788 and 0x807BD790; the name and body are not
// proven. It is the only place for the state 2 and for the profile id that DWC_SavePublicDataAsync needs.
static void DWCi_PersAuthCallback(int localId, int profileId, int authenticated, char* message, void* instance) {
    if (!authenticated) {
        DWC_Printf(DWC_REPORTFLAG_ERROR, "Stats server authentication failed.\n");
        DWC_Printf(DWC_REPORTFLAG_ERROR, "%s\n", message);
        stPersState = DWC_PERS_STATE_INIT;
        return;
    }

    DWC_Printf(DWC_REPORTFLAG_DEBUG, "Stats server authentication succeeded.\n");
    stpFriendCnt->profileID = profileId;
    stPersState = DWC_PERS_STATE_CONNECTED;
}

static void DWCi_PersDataSaveCallback(int localId, int profileId, persisttype_t type, int index, int success, time_t modified,
                        void* instance) {
    BOOL isPublic;

    DWCi_SubPersCallbackLevel();

    DWC_Printf(DWC_REPORTFLAG_DEBUG, "Saved data to persistent server.\n");

    if (type == pd_public_ro || type == pd_public_rw) {
        isPublic = TRUE;
    } else {
        isPublic = FALSE;
    }

    if (success) {
        if (stpFriendCnt->saveCallback != NULL) {
            stpFriendCnt->saveCallback(TRUE, isPublic, instance);
        }
    } else {
        DWC_Printf(DWC_REPORTFLAG_ERROR, "Failed to save persistent data.\n");
        if (stpFriendCnt->saveCallback != NULL) {
            stpFriendCnt->saveCallback(FALSE, isPublic, instance);
        }
    }
}

void DWCi_BeginCloseStatsConnection(void) {
    s_bInCloseStatsConnection = TRUE;
}

void DWCi_EndCloseStatsConnection(void) {
    s_bInCloseStatsConnection = FALSE;
}

static void DWCi_GPGetReverseBuddiesCallback(GPConnection* connection, GPGetReverseBuddiesListResponseArg* arg,
                                             void* param) {
    int i;
    int j;

    if (!DWCi_IsUpdatingServers()) {
        return;
    }

    if (stpFriendCnt->reverseBuddyTargets != NULL) {
        DWC_Free(DWC_ALLOCTYPE_BASE, stpFriendCnt->reverseBuddyTargets, 0);
        stpFriendCnt->reverseBuddyTargets = NULL;
    }

    if (arg->result != GP_NO_ERROR) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, " ERROR: GetReverseBuddies Req. why??? : %d\n", arg->result);
        DWCi_EndUpdateServers();
        return;
    }

    for (i = 0; i < arg->numOfUniqueMatchs; i++) {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, "GetReverseBuddies   profileID = %u \n", arg->matches[i].profile);
    }

    for (i = 0; i < stpFriendCnt->friendListLen; i++) {
        if (DWC_GetFriendDataType(&stpFriendCnt->friendList[i]) != DWC_FRIENDDATA_GS_PROFILE_ID) {
            continue;
        }

        for (j = 0; j < arg->numOfUniqueMatchs; j++) {
            if (arg->matches[j].profile == DWC_GetGsProfileId(DWCi_GetUserData(), &stpFriendCnt->friendList[i])) {
                if (!DWCi_IsFriendAuthorized(&stpFriendCnt->friendList[i])) {
                    stpFriendCnt->friendListChanged = TRUE;
                    DWCi_SetFriendAuthorized(&stpFriendCnt->friendList[i], TRUE);
                    if (DWC_IsBuddyFriendData(&stpFriendCnt->friendList[i])) {
                        DWCi_SetMutualBuddyFlag(&stpFriendCnt->friendList[i], TRUE);
                    }
                }
                break;
            }
        }

        if (j == arg->numOfUniqueMatchs && DWCi_IsFriendAuthorized(&stpFriendCnt->friendList[i]) == TRUE) {
            stpFriendCnt->friendListChanged = TRUE;
            DWCi_SetFriendAuthorized(&stpFriendCnt->friendList[i], FALSE);
        }

        if (DWC_IsBuddyFriendData(&stpFriendCnt->friendList[i])) {
            DWCi_SetMutualBuddyFlag(&stpFriendCnt->friendList[i], TRUE);
        }
    }

    DWCi_EndUpdateServers();
}
