// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "dwc/dwc_auth_interface.h"

#include "dwc/dwc_base64.h"
#include "dwc/dwc_common.h"
#include "dwc/dwc_nonport.h"
#include "dwc/dwc_report.h"

#include "ncdsystem.h"
#include "revoex/NHTTP.h"
#include "revoex/net_startup.h"

#include <macros.h>
#include <revolution/OS.h>
#include <revolution/SC.h>
#include <revolution/NAND.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define TIMEOUT 30000 // ms
#define NAND_RETRY_MAX 5
#define HTTP_RETRY_MAX 3

// Results that the module makes itself; the server's codes are added to a base.
#define RESULT_NONE 0
#define RESULT_OK 1
#define RESULT_CANCELED 2
#define RESULT_SERVER_ERROR -20000
#define RESULT_NETWORK_ERROR -20100
#define RESULT_NO_RETURN_CODE -20101
#define RESULT_HTTP_ERROR -23000
#define RESULT_NAND_ERROR -29000
#define RESULT_NAND_CORRUPT -29001
#define RESULT_PROF_MAINTENANCE -33001

typedef enum AuthState {
    DWCi_AUTH_STATE_NOT_STARTED,
    DWCi_AUTH_STATE_FILE_OPEN_FOR_READ,
    DWCi_AUTH_STATE_FILE_OPEN_FOR_READ_WAIT,
    DWCi_AUTH_STATE_FILE_READ,
    DWCi_AUTH_STATE_FILE_READ_WAIT,
    DWCi_AUTH_STATE_FILE_CLOSE_FOR_DELETE,
    DWCi_AUTH_STATE_FILE_CLOSE_FOR_DELETE_WAIT,
    DWCi_AUTH_STATE_FILE_DELETE,
    DWCi_AUTH_STATE_FILE_DELETE_WAIT,
    DWCi_AUTH_STATE_CREATE_ACCOUNT,
    DWCi_AUTH_STATE_CREATE_ACCOUNT_WAIT,
    DWCi_AUTH_STATE_FILE_CREATE,
    DWCi_AUTH_STATE_FILE_CREATE_WAIT,
    DWCi_AUTH_STATE_FILE_OPEN_FOR_WRITE,
    DWCi_AUTH_STATE_FILE_OPEN_FOR_WRITE_WAIT,
    DWCi_AUTH_STATE_FILE_WRITE,
    DWCi_AUTH_STATE_FILE_WRITE_WAIT,
    DWCi_AUTH_STATE_FILE_CLOSE,
    DWCi_AUTH_STATE_FILE_CLOSE_WAIT,
    DWCi_AUTH_STATE_GET_TOKEN,
    DWCi_AUTH_STATE_GET_TOKEN_WAIT,
    DWCi_AUTH_STATE_CANCEL_NHTTP,
    DWCi_AUTH_STATE_CANCEL_NHTTP_WAIT,
    DWCi_AUTH_STATE_CLEANUP_NHTTP,
    DWCi_AUTH_STATE_CLEANUP_NHTTP_WAIT,
    DWCi_AUTH_STATE_FINISHED,
    DWCi_AUTH_STATE_IDLE,
    DWCi_AUTH_STATE_NONE
} AuthState;

typedef enum AuthRequestType {
    DWCi_AUTH_KIND_ACCTCREATE,
    DWCi_AUTH_KIND_LOGIN,
    DWCi_AUTH_KIND_SVCLOC,
    DWCi_AUTH_KIND_PROFCHECK
} AuthRequestType;

// 0x5B30 bytes
typedef struct AuthWork {
    /* 0x0000 */ u8 nwc24_work[0x4000];
    /* 0x4000 */ NCDIfConfig ifconfig;
    /* 0x415E */ wchar_t ingamesn[26];
    /* 0x4192 */ char gsbrcd[12];
    /* 0x419E */ char svc[5];
    /* 0x41A4 */ const void* words;
    /* 0x41A8 */ int words_size;
    /* 0x41AC */ BOOL send_userid;
    /* 0x41B0 */ char word_region[2];
    /* 0x41B2 */ char read_buf[4096];
    /* 0x51B2 */ char header_buf[2048];
    /* 0x59B4 */ int retry_num;
    /* 0x59B8 */ BOOL is_nand_end;
    /* 0x59BC */ s32 nand_result;
    /* 0x59C0 */ BOOL cancel_requested;
    /* 0x59C4 */ int request_id;
    /* 0x59C8 */ int auth_kind;
    /* 0x59CC */ NANDCommandBlock nand_command_block;
    /* 0x5A88 */ NANDFileInfo fileinfo;
    /* 0x5B14 */ DWCAllocFunc auth_alloc;
    /* 0x5B18 */ DWCFreeFunc auth_free;
    /* 0x5B20 */ s64 start_time;
    /* 0x5B28 */ u64 userid;
} AuthWork;

// 0x1D0 bytes
typedef struct AuthResult {
    /* 0x000 */ volatile int errorcode;  // volatile shows in 0x806D0C30, 0x806D0EA0 and 0x806D1720
    /* 0x004 */ char token[301];
    /* 0x131 */ char challenge[9];
    /* 0x13A */ char cookie[65];
    /* 0x17B */ char locator[51];
    /* 0x1B0 */ u64 userid;
    /* 0x1B8 */ DWCIngamesnCheckResult ingamesn_check_result;
    /* 0x1C0 */ s64 server_timediff;
    /* 0x1C8 */ NHTTPResponse* res;
} AuthResult;

// 0x174 bytes
typedef struct ServiceLocatorResult {
    /* 0x00 */ BOOL status;
    /* 0x04 */ char svlhost[65];
    /* 0x45 */ char svltoken[301];
} ServiceLocatorResult;

// File with the user id
typedef struct UserIdFile {
    /* 0x00 */ u64 userid;
    /* 0x08 */ u8 padding[24];
} UserIdFile;

static AuthResult s_auth_result;
static ServiceLocatorResult s_svl_result;
static UserIdFile s_save_data ALIGN(32);
static AuthWork* s_auth_work;
static volatile int s_auth_state;  // volatile shows in 0x806D0980, 0x806D0C30 and 0x806D2BD0
static DWC_AuthServer s_authserver;
static BOOL s_use_given_userid;
static DWCProfResult s_prof_result;

