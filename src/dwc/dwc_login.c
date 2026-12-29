// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "dwc/dwc_login.h"

#include "dwc/dwc_auth_interface.h"
#include "dwc/dwc_common.h"
#include "dwc/dwc_error.h"
#include "dwc/dwc_main.h"
#include "dwc/dwc_match.h"
#include "dwc/dwc_nonport.h"
#include "dwc/dwc_report.h"
#include "dwc/dwci_np_math.h"

#include <stdio.h>
#include <string.h>

#define USER_ID_BITS 43

static DWCLoginControl* stpLoginCnt;

static GPResult DWCi_HandleGPError(GPResult result);
static void DWCi_GPConnectCallback(GPConnection* connection, GPConnectResponseArg* arg, void* param);
static BOOL DWCi_RemoteLogin(void);
static void DWCi_RemoteLoginProcess(void);
static void DWCi_GPGetInfoCallback(GPConnection* connection, GPGetInfoResponseArg* arg, void* param);

static void DWCi_GPConnect(GPCallback callback, DWCLoginState nextState) {
    DWC_Printf(DWC_REPORTFLAG_LOGIN, "Succeeded to remote authentication.\n");
    stpLoginCnt->connectTick = DWCi_Np_GetTick();
    stpLoginCnt->connectFlag = TRUE;
    if (DWCi_HandleGPError(gpConnectPreAuthenticated(stpLoginCnt->pGpObj, stpLoginCnt->authToken,
                                                     stpLoginCnt->partnerChallenge,
                                                     GP_FIREWALL, GP_NON_BLOCKING, callback, NULL)) != GP_NO_ERROR) {
        return;
    }
    stpLoginCnt->state = nextState;
}

static void DWCi_CloseLogin(void) {
    if (stpLoginCnt == NULL) {
        return;
    }

    DWCi_Auth_ReleaseResult();
    stpLoginCnt->state = DWC_LOGIN_STATE_INIT;
    stpLoginCnt->connectFlag = FALSE;
}

void DWCi_LoginInit(DWCLoginControl* control, DWCUserData* userData, GPConnection* connection, int productId,
                 u32 gameCode, const wchar_t* playerName, DWCLoginCallback callback, void* param) {
    DWC_Printf(DWC_REPORTFLAG_LOGIN, "Login Init\n");

    stpLoginCnt = control;
    memset(control, 0, sizeof(DWCLoginControl));
    stpLoginCnt->pGpObj = connection;
    stpLoginCnt->state = DWC_LOGIN_STATE_INIT;
    stpLoginCnt->productID = productId;
    stpLoginCnt->gamecode = gameCode;
    stpLoginCnt->playerName = playerName;
    stpLoginCnt->callback = callback;
    stpLoginCnt->param = param;
    stpLoginCnt->userdata = userData;

    DWC_Printf(DWC_REPORTFLAG_LOGIN, "******************************************\n");
    DWC_Printf(DWC_REPORTFLAG_LOGIN, "userdata::\n");
    DWC_Printf(DWC_REPORTFLAG_LOGIN, "  pseudo    UserID   : %016llx\n", DWCi_Acc_GetUserId(&userData->mPseudo));
    DWC_Printf(DWC_REPORTFLAG_LOGIN, "  pseudo    PlayerID : %08x\n", DWCi_Acc_GetPlayerId(&userData->mPseudo));
    DWC_Printf(DWC_REPORTFLAG_LOGIN, "  authentic UserID   : %016llx\n", DWCi_Acc_GetUserId(&userData->mAuthentic));
    DWC_Printf(DWC_REPORTFLAG_LOGIN, "  authentic PlayerID : %08x\n", DWCi_Acc_GetPlayerId(&userData->mAuthentic));
    DWC_Printf(DWC_REPORTFLAG_LOGIN, "console::\n");
    if (DWCi_Auth_IsConsoleUserIdAuthentic()) {
        DWC_Printf(DWC_REPORTFLAG_LOGIN, "  authentic UserID   : %016llx\n", DWCi_Auth_GetConsoleUserId());
    } else {
        DWC_Printf(DWC_REPORTFLAG_LOGIN, "  pseudo    UserID   : %016llx\n", DWCi_Auth_GetConsoleUserId());
    }
    DWC_Printf(DWC_REPORTFLAG_LOGIN, "******************************************\n");
}

