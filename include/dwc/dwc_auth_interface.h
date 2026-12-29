// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
// Interface to the authentication server.
#ifndef DWC_AUTH_INTERFACE_H
#define DWC_AUTH_INTERFACE_H

#include "dwc/dwc_init.h"
#include "dwc/dwc_memfunc.h"
#include "dwc/dwc_nastime.h"
#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

// Answer of the profanity check of words.
typedef struct DWCProfResult {
    /* 0x00 */ char words[0x34]; // one character for each word
    /* 0x34 */ BOOL failed;
} DWCProfResult;

// Selects the server: test, release or development.
BOOL DWCi_Auth_InitInterface(DWC_AuthServer server);
DWC_AuthServer DWCi_Auth_GetServer(void);

// Starts the authentication; the user id is 0 if the login id is not authenticated yet.
BOOL DWCi_Auth_StartAuthentication(const wchar_t* playerName, const char* playerId, u64 userId, DWCAllocFunc alloc,
                                   DWCFreeFunc free);

// Starts the profanity check of words.
BOOL DWCi_Auth_Prof_StartAuthentication(const void* words, int size, char region, DWCAllocFunc alloc, DWCFreeFunc free);

void DWCi_Auth_AbortAuthentication(void); // abort
void DWCi_Auth_ProcessAuthentication(void); // process

// Result of the authentication.
BOOL DWCi_Auth_IsFinished(void);
BOOL DWCi_Auth_IsSucceeded(void);
int DWCi_Auth_GetErrorCode(void);
void DWCi_Auth_GetGameSpyToken(char* authToken, char* partnerChallenge);
void DWCi_Auth_ReleaseResult(void);

// User id of this console, and whether the server has given it.
u64 DWCi_Auth_GetConsoleUserId(void);
BOOL DWCi_Auth_IsConsoleUserIdAuthentic(void);

DWCIngamesnCheckResult DWCi_Auth_GetIngamesnCheckResult(void);
DWCProfResult* DWCi_Auth_GetProfResult(void);  // 0x806D16B0, name descriptive

#ifdef __cplusplus
}
#endif

#endif