static const char* s_filename = "/shared2/DWC_AUTHDATA";

static const char* s_authserver_hosts[] = {
    "https://naswii.test.nintendowifi.net/ac",
    "https://naswii.nintendowifi.net/ac",
    "https://naswii.dev.nintendowifi.net/ac",
};

static const char* s_profserver_hosts[] = {
    "https://naswii.test.nintendowifi.net/pr",
    "https://naswii.nintendowifi.net/pr",
    "https://naswii.dev.nintendowifi.net/pr",
};

static void* nhttp_alloc(u32 size, int align);
static void nhttp_free(void* buffer);
static void nand_callback(s32 result, NANDCommandBlock* block);
static void DWCi_Auth_SendRequest(int type, const wchar_t* playerName, const char* playerId, u64 userId);
static char* DWCi_Auth_GetHost(void);
static void DWCi_Auth_HandleResponse(NHTTPErr error, NHTTPResponse* response, void* param);
static void DWCi_Auth_EndProcess(void);
static void DWCi_Auth_HandleNandResult(int nextState, int retryState, int noExistsState, int accessState);

BOOL DWCi_Auth_InitInterface(DWC_AuthServer server) {
    memset(&s_auth_result, 0, sizeof(s_auth_result));
    memset(&s_svl_result, 0, sizeof(s_svl_result));
    memset(&s_save_data, 0, sizeof(s_save_data));
    s_auth_work = NULL;
    s_auth_state = DWCi_AUTH_STATE_NOT_STARTED;
    s_authserver = server;
    s_auth_result.ingamesn_check_result = DWC_INGAMESN_NOT_CHECKED;
    s_use_given_userid = FALSE;
    return TRUE;
}

DWC_AuthServer DWCi_Auth_GetServer(void) {
    return s_authserver;
}

BOOL DWCi_Auth_StartAuthentication(const wchar_t* playerName, const char* playerId, u64 userId, DWCAllocFunc alloc,
                                   DWCFreeFunc free) {
    int error;

    if (s_auth_state != DWCi_AUTH_STATE_NOT_STARTED && s_auth_state != DWCi_AUTH_STATE_IDLE) {
        DWC_Printf(DWC_REPORTFLAG_AUTH, " auth is processing\n");
        return FALSE;
    }

    s_auth_work = alloc(DWC_ALLOCTYPE_AUTH, sizeof(AuthWork));
    if (s_auth_work == NULL) {
        DWC_Printf(DWC_REPORTFLAG_AUTH, " memory shortage\n");
        return FALSE;
    }

    memset(s_auth_work, 0, sizeof(AuthWork));
    s_auth_work->auth_alloc = alloc;
    s_auth_work->auth_free = free;

    error = NCDGetCurrentIfConfig(&s_auth_work->ifconfig);
    if (error != 0) {
        DWC_Printf(DWC_REPORTFLAG_AUTH, " NCDGetCurrentIfConfig failed.[%d]\n", error);
    } else if (NHTTPStartup(nhttp_alloc, nhttp_free, 17) < 0) {
        DWC_Printf(DWC_REPORTFLAG_AUTH, " failed to start NHTTP\n");
    } else {
        wcsncpy(s_auth_work->ingamesn, playerName, 26);
        strncpy(s_auth_work->gsbrcd, playerId, sizeof(s_auth_work->gsbrcd));
        s_auth_work->auth_kind = DWCi_AUTH_KIND_LOGIN;
        memset(&s_auth_result, 0, sizeof(s_auth_result));
        s_auth_result.ingamesn_check_result = DWC_INGAMESN_NOT_CHECKED;
        s_auth_work->userid = userId;
        s_auth_state = DWCi_AUTH_STATE_FILE_OPEN_FOR_READ;
        return TRUE;
    }

    s_auth_work->auth_free(DWC_ALLOCTYPE_AUTH, s_auth_work, 0);
    return FALSE;
}

BOOL DWCi_Auth_Prof_StartAuthentication(const void* words, int size, char region, DWCAllocFunc alloc,
                                        DWCFreeFunc free) {
    memset(&s_prof_result, 0, sizeof(s_prof_result));
    s_prof_result.failed = FALSE;

    DWCi_Auth_StartAuthentication(L"", "", 0, alloc, free);
    s_auth_work->words = words;
    s_auth_work->words_size = size;
    s_auth_work->word_region[0] = region;
    s_auth_work->word_region[1] = '\0';
    s_auth_work->auth_kind = DWCi_AUTH_KIND_PROFCHECK;
    if (s_save_data.userid == 0) {
        s_auth_work->send_userid = FALSE;
    } else {
        s_auth_work->send_userid = TRUE;
    }
    return TRUE;
}