BOOL DWCi_LoginAsync(void) {
    if (DWCi_RemoteLogin()) {
        stpLoginCnt->state = DWC_LOGIN_STATE_REMOTE_AUTH;
        stpLoginCnt->connectFlag = FALSE;
        return TRUE;
    }

    return FALSE;
}

void DWCi_LoginProcess(void) {
    if (stpLoginCnt == NULL || DWCi_IsError()) {
        return;
    }

    switch (stpLoginCnt->state) {
        case DWC_LOGIN_STATE_REMOTE_AUTH:
            DWCi_RemoteLoginProcess();
            break;
        case DWC_LOGIN_STATE_CONNECTING:
        case DWC_LOGIN_STATE_GPGETINFO:
        case DWC_LOGIN_STATE_GPSETINFO:
            if (stpLoginCnt->pGpObj != NULL && *stpLoginCnt->pGpObj != NULL) {
                gpProcess(stpLoginCnt->pGpObj);
            }
            if (stpLoginCnt->connectFlag &&
                DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - stpLoginCnt->connectTick) > DWC_LOGIN_GPCONNECT_TIMEOUT) {
                DWCi_StopLogin(DWC_ERROR_NETWORK, DWC_ECODE_SEQ_LOGIN + DWC_ECODE_GS_GP + DWC_ECODE_TYPE_TIMEOUT);
                stpLoginCnt->connectFlag = FALSE;
            }
            break;
        default:
            DWC_Printf(DWC_REPORTFLAG_DEBUG, "Ignore invalid login state.\n");
            break;
    }
}

DWCUserData* DWCi_GetUserData(void) {
    if (stpLoginCnt != NULL) {
        return stpLoginCnt->userdata;
    }

    return NULL;
}

void DWCi_StopLogin(int error, int code) {
    if (stpLoginCnt == NULL || error == DWC_ERROR_NONE) {
        return;
    }

    DWCi_SetError(error, code);
    if (stpLoginCnt->callback != NULL) {
        stpLoginCnt->callback(error, 0, stpLoginCnt->param);
    }
    DWCi_CloseLogin();
}

void DWCi_ShutdownLogin(void) {
    if (!DWCi_Auth_IsFinished()) {
        DWCi_Auth_AbortAuthentication();
    }
    stpLoginCnt = NULL;
}

static GPResult DWCi_HandleGPError(GPResult result) {
    int error;
    int code;

    if (result == GP_NO_ERROR) {
        return GP_NO_ERROR;
    }

    DWC_Printf(DWC_REPORTFLAG_ERROR, "Login, GP error %d\n", result);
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

    DWCi_StopLogin(error, code + DWC_ECODE_SEQ_LOGIN + DWC_ECODE_GS_GP);
    return result;
}

static void DWCi_GPConnectCallback(GPConnection* connection, GPConnectResponseArg* arg, void* param) {
    char userId[64];
    char consoleCode[32];

    DWC_Printf(DWC_REPORTFLAG_LOGIN, "Finished connecting to GP server, result = %d\n", arg->result);
    stpLoginCnt->connectFlag = FALSE;

    snprintf(consoleCode, sizeof(consoleCode) - 1, "%s:%016llu", DWCi_Np_GetConsoleName(), DWCi_Np_GetConsoleId());
    if (DWCi_HandleGPError(gpSetInfos(connection, GP_FIRSTNAME, consoleCode)) != GP_NO_ERROR) {
        return;
    }

    DWCi_Acc_U64ToString32(DWCi_Auth_GetConsoleUserId(), USER_ID_BITS, userId);
    if (DWCi_HandleGPError(gpSetInfos(connection, GP_AIMNAME, userId)) != GP_NO_ERROR) {
        return;
    }

    if (DWCi_HandleGPError(gpSetInfos(connection, GP_ZIPCODE, DWCi_Np_GetAppGameName())) != GP_NO_ERROR) {
        return;
    }

    if (arg->result == GP_NO_ERROR) {
        if (stpLoginCnt->state == DWC_LOGIN_STATE_CONNECTING) {
            if (stpLoginCnt->userdata->mProfileId == arg->profile) {
                DWC_Printf(DWC_REPORTFLAG_LOGIN, "  gs profile id is valid.\n");
                stpLoginCnt->state = DWC_LOGIN_STATE_CONNECTED;
                if (DWCi_HandleGPError(DWCi_GPSetServerStatus(DWC_STATUS_ONLINE)) != GP_NO_ERROR) {
                    return;
                }
                stpLoginCnt->callback(DWC_ERROR_NONE, arg->profile, stpLoginCnt->param);
                if (DWCi_GT2Startup() == GT2Success) {
                    DWCi_SetMatchProfileID(arg->profile);
                    DWCi_RegisterMatchQR2Keys();
                } else {
                    return;
                }
            } else {
                DWC_Printf(DWC_REPORTFLAG_LOGIN, "  gs profile id is invalid.\n");
                DWC_Printf(DWC_REPORTFLAG_LOGIN, "  You can't use copied userdata.\n");
                DWC_Printf(DWC_REPORTFLAG_LOGIN, "  Please find DWC_AllowMovedUserData().\n");
                DWCi_StopLogin(DWC_ERROR_NETWORK, DWC_ECODE_SEQ_LOGIN);
            }
        } else if (stpLoginCnt->state == DWC_LOGIN_STATE_GPGETINFO) {
            if (DWCi_HandleGPError(gpGetInfo(connection, arg->profile, GP_DONT_CHECK_CACHE, GP_NON_BLOCKING,
                                      (GPCallback)DWCi_GPGetInfoCallback, NULL)) != GP_NO_ERROR) {
                return;
            }
        }
    } else {
        DWCi_HandleGPError(arg->result);
    }
}

