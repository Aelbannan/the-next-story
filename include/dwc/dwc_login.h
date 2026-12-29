// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
// Login of the DWC library: authentication and connection to the GameSpy profile server.
#ifndef DWC_LOGIN_H
#define DWC_LOGIN_H

#include "dwc/dwc.h"
#include "dwc/dwc_account.h"

#include "gp.h"
#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DWC_LOGIN_GPCONNECT_TIMEOUT 60000 // ms

typedef enum DWCLoginState {
    DWC_LOGIN_STATE_INIT = 0,
    DWC_LOGIN_STATE_REMOTE_AUTH = 1,      // remote authentication
    DWC_LOGIN_STATE_CONNECTING = 2,   // connects to the profile server
    DWC_LOGIN_STATE_GPGETINFO = 3,    // connects with a new login id
    DWC_LOGIN_STATE_GPSETINFO = 4,  // waits for the name of the new login id
    DWC_LOGIN_STATE_CONNECTED = 5,
    DWC_LOGIN_STATE_NUM = 6
} DWCLoginState;

// 0x268 bytes
typedef struct DWCLoginControl {
    /* 0x000 */ GPConnection* pGpObj;
    /* 0x004 */ DWCLoginState state;
    /* 0x008 */ int productID; // for gpInitialize
    /* 0x00C */ u32 gamecode;
    /* 0x010 */ const wchar_t* playerName;
    /* 0x014 */ DWCLoginCallback callback;
    /* 0x018 */ void* param;
    /* 0x01C */ DWCUserData* userdata;
    // bmwork, http and startTick: github.com/ACreTeam/cf-decomp (dwc_login.h)
    /* 0x020 */ void* bmwork;
    /* 0x024 */ void* http;
    /* 0x028 */ s64 startTick;
    /* 0x030 */ BOOL connectFlag;
    /* 0x038 */ s64 connectTick;
    /* 0x040 */ DWCAccount tempLoginId;
    /* 0x04C */ char authToken[256];
    /* 0x14C */ char partnerChallenge[256];
    /* 0x24C */ char username[24];
} DWCLoginControl;

void DWCi_LoginInit(DWCLoginControl* control, DWCUserData* userData, GPConnection* connection, int productId,
                 u32 gameCode, const wchar_t* playerName, DWCLoginCallback callback, void* param);
BOOL DWCi_LoginAsync(void);
void DWCi_LoginProcess(void);

// Data of the player that is logged in, NULL before the login.
DWCUserData* DWCi_GetUserData(void);

// Ends the login with an error, and the end of the module.
void DWCi_StopLogin(int error, int code);
void DWCi_ShutdownLogin(void);

BOOL DWCi_CheckLogin(void);

#ifdef __cplusplus
}
#endif

#endif