void DWCi_Auth_AbortAuthentication(void) {
    BOOL busy;

    while (s_auth_state == DWCi_AUTH_STATE_CLEANUP_NHTTP_WAIT) {
        OSSleepTicks(OS_MSEC_TO_TICKS(1));
        DWC_Printf(DWC_REPORTFLAG_AUTH, "wait()\n");
    }

    if (DWCi_Auth_IsFinished()) {
        s_auth_result.errorcode = RESULT_NETWORK_ERROR;
        return;
    }

    if (s_auth_work == NULL) {
        return;
    }

    s_auth_work->cancel_requested = TRUE;

    // the access to the file must end first
    busy = TRUE;
    while (busy) {
        switch (s_auth_state) {
            case DWCi_AUTH_STATE_FILE_OPEN_FOR_READ_WAIT:
            case DWCi_AUTH_STATE_FILE_READ:
            case DWCi_AUTH_STATE_FILE_READ_WAIT:
            case DWCi_AUTH_STATE_FILE_CLOSE_FOR_DELETE:
            case DWCi_AUTH_STATE_FILE_CLOSE_FOR_DELETE_WAIT:
            case DWCi_AUTH_STATE_FILE_DELETE:
            case DWCi_AUTH_STATE_FILE_DELETE_WAIT:
            case DWCi_AUTH_STATE_FILE_CREATE:
            case DWCi_AUTH_STATE_FILE_OPEN_FOR_WRITE:
            case DWCi_AUTH_STATE_FILE_WRITE:
            case DWCi_AUTH_STATE_FILE_WRITE_WAIT:
            case DWCi_AUTH_STATE_FILE_CLOSE:
            case DWCi_AUTH_STATE_FILE_CLOSE_WAIT:
                DWCi_Auth_ProcessAuthentication();
                OSSleepTicks(OS_MSEC_TO_TICKS(1));
                break;
            default:
                busy = FALSE;
                break;
        }
    }

    if (s_auth_state == DWCi_AUTH_STATE_GET_TOKEN_WAIT) {
        NHTTPCancelRequestAsync(s_auth_work->request_id);
        while (TRUE) {
            if (s_auth_result.errorcode != RESULT_NONE) {
                break;
            }
            OSSleepTicks(OS_MSEC_TO_TICKS(1));
        }
    }

    if (s_auth_result.res != NULL) {
        DWC_Printf(DWC_REPORTFLAG_AUTH, "NHTTPDestroyResponse()\n");
        NHTTPDestroyResponse(s_auth_result.res);
        s_auth_result.res = NULL;
    }

    if (s_auth_state != DWCi_AUTH_STATE_NOT_STARTED && s_auth_state != DWCi_AUTH_STATE_CLEANUP_NHTTP_WAIT &&
        s_auth_state != DWCi_AUTH_STATE_FINISHED && s_auth_state != DWCi_AUTH_STATE_IDLE) {
        s_auth_state = DWCi_AUTH_STATE_CLEANUP_NHTTP_WAIT;
        NHTTPCleanupAsync(DWCi_Auth_EndProcess);
        while (s_auth_state == DWCi_AUTH_STATE_CLEANUP_NHTTP_WAIT) {
            OSSleepTicks(OS_MSEC_TO_TICKS(1));
        }
    }

    s_auth_state = DWCi_AUTH_STATE_IDLE;
    s_auth_result.errorcode = RESULT_NETWORK_ERROR;
}