// Starts the authentication with the login id, or with a new one if there is none.
static BOOL DWCi_RemoteLogin(void) {
    u64 userId;

    DWC_Printf(DWC_REPORTFLAG_LOGIN, "Start Remote Auth\n");

    if (DWCi_Acc_IsAuthentic(stpLoginCnt->userdata)) {
        DWC_Printf(DWC_REPORTFLAG_LOGIN, "  Hmm.. you already have authentic login id.\n");
        DWCi_Acc_LoginIdToUserName(&stpLoginCnt->userdata->mAuthentic, stpLoginCnt->userdata->mGameCode,
                                   stpLoginCnt->username);
        userId = DWCi_Acc_GetUserId(&stpLoginCnt->userdata->mAuthentic);
    } else {
        DWC_Printf(DWC_REPORTFLAG_LOGIN, "  Hmm.. you need to create authentic login id.\n");
        if (!DWCi_Acc_IsValidLoginId(&stpLoginCnt->tempLoginId)) {
            DWC_Printf(DWC_REPORTFLAG_LOGIN, "    Hmm.. you are the first time to get authentic login id.");
            if (DWCi_Acc_CheckConsoleUserId(&stpLoginCnt->userdata->mPseudo)) {
                DWC_Printf(DWC_REPORTFLAG_LOGIN, "- copy temp loginid from pseudo login id\n");
                stpLoginCnt->tempLoginId = stpLoginCnt->userdata->mPseudo;
            } else {
                DWC_Printf(DWC_REPORTFLAG_LOGIN, "- create temp loginid from console user id\n");
                DWCi_Acc_CreateTempLoginId(&stpLoginCnt->tempLoginId);
            }
        } else {
            MATHRandContext32 context;

            DWC_Printf(DWC_REPORTFLAG_LOGIN, "    Hmm.. you are NOT the first times to get authentic login id.\n");
            MATH_InitRand32(&context, DWCi_Np_GetTick());
            DWCi_Acc_SetPlayerId(&stpLoginCnt->tempLoginId, MATH_Rand32(&context, 0));
        }
        DWCi_Acc_LoginIdToUserName(&stpLoginCnt->tempLoginId, stpLoginCnt->gamecode, stpLoginCnt->username);
        userId = 0;
    }

    return DWCi_Auth_StartAuthentication(stpLoginCnt->playerName, stpLoginCnt->username + 9, userId, DWC_Alloc,
                                         DWC_Free);
}

