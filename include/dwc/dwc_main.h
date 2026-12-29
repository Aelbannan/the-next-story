// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
// Main module of the DWC library: connections between the consoles of a match.
#ifndef DWC_MAIN_H
#define DWC_MAIN_H

#include "dwc/dwc.h"
#include "dwc/dwc_account.h"
#include "dwc/dwc_friend.h"
#include "dwc/dwc_login.h"
#include "dwc/dwc_match.h"

#include "gt2.h"
#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DWC_MAX_PLAYER_NAME 26

// A buddy message with a command of the library
#define DWC_GP_COMMAND_STRING "GPCM"
#define DWC_GP_COMMAND_MATCH_STRING "MAT"

typedef enum DWCState {
    DWC_STATE_INIT = 0,
    DWC_STATE_AVAILABLE_CHECK = 1,
    DWC_STATE_LOGIN = 2,
    DWC_STATE_ONLINE = 3,
    DWC_STATE_MATCHING = 4,
    DWC_STATE_CONNECTED = 5
} DWCState;

// User data of a GT2 connection
typedef struct DWCConnectionInfo {
    /* 0x00 */ u8 index;
    /* 0x01 */ u8 aid;
    /* 0x04 */ int profileID;
} DWCConnectionInfo;

u32 DWC_GetAIDBitmap(void);     // one bit for each console
DWCState DWC_GetState(void);
BOOL DWC_IsServerMyself(void);    // TRUE if this console is the server

// Makes the GT2 socket. Returns 0 if it exists afterwards.
GT2Result DWCi_GT2Startup(void);

GT2Connection DWCi_GetGT2Connection(u8 aid); // NULL if there is none
u8 DWCi_GetConnectionAID(GT2Connection connection);
int DWCi_GT2GetConnectionListIdx(void); // free entry of the list, or -1
GT2Connection* DWCi_GetGT2ConnectionByIdx(int index);
GT2Connection* DWCi_GetGT2ConnectionByProfileID(int profileId, int numHost);
DWCConnectionInfo* DWCi_GetConnectionInfoByIdx(int index);
BOOL DWCi_IsValidAID(u8 aid);
int DWCi_CloseConnectionHard(u8 aid);     // closes the connection at once

void DWCi_GT2ReceivedCallback(GT2Connection connection, GT2Byte* message, int size, GT2Bool reliable);
void DWCi_GT2ClosedProcess(GT2Connection connection, GT2CloseReason reason, BOOL pseud, u8 pseudAID);

u8 DWCi_GetServerOrSubServerAID(void); // the server, also while the match is being made

#ifdef __cplusplus
}
#endif

#endif