void DWCi_Auth_ProcessAuthentication(void) {
    switch (s_auth_state) {
        case DWCi_AUTH_STATE_FILE_OPEN_FOR_READ:
            if (s_auth_work->auth_kind == DWCi_AUTH_KIND_PROFCHECK) {
                s_auth_state = DWCi_AUTH_STATE_GET_TOKEN;
                break;
            }
            if (s_save_data.userid != 0) {
                s_auth_state = DWCi_AUTH_STATE_GET_TOKEN;
                break;
            }
            NANDPrivateOpenAsync(s_filename, &s_auth_work->fileinfo, NAND_ACCESS_READ, nand_callback,
                                 &s_auth_work->nand_command_block);
            s_auth_state = DWCi_AUTH_STATE_FILE_OPEN_FOR_READ_WAIT;
            break;
        case DWCi_AUTH_STATE_FILE_OPEN_FOR_READ_WAIT:
            if (s_auth_work->is_nand_end) {
                DWCi_Auth_HandleNandResult(DWCi_AUTH_STATE_FILE_READ, DWCi_AUTH_STATE_FILE_OPEN_FOR_READ,
                                           DWCi_AUTH_STATE_CREATE_ACCOUNT, DWCi_AUTH_STATE_FILE_DELETE);
            }
            break;
        case DWCi_AUTH_STATE_FILE_READ:
            NANDReadAsync(&s_auth_work->fileinfo, &s_save_data, sizeof(s_save_data), nand_callback,
                          &s_auth_work->nand_command_block);
            s_auth_state = DWCi_AUTH_STATE_FILE_READ_WAIT;
            break;
        case DWCi_AUTH_STATE_FILE_READ_WAIT:
            if (s_auth_work->is_nand_end) {
                if (s_auth_work->nand_result == sizeof(s_save_data)) {
                    DWC_Printf(DWC_REPORTFLAG_AUTH, " read userid = %llu\n", s_save_data.userid);
                    s_auth_work->nand_result = NAND_RESULT_OK;
                } else if (s_auth_work->nand_result >= 0) {
                    DWC_Printf(DWC_REPORTFLAG_AUTH, " illegal size userid read = %d\n", s_auth_work->nand_result);
                    s_auth_work->nand_result = NAND_RESULT_ACCESS;
                }
                DWCi_Auth_HandleNandResult(DWCi_AUTH_STATE_FILE_CLOSE, DWCi_AUTH_STATE_FILE_READ, DWCi_AUTH_STATE_NONE,
                                           DWCi_AUTH_STATE_FILE_CLOSE_FOR_DELETE);
            }
            break;
        case DWCi_AUTH_STATE_FILE_CLOSE_FOR_DELETE:
            NANDCloseAsync(&s_auth_work->fileinfo, nand_callback, &s_auth_work->nand_command_block);
            s_auth_state = DWCi_AUTH_STATE_FILE_CLOSE_FOR_DELETE_WAIT;
            break;
        case DWCi_AUTH_STATE_FILE_CLOSE_FOR_DELETE_WAIT:
            if (s_auth_work->is_nand_end) {
                DWCi_Auth_HandleNandResult(DWCi_AUTH_STATE_FILE_DELETE, DWCi_AUTH_STATE_FILE_CLOSE_FOR_DELETE,
                                           DWCi_AUTH_STATE_NONE, DWCi_AUTH_STATE_NONE);
            }
            break;
        case DWCi_AUTH_STATE_FILE_DELETE:
            NANDPrivateDeleteAsync(s_filename, nand_callback, &s_auth_work->nand_command_block);
            s_auth_state = DWCi_AUTH_STATE_FILE_DELETE_WAIT;
            break;
        case DWCi_AUTH_STATE_FILE_DELETE_WAIT:
            if (s_auth_work->is_nand_end) {
                if (s_auth_work->nand_result == NAND_RESULT_OK) {
                    DWC_Printf(DWC_REPORTFLAG_AUTH, " delete illegal userid.\n");
                }
                DWCi_Auth_HandleNandResult(DWCi_AUTH_STATE_CREATE_ACCOUNT, DWCi_AUTH_STATE_FILE_DELETE,
                                           DWCi_AUTH_STATE_CREATE_ACCOUNT, DWCi_AUTH_STATE_NONE);
            }
            break;
        case DWCi_AUTH_STATE_CREATE_ACCOUNT:
            DWCi_Auth_SendRequest(DWCi_AUTH_KIND_ACCTCREATE, NULL, NULL, 0);
            s_auth_work->start_time = OSGetTime();
            s_auth_state = DWCi_AUTH_STATE_CREATE_ACCOUNT_WAIT;
            break;
        case DWCi_AUTH_STATE_CREATE_ACCOUNT_WAIT:
            if (s_auth_result.errorcode == RESULT_OK) {
                s_auth_state = DWCi_AUTH_STATE_FILE_CREATE;
                break;
            }
            if (s_auth_result.errorcode >= -20999 && s_auth_result.errorcode <= -20102) {
                s_auth_state = DWCi_AUTH_STATE_CLEANUP_NHTTP;
                break;
            }
            if (s_auth_result.errorcode < 0) {
                s_auth_work->retry_num++;
                if (s_auth_work->retry_num < HTTP_RETRY_MAX) {
                    s_auth_state = DWCi_AUTH_STATE_CREATE_ACCOUNT;
                } else {
                    s_auth_state = DWCi_AUTH_STATE_CLEANUP_NHTTP;
                }
                break;
            }
            if (OS_TICKS_TO_MSEC(OSGetTime() - s_auth_work->start_time) > TIMEOUT) {
                DWC_Printf(DWC_REPORTFLAG_AUTH, " acctcreate timeout.\n");
                s_auth_state = DWCi_AUTH_STATE_CANCEL_NHTTP;
            }
            break;
        case DWCi_AUTH_STATE_FILE_CREATE:
            NANDPrivateCreateAsync(s_filename, NAND_PERM_RWALL, 0, nand_callback, &s_auth_work->nand_command_block);
            s_auth_state = DWCi_AUTH_STATE_FILE_CREATE_WAIT;
            break;
        case DWCi_AUTH_STATE_FILE_CREATE_WAIT:
            if (s_auth_work->is_nand_end) {
                DWCi_Auth_HandleNandResult(DWCi_AUTH_STATE_FILE_OPEN_FOR_WRITE, DWCi_AUTH_STATE_FILE_CREATE,
                                           DWCi_AUTH_STATE_NONE, DWCi_AUTH_STATE_NONE);
            }
            break;
        case DWCi_AUTH_STATE_FILE_OPEN_FOR_WRITE:
            NANDPrivateOpenAsync(s_filename, &s_auth_work->fileinfo, NAND_ACCESS_WRITE, nand_callback,
                                 &s_auth_work->nand_command_block);
            s_auth_state = DWCi_AUTH_STATE_FILE_OPEN_FOR_WRITE_WAIT;
            break;
        case DWCi_AUTH_STATE_FILE_OPEN_FOR_WRITE_WAIT:
            if (s_auth_work->is_nand_end) {
                DWCi_Auth_HandleNandResult(DWCi_AUTH_STATE_FILE_WRITE, DWCi_AUTH_STATE_FILE_OPEN_FOR_WRITE,
                                           DWCi_AUTH_STATE_NONE, DWCi_AUTH_STATE_NONE);
            }
            break;
        case DWCi_AUTH_STATE_FILE_WRITE:
            NANDWriteAsync(&s_auth_work->fileinfo, &s_save_data, sizeof(s_save_data), nand_callback,
                           &s_auth_work->nand_command_block);
            s_auth_state = DWCi_AUTH_STATE_FILE_WRITE_WAIT;
            break;
        case DWCi_AUTH_STATE_FILE_WRITE_WAIT:
            if (s_auth_work->is_nand_end) {
                if (s_auth_work->nand_result == sizeof(s_save_data)) {
                    s_auth_work->nand_result = NAND_RESULT_OK;
                } else {
                    DWC_Printf(DWC_REPORTFLAG_AUTH, " illegal size userid write = %d\n", s_auth_work->nand_result);
                    s_auth_work->nand_result = NAND_RESULT_ACCESS;
                }
                DWCi_Auth_HandleNandResult(DWCi_AUTH_STATE_FILE_CLOSE, DWCi_AUTH_STATE_FILE_WRITE, DWCi_AUTH_STATE_NONE,
                                           DWCi_AUTH_STATE_NONE);
            }
            break;
        case DWCi_AUTH_STATE_FILE_CLOSE:
            NANDCloseAsync(&s_auth_work->fileinfo, nand_callback, &s_auth_work->nand_command_block);
            s_auth_state = DWCi_AUTH_STATE_FILE_CLOSE_WAIT;
            break;
        case DWCi_AUTH_STATE_FILE_CLOSE_WAIT:
            if (s_auth_work->is_nand_end) {
                DWCi_Auth_HandleNandResult(DWCi_AUTH_STATE_GET_TOKEN, DWCi_AUTH_STATE_FILE_CLOSE, DWCi_AUTH_STATE_NONE,
                                           DWCi_AUTH_STATE_NONE);
            }
            break;
        case DWCi_AUTH_STATE_GET_TOKEN:
            if (s_use_given_userid) {
                DWCi_Auth_SendRequest(s_auth_work->auth_kind, s_auth_work->ingamesn, s_auth_work->gsbrcd,
                                      s_auth_work->userid);
            } else {
                DWCi_Auth_SendRequest(s_auth_work->auth_kind, s_auth_work->ingamesn, s_auth_work->gsbrcd,
                                      s_save_data.userid);
            }
            s_auth_work->start_time = OSGetTime();
            s_auth_state = DWCi_AUTH_STATE_GET_TOKEN_WAIT;
            break;
        case DWCi_AUTH_STATE_GET_TOKEN_WAIT:
            if (s_auth_result.errorcode == RESULT_OK) {
                s_auth_state = DWCi_AUTH_STATE_CLEANUP_NHTTP;
                break;
            }
            if (s_auth_result.errorcode >= -20999 && s_auth_result.errorcode <= -20102) {
                s_auth_state = DWCi_AUTH_STATE_CLEANUP_NHTTP;
                break;
            }
            if (s_auth_result.errorcode < 0) {
                s_auth_work->retry_num++;
                if (s_auth_work->retry_num < HTTP_RETRY_MAX) {
                    s_auth_state = DWCi_AUTH_STATE_GET_TOKEN;
                } else {
                    s_auth_state = DWCi_AUTH_STATE_CLEANUP_NHTTP;
                }
                break;
            }
            if (OS_TICKS_TO_MSEC(OSGetTime() - s_auth_work->start_time) > TIMEOUT) {
                DWC_Printf(DWC_REPORTFLAG_AUTH, " login timeout.\n");
                s_auth_state = DWCi_AUTH_STATE_CANCEL_NHTTP;
            }
            break;
        case DWCi_AUTH_STATE_CANCEL_NHTTP:
            s_auth_state = DWCi_AUTH_STATE_CANCEL_NHTTP_WAIT;
            NHTTPCancelRequestAsync(s_auth_work->request_id);
            break;
        case DWCi_AUTH_STATE_CANCEL_NHTTP_WAIT:
            if (s_auth_result.errorcode != RESULT_NONE) {
                s_auth_result.errorcode = RESULT_NETWORK_ERROR;
                s_auth_state = DWCi_AUTH_STATE_CLEANUP_NHTTP;
            }
            break;
        case DWCi_AUTH_STATE_CLEANUP_NHTTP:
            s_auth_state = DWCi_AUTH_STATE_CLEANUP_NHTTP_WAIT;
            if (s_auth_result.res != NULL) {
                DWC_Printf(DWC_REPORTFLAG_AUTH, "NHTTPDestroyResponse()\n");
                NHTTPDestroyResponse(s_auth_result.res);
                s_auth_result.res = NULL;
            }
            NHTTPCleanupAsync(DWCi_Auth_EndProcess);
            break;
        case DWCi_AUTH_STATE_CLEANUP_NHTTP_WAIT:
        case DWCi_AUTH_STATE_FINISHED:
        case DWCi_AUTH_STATE_IDLE:
            break;
    }
}