static void DWCi_RemoteLoginProcess(void) {
    DWCi_Auth_ProcessAuthentication();
    if (!DWCi_Auth_IsFinished()) {
        return;
    }

    if (DWCi_Auth_IsSucceeded()) {
        DWC_Printf(DWC_REPORTFLAG_LOGIN, " *** Auth Done\n");
        DWCi_Auth_GetGameSpyToken(stpLoginCnt->authToken, stpLoginCnt->partnerChallenge);
        DWCi_Auth_ReleaseResult();
        if (DWCi_Acc_IsAuthentic(stpLoginCnt->userdata)) {
            DWCi_GPConnect((GPCallback)DWCi_GPConnectCallback, DWC_LOGIN_STATE_CONNECTING);
        } else {
            DWCi_Acc_SetUserId(&stpLoginCnt->tempLoginId, DWCi_Auth_GetConsoleUserId());
            DWCi_GPConnect((GPCallback)DWCi_GPConnectCallback, DWC_LOGIN_STATE_GPGETINFO);
        }
    } else {
        int error = DWCi_Auth_GetErrorCode();

        DWC_Printf(DWC_REPORTFLAG_LOGIN, " *** Auth Error [%d]\n", error);
        if (error <= -29000) {
            DWCi_StopLogin(DWC_ERROR_FATAL, error);
        } else {
            DWCi_StopLogin(DWC_ERROR_AUTH_ANY, error);
        }
    }
}

// The last name of a profile is the login id that owns it.
static void DWCi_GPGetInfoCallback(GPConnection* connection, GPGetInfoResponseArg* arg, void* param) {
    if (arg->result == GP_NO_ERROR) {
        if (stpLoginCnt->state == DWC_LOGIN_STATE_GPGETINFO) {
            if (arg->lastname[0] == '\0') {
                char lastName[21];

                DWC_Printf(DWC_REPORTFLAG_LOGIN, "    login id is authenticated. set lastname field.\n");
                DWCi_Acc_LoginIdToUserName(&stpLoginCnt->userdata->mPseudo, stpLoginCnt->gamecode, lastName);
                if (DWCi_HandleGPError(gpSetInfos(connection, GP_LASTNAME, lastName)) != GP_NO_ERROR) {
                    return;
                }
                stpLoginCnt->state = DWC_LOGIN_STATE_GPSETINFO;
                if (DWCi_HandleGPError(gpGetInfo(connection, arg->profile, GP_DONT_CHECK_CACHE, GP_NON_BLOCKING,
                                          (GPCallback)DWCi_GPGetInfoCallback, NULL)) != GP_NO_ERROR) {
                    return;
                }
                DWC_Printf(DWC_REPORTFLAG_LOGIN, "    call gpSetInfos\n");
            } else {
                DWC_Printf(DWC_REPORTFLAG_LOGIN, "    this login id is used by anybody.... retry.\n");
                gpDisconnect(connection);
                DWCi_RemoteLogin();
                stpLoginCnt->state = DWC_LOGIN_STATE_REMOTE_AUTH;
            }
        } else if (stpLoginCnt->state == DWC_LOGIN_STATE_GPSETINFO) {
            char lastName[21];

            DWCi_Acc_LoginIdToUserName(&stpLoginCnt->userdata->mPseudo, stpLoginCnt->gamecode, lastName);
            if (strcmp(arg->lastname, lastName) == 0) {
                char loginId[21];

                DWCi_Acc_LoginIdToUserName(&stpLoginCnt->tempLoginId, stpLoginCnt->gamecode, loginId);
                DWC_Printf(DWC_REPORTFLAG_LOGIN, "    Account is created : %s(%s) - %d.\n", loginId, lastName,
                           arg->profile);
                DWCi_Acc_SetLoginIdToUserData(stpLoginCnt->userdata, &stpLoginCnt->tempLoginId, arg->profile);
                gpDisconnect(connection);
                DWCi_GPConnect((GPCallback)DWCi_GPConnectCallback, DWC_LOGIN_STATE_CONNECTING);
            } else {
                DWC_Printf(DWC_REPORTFLAG_LOGIN, "    Login but gpSetInfo failed... %s : %d retry gpGetInfo.\n",
                           arg->lastname,
                            arg->profile);
                if (DWCi_HandleGPError(gpGetInfo(connection, arg->profile, GP_DONT_CHECK_CACHE, GP_NON_BLOCKING,
                                          (GPCallback)DWCi_GPGetInfoCallback, NULL)) != GP_NO_ERROR) {
                    return;
                }
            }
        }
    } else {
        DWC_Printf(DWC_REPORTFLAG_LOGIN, " ERROR: gpGetInfo. why??? : %d\n", arg->result);
    }
}

BOOL DWCi_CheckLogin(void) {
    if (stpLoginCnt != NULL && stpLoginCnt->state == DWC_LOGIN_STATE_CONNECTED) {
        return TRUE;
    }

    return FALSE;
}