BOOL DWCi_Auth_IsFinished(void) {
    if (s_auth_state == DWCi_AUTH_STATE_FINISHED) {
        s_auth_state = DWCi_AUTH_STATE_IDLE;
        return TRUE;
    }

    if (s_auth_state == DWCi_AUTH_STATE_NOT_STARTED || s_auth_state == DWCi_AUTH_STATE_IDLE) {
        return TRUE;
    }

    return FALSE;
}

BOOL DWCi_Auth_IsSucceeded(void) {
    return s_auth_result.errorcode == RESULT_OK;
}

int DWCi_Auth_GetErrorCode(void) {
    return s_auth_result.errorcode;
}

void DWCi_Auth_GetGameSpyToken(char* authToken, char* partnerChallenge) {
    strcpy(authToken, s_auth_result.token);
    strcpy(partnerChallenge, s_auth_result.challenge);
}

void DWCi_Auth_ReleaseResult(void) {}

u64 DWCi_Auth_GetConsoleUserId(void) {
    return s_save_data.userid;
}

BOOL DWCi_Auth_IsConsoleUserIdAuthentic(void) {
    return TRUE;
}

DWCIngamesnCheckResult DWCi_Auth_GetIngamesnCheckResult(void) {
    return s_auth_result.ingamesn_check_result;
}

DWCProfResult* DWCi_Auth_GetProfResult(void) {
    return &s_prof_result;
}

static void* nhttp_alloc(u32 size, int align) {
    return s_auth_work->auth_alloc(DWC_ALLOCTYPE_NHTTP, size);
}

static void nhttp_free(void* buffer) {
    s_auth_work->auth_free(DWC_ALLOCTYPE_NHTTP, buffer, 0);
}

static void nand_callback(s32 result, NANDCommandBlock* block) {
    s_auth_work->is_nand_end = TRUE;
    s_auth_work->nand_result = result;
}

// Writes data in base 64 to the buffer, which moves on to its free rest.
static char* base64nize_with_len(const void* data, char** buffer, u32 length) {
    char* encoded = *buffer;
    int size = DWC_Base64Encode(data, length, encoded, sizeof(s_auth_work->header_buf));

    encoded[size] = '\0';
    *buffer += size + 1;
    return encoded;
}

static char* base64nize(const char* string, char** buffer) {
    return base64nize_with_len(string, buffer, strlen(string));
}

static void DWCi_Auth_SendRequest(int type, const wchar_t* playerName, const char* playerId, u64 userId) {
    char text[256];
    u8 address[6];
    NHTTPRequest* request;
    char* buffer = s_auth_work->header_buf;
    const char* url;
    char homeDir[64];
    s32 error;
    NANDStatus status;
    OSCalendarTime calendar;
    const char* productCode;
    u32 serial;

    if (s_auth_work->auth_kind != DWCi_AUTH_KIND_PROFCHECK) {
        url = s_authserver_hosts[s_authserver];
    } else {
        url = s_profserver_hosts[s_authserver];
    }
    DWC_Printf(DWC_REPORTFLAG_AUTH, " url = %s\n", url);

    request = NHTTPCreateRequest(url, NHTTP_REQMETHOD_POST, s_auth_work->read_buf, sizeof(s_auth_work->read_buf),
                                 DWCi_Auth_HandleResponse, NULL);
    if (NHTTPSetRootCADefault(request) != 0) {
        OSPanic("dwc_auth_interface.c", 1047, "\tDWC Auth: failed to set RootCA\n");
    }
    if (NHTTPSetClientCertDefault(request) != 0) {
        OSPanic("dwc_auth_interface.c", 1051, "\tDWC Auth: failed to set ClientCert\n");
    }
    NHTTPSetProxyDefault(request);
    NHTTPSetVerifyOption(request, 2);
    NHTTPAddHeaderField(request, "User-Agent", "RVL SDK/1.0");

    NHTTPAddHeaderField(request, "Host", DWCi_Auth_GetHost());
    NHTTPAddHeaderField(request, "HTTP_X_GAMECD", OSGetAppGamename());
    DWC_Printf(DWC_REPORTFLAG_AUTH, " HTTP_X_GAMECD = %s\n", OSGetAppGamename());

    switch (type) {
        case DWCi_AUTH_KIND_ACCTCREATE:
            NHTTPAddPostDataAscii(request, "action", base64nize("acctcreate", &buffer));
            DWC_Printf(DWC_REPORTFLAG_AUTH, " action = acctcreate\n");
            break;
        case DWCi_AUTH_KIND_LOGIN:
            NHTTPAddPostDataAscii(request, "action", base64nize("login", &buffer));
            NHTTPAddPostDataAscii(request, "gsbrcd", base64nize(playerId, &buffer));
            DWC_Printf(DWC_REPORTFLAG_AUTH, " action = login\n");
            DWC_Printf(DWC_REPORTFLAG_AUTH, " gsbrcd = %s\n", playerId);
            sprintf(text, "%013llu", userId);
            NHTTPAddPostDataAscii(request, "userid", base64nize(text, &buffer));
            DWC_Printf(DWC_REPORTFLAG_AUTH, " userid = 0x%016llx\n", userId);
            NHTTPAddPostDataAscii(request, "ingamesn",
                                  base64nize_with_len(playerName, &buffer, wcslen(playerName) * sizeof(wchar_t)));
            break;
        case DWCi_AUTH_KIND_SVCLOC:
            NHTTPAddPostDataAscii(request, "action", base64nize("svcloc", &buffer));
            DWC_Printf(DWC_REPORTFLAG_AUTH, " action = svcloc\n");
            NHTTPAddPostDataAscii(request, "svc", base64nize(s_auth_work->svc, &buffer));
            DWC_Printf(DWC_REPORTFLAG_AUTH, " svc = %s\n", s_auth_work->svc);
            sprintf(text, "%013llu", userId);
            NHTTPAddPostDataAscii(request, "userid", base64nize(text, &buffer));
            DWC_Printf(DWC_REPORTFLAG_AUTH, " userid = 0x%016llx\n", userId);
            break;
        case DWCi_AUTH_KIND_PROFCHECK:
            if (s_auth_work->send_userid == TRUE) {
                sprintf(text, "%013llu", userId);
                NHTTPAddPostDataAscii(request, "userid", base64nize(text, &buffer));
                DWC_Printf(DWC_REPORTFLAG_AUTH, " userid = 0x%016llx\n", userId);
            }
            NHTTPAddPostDataAscii(request, "wregion", base64nize(s_auth_work->word_region, &buffer));
            DWC_Printf(DWC_REPORTFLAG_AUTH, " wregion = %s\n", s_auth_work->word_region);
            NHTTPAddPostDataAscii(request, "wtype", "");
            DWC_Printf(DWC_REPORTFLAG_AUTH, " wtype = \n");
            NHTTPAddPostDataAscii(request, "wenc", base64nize("UTF-16BE", &buffer));
            DWC_Printf(DWC_REPORTFLAG_AUTH, " wenc = UTF-16BE\n");
            NHTTPAddPostDataAscii(request, "words",
                                  base64nize_with_len(s_auth_work->words, &buffer, s_auth_work->words_size));
            break;
    }

    NHTTPAddPostDataAscii(request, "sdkver", base64nize("001000", &buffer));
    NHTTPAddPostDataAscii(request, "gamecd", base64nize(OSGetAppGamename(), &buffer));

    // the maker is the group that owns the home directory
    error = NANDGetHomeDir(homeDir);
    if (error == NAND_RESULT_OK) {
        error = NANDGetStatus(homeDir, &status);
        if (error == NAND_RESULT_OK) {
            if (status.groupId == 2) {
                strncpy(text, "02", 3);
            } else {
                sprintf(text, "%c%c", status.groupId >> 8, status.groupId & 0xFF);
            }
        } else {
            DWC_Printf(DWC_REPORTFLAG_AUTH, " NANDGetStatus failed.[%d]\n", error);
            strncpy(text, "00", 3);
        }
    } else {
        DWC_Printf(DWC_REPORTFLAG_AUTH, " NANDGetHomeDir failed.[%d]\n", error);
        strncpy(text, "00", 3);
    }
    NHTTPAddPostDataAscii(request, "makercd", base64nize(text, &buffer));
    DWC_Printf(DWC_REPORTFLAG_AUTH, " makercd = %s\n", text);

    NHTTPAddPostDataAscii(request, "unitcd", base64nize("1", &buffer));

    NETGetWirelessMacAddress(address);
    sprintf(text, "%02x%02x%02x%02x%02x%02x", address[0], address[1], address[2], address[3], address[4], address[5]);
    NHTTPAddPostDataAscii(request, "macadr", base64nize(text, &buffer));
    DWC_Printf(DWC_REPORTFLAG_AUTH, " macadr = %s\n", text);

    sprintf(text, "%02d", SCGetLanguage());
    DWC_Printf(DWC_REPORTFLAG_AUTH, " lang = %s\n", text);
    NHTTPAddPostDataAscii(request, "lang", base64nize(text, &buffer));

    if (s_auth_work->auth_kind != DWCi_AUTH_KIND_PROFCHECK) {
        OSTicksToCalendarTime(OSGetTime(), &calendar);
        sprintf(text, "%02d%02d%02d%02d%02d%02d", calendar.year % 100, calendar.mon + 1, calendar.mday,
                calendar.hour, calendar.min, calendar.sec);
        NHTTPAddPostDataAscii(request, "devtime", base64nize(text, &buffer));
        DWC_Printf(DWC_REPORTFLAG_AUTH, " CalendarTime = %s\n", text);
    }

    if (s_auth_work->ifconfig.selectedMedia == NCD_MEDIA_WIRELESS &&
        s_auth_work->auth_kind != DWCi_AUTH_KIND_PROFCHECK) {
        sprintf(text, "%02d", s_auth_work->ifconfig.netif.wireless.configMethod);
        DWC_Printf(DWC_REPORTFLAG_AUTH, " confmethod = %s\n", text);
        NHTTPAddPostDataAscii(request, "confmethod", base64nize(text, &buffer));
    }

    productCode = SCGetProductCode();
    if (productCode != NULL && SCGetProductSN(&serial)) {
        sprintf(text, "%s%09d", productCode, serial);
        DWC_Printf(DWC_REPORTFLAG_AUTH, " csnum = %s\n", text);
        NHTTPAddPostDataAscii(request, "csnum", base64nize(text, &buffer));
    }

    sprintf(text, "%016lld", DWCi_Np_GetConsoleId());
    DWC_Printf(DWC_REPORTFLAG_AUTH, " cfc = %s\n", text);
    NHTTPAddPostDataAscii(request, "cfc", base64nize(text, &buffer));

    if (s_auth_work->auth_kind != DWCi_AUTH_KIND_PROFCHECK) {
        sprintf(text, "%02d", SCGetProductArea());
        DWC_Printf(DWC_REPORTFLAG_AUTH, " region = %s\n", text);
        NHTTPAddPostDataAscii(request, "region", base64nize(text, &buffer));
    }

    s_auth_work->request_id = NHTTPSendRequestAsync(request);
    s_auth_result.errorcode = RESULT_NONE;
}

// Host of the server's address
static char* DWCi_Auth_GetHost(void) {
    static char host[256];
    char* begin;
    char* end;

    if (s_auth_work->auth_kind != DWCi_AUTH_KIND_PROFCHECK) {
        begin = strstr(s_authserver_hosts[s_authserver], "//");
    } else {
        begin = strstr(s_profserver_hosts[s_authserver], "//");
    }
    strcpy(host, begin + 2);
    end = strstr(host, "/");
    *end = '\0';
    return host;
}

static s64 DWCi_Auth_DateTimeToOSTime(const char* text) {
    OSCalendarTime calendar;

    if (sscanf(text, "%04d%02d%02d%02d%02d%02d", &calendar.year, &calendar.mon, &calendar.mday, &calendar.hour,
               &calendar.min, &calendar.sec) != 6) {
        DWC_Printf(DWC_REPORTFLAG_AUTH, " cannot parse datetime: %s\n", text);
        return 0;
    }

    calendar.mon--;
    calendar.wday = 0;
    calendar.yday = 0;
    calendar.msec = 0;
    calendar.usec = 0;
    return OSCalendarTimeToTicks(&calendar);
}

// An answer consists of "name=value" with the value in base 64.
static void DWCi_Auth_HandleResponse(NHTTPErr error, NHTTPResponse* response, void* param) {
    char value[256];
    char* errorBody;
    char* body;
    char returnCode[4];
    char* token;
    const char* separators;
    BOOL hasReturnCode;
    int status;
    int length;
    int code;

    if (s_auth_result.res != NULL) {
        DWC_Printf(DWC_REPORTFLAG_AUTH, "NHTTPDestroyResponse()\n");
        NHTTPDestroyResponse(s_auth_result.res);
    }
    s_auth_result.res = response;
    DWC_Printf(DWC_REPORTFLAG_AUTH, " request_callback = %d\n", error);

    if (error == NHTTP_ERROR_CANCELED) {
        DWC_Printf(DWC_REPORTFLAG_AUTH, " nhttp canceled(%d)\n", error);
        s_auth_result.errorcode = RESULT_CANCELED;
        return;
    }

    if (error != NHTTP_ERROR_NONE) {
        if (error == NHTTP_ERROR_SSL) {
            DWC_Printf(DWC_REPORTFLAG_AUTH, " ssl error(%d)\n", NHTTPSSLGetError());
        }
        DWC_Printf(DWC_REPORTFLAG_AUTH, " nhttp error(%d)\n", error);
        s_auth_result.errorcode = RESULT_NETWORK_ERROR;
        s_prof_result.failed = TRUE;
        return;
    }

    status = NHTTPGetResultCode(response);
    if (status != 200) {
        DWC_Printf(DWC_REPORTFLAG_AUTH, " status code is not 200, but %d\n", status);
        s_auth_result.errorcode = RESULT_HTTP_ERROR - status;
        if (NHTTPGetBodyAll(response, &errorBody) > 0) {
            DWC_Printf(DWC_REPORTFLAG_AUTH, "%s\n", errorBody);
        } else {
            DWC_Printf(DWC_REPORTFLAG_AUTH, "no body\n", errorBody);
        }
        return;
    }

    separators = "&\r\n";
    hasReturnCode = FALSE;
    if (NHTTPGetBodyAll(response, &body) > 0) {
        DWC_Printf(DWC_REPORTFLAG_AUTH, " %s\n", body);

        for (token = strtok(body, separators); token != NULL; token = strtok(NULL, separators)) {
            if (strncmp(token, "retry=", strlen("retry=")) == 0) {
                length = DWC_Base64Decode(token + strlen("retry="), strlen(token) - strlen("retry="), value,
                                          sizeof(value));
                value[length] = '\0';
                DWC_Printf(DWC_REPORTFLAG_AUTH, " (%d) retry=%s\n", length, value);
            } else if (strncmp(token, "returncd=", strlen("returncd=")) == 0) {
                length = DWC_Base64Decode(token + strlen("returncd="), strlen(token) - strlen("returncd="), value,
                                          sizeof(value));
                value[length] = '\0';
                strcpy(returnCode, value);
                DWC_Printf(DWC_REPORTFLAG_AUTH, " (%d) returncd=%s\n", length, value);
                hasReturnCode = TRUE;
            } else if (strncmp(token, "datetime=", strlen("datetime=")) == 0) {
                length = DWC_Base64Decode(token + strlen("datetime="), strlen(token) - strlen("datetime="), value,
                                          sizeof(value));
                value[length] = '\0';
                s_auth_result.server_timediff = DWCi_Auth_DateTimeToOSTime(value) - OSGetTime();
                DWC_Printf(DWC_REPORTFLAG_AUTH, " (%d) datetime=%s\n", length, value);
            } else if (strncmp(token, "locator=", strlen("locator=")) == 0) {
                length = DWC_Base64Decode(token + strlen("locator="), strlen(token) - strlen("locator="), value,
                                          sizeof(value));
                value[length] = '\0';
                strcpy(s_auth_result.locator, value);
                DWC_Printf(DWC_REPORTFLAG_AUTH, " (%d) locator=%s\n", length, value);
            } else if (strncmp(token, "token=", strlen("token=")) == 0) {
                length = DWC_Base64Decode(token + strlen("token="), strlen(token) - strlen("token="), value,
                                          sizeof(value));
                value[length] = '\0';
                strcpy(s_auth_result.token, value);
                DWC_Printf(DWC_REPORTFLAG_AUTH, " (%d) token=%s\n", length, value);
            } else if (strncmp(token, "challenge=", strlen("challenge=")) == 0) {
                length = DWC_Base64Decode(token + strlen("challenge="), strlen(token) - strlen("challenge="), value,
                                          sizeof(value));
                value[length] = '\0';
                strcpy(s_auth_result.challenge, value);
                DWC_Printf(DWC_REPORTFLAG_AUTH, " (%d) challenge=%s\n", length, value);
            } else if (strncmp(token, "userid=", strlen("userid=")) == 0) {
                length = DWC_Base64Decode(token + strlen("userid="), strlen(token) - strlen("userid="), value,
                                          sizeof(value));
                value[length] = '\0';
                sscanf(value, "%llu", &s_auth_result.userid);
                DWC_Printf(DWC_REPORTFLAG_AUTH, " (%d) userid=%llu\n", length, s_auth_result.userid);
                s_save_data.userid = s_auth_result.userid;
            } else if (strncmp(token, "svchost=", strlen("svchost=")) == 0) {
                length = DWC_Base64Decode(token + strlen("svchost="), strlen(token) - strlen("svchost="), value,
                                          sizeof(value));
                value[length] = '\0';
                strcpy(s_svl_result.svlhost, value);
                DWC_Printf(DWC_REPORTFLAG_AUTH, " (%d) svlhost=%s\n", length, value);
            } else if (strncmp(token, "servicetoken=", strlen("servicetoken=")) == 0) {
                length = DWC_Base64Decode(token + strlen("servicetoken="), strlen(token) - strlen("servicetoken="),
                                          value, sizeof(value));
                value[length] = '\0';
                strcpy(s_svl_result.svltoken, value);
                DWC_Printf(DWC_REPORTFLAG_AUTH, " (%d) servicetoken=%s\n", length, value);
            } else if (strncmp(token, "statusdata=", strlen("statusdata=")) == 0) {
                length = DWC_Base64Decode(token + strlen("statusdata="), strlen(token) - strlen("statusdata="), value,
                                          sizeof(value));
                value[length] = '\0';
                if (value[0] == 'Y') {
                    s_svl_result.status = TRUE;
                } else {
                    s_svl_result.status = FALSE;
                }
                DWC_Printf(DWC_REPORTFLAG_AUTH, " (%d) statusdata=%s\n", length, value);
            } else if (strncmp(token, "prwords=", strlen("prwords=")) == 0) {
                length = DWC_Base64Decode(token + strlen("prwords="), strlen(token) - strlen("prwords="), value,
                                          sizeof(value));
                value[length] = '\0';
                strcpy(s_prof_result.words, value);
            } else {
                DWC_Printf(DWC_REPORTFLAG_AUTH, " unknown token : %s\n", token);
            }
        }
    }

    if (hasReturnCode) {
        code = strtol(returnCode, NULL, 10);
        if (code == 0 && s_auth_work->auth_kind != DWCi_AUTH_KIND_PROFCHECK) {
            DWC_Printf(DWC_REPORTFLAG_AUTH, " cannot parse returncd(%s)\n", returnCode);
            s_auth_result.errorcode = RESULT_NO_RETURN_CODE;
            return;
        }
        if (code == 1 && s_auth_work->auth_kind == DWCi_AUTH_KIND_PROFCHECK) {
            DWC_Printf(DWC_REPORTFLAG_AUTH, " prof server maintenance(%s)\n", returnCode);
            s_auth_result.errorcode = RESULT_PROF_MAINTENANCE;
            return;
        }
        if (code >= 100) {
            if (s_auth_work->auth_kind == DWCi_AUTH_KIND_PROFCHECK && code == 100) {
                DWC_Printf(DWC_REPORTFLAG_AUTH, " prof server retruns error (%d) but ignored by DWC library\n", code);
            } else {
                DWC_Printf(DWC_REPORTFLAG_AUTH, " server retruns error (%d)\n", code);
                s_auth_result.errorcode = RESULT_SERVER_ERROR - code;
                return;
            }
        }
        if (code == 40) {
            s_auth_result.ingamesn_check_result = DWC_INGAMESN_INVALID;
        } else {
            s_auth_result.ingamesn_check_result = DWC_INGAMESN_VALID;
        }
    } else {
        DWC_Printf(DWC_REPORTFLAG_AUTH, " no return code.\n");
        s_auth_result.errorcode = RESULT_NO_RETURN_CODE;
        return;
    }

    s_auth_result.errorcode = RESULT_OK;
}

static void DWCi_Auth_EndProcess(void) {
    DWC_Printf(DWC_REPORTFLAG_AUTH, "DWCi_Auth_EndProcess()\n");
    s_auth_work->auth_free(DWC_ALLOCTYPE_AUTH, s_auth_work, 0);
    s_auth_work = NULL;
    s_auth_state = DWCi_AUTH_STATE_FINISHED;
}

// Goes on after an access to the file; DWCi_AUTH_STATE_NONE means that the case is an error.
static void DWCi_Auth_HandleNandResult(int nextState, int retryState, int noExistsState, int accessState) {
    s_auth_work->is_nand_end = FALSE;

    if (retryState != DWCi_AUTH_STATE_NONE && s_auth_work->nand_result == NAND_RESULT_BUSY &&
        s_auth_work->retry_num < NAND_RETRY_MAX) {
        s_auth_work->retry_num++;
        s_auth_state = retryState;
        return;
    }

    s_auth_work->retry_num = 0;
    if (s_auth_work->nand_result == NAND_RESULT_OK) {
        s_auth_state = nextState;
        return;
    }
    if (noExistsState != DWCi_AUTH_STATE_NONE && s_auth_work->nand_result == NAND_RESULT_NOEXISTS) {
        s_auth_state = noExistsState;
        return;
    }
    if (accessState != DWCi_AUTH_STATE_NONE && s_auth_work->nand_result == NAND_RESULT_ACCESS) {
        s_auth_state = accessState;
        return;
    }

    DWC_Printf(DWC_REPORTFLAG_AUTH, " NAND access failed.[%d]\n", s_auth_work->nand_result);
    if (s_auth_work->nand_result == NAND_RESULT_CORRUPT) {
        s_auth_result.errorcode = RESULT_NAND_CORRUPT;
    } else {
        s_auth_result.errorcode = RESULT_NAND_ERROR;
    }
    DWCi_Auth_EndProcess();
}
