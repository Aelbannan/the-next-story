// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
// Friend list of the DWC library: keeps it in step with the buddy list of the GameSpy server.
#ifndef DWC_FRIEND_H
#define DWC_FRIEND_H

#include "dwc/dwc.h"
#include "dwc/dwc_account.h"

#include "gp.h"
#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DWC_GP_PROCESS_INTERVAL 300 // ms
#define DWC_FRIEND_UPDATE_WAIT_COUNT 7

// Connection to the stats server.
enum {
    DWC_PERS_STATE_INIT,
    DWC_PERS_STATE_LOGIN,
    DWC_PERS_STATE_CONNECTED,
    DWC_PERS_STATE_NUM
};
#define DWC_GP_STATUS_NO_CHANGE -1

// Keys of the status string that friends see
#define DWC_GP_SSTR_KEY_MATCH_SC_MAX "SCM"
#define DWC_GP_SSTR_KEY_MATCH_SC_NUM "SCN"
#define DWC_GP_SSTR_KEY_MATCH_VERSION "VER"

typedef enum DWCFriendState {
    DWC_FRIEND_STATE_INIT = 0,
    DWC_FRIEND_STATE_PERS_LOGIN = 1, // the servers are updated
    DWC_FRIEND_STATE_LOGON = 2,      // the update is complete
    DWC_FRIEND_STATE_NUM = 3
} DWCFriendState;

enum {
    DWC_BUDDY_UPDATE_STATE_WAIT = 0,
    DWC_BUDDY_UPDATE_STATE_CHECK = 1,
    DWC_BUDDY_UPDATE_STATE_PSEARCH = 2,
    DWC_BUDDY_UPDATE_STATE_COMPLETE = 3,
    DWC_BUDDY_UPDATE_STATE_NUM = 4
};

typedef void (*DWCStorageLoginCallback)(int error, void* param);
typedef void (*DWCSaveToServerCallback)(BOOL success, BOOL isPublic, void* param);
typedef void (*DWCLoadFromServerCallback)(BOOL success, int index, char* data, int length, void* param);

// 0x68 bytes
typedef struct DWCFriendControl {
    /* 0x00 */ DWCFriendState state;
    /* 0x04 */ GPConnection* pGpObj;
    /* 0x08 */ u32 gpProcessCount;
    /* 0x10 */ s64 lastGpProcess;
    /* 0x18 */ int friendListLen;
    /* 0x1C */ DWCAccount* friendList;
    /* 0x20 */ u8 buddyUpdateIdx; // next entry to send to the server
    /* 0x21 */ u8 friendListChanged;
    /* 0x22 */ u8 buddyUpdateState;
    /* 0x23 */ u8 svUpdateComplete;
    /* 0x24 */ u32 persCallbackLevel;
    /* 0x28 */ int profileID;
    /* 0x2C */ const wchar_t* playerName;
    /* 0x30 */ DWCUpdateServersCallback updateCallback;
    /* 0x34 */ void* updateParam;
    /* 0x38 */ DWCFriendStatusCallback statusCallback;
    /* 0x3C */ void* statusParam;
    /* 0x40 */ DWCDeleteFriendListCallback deleteCallback;
    /* 0x44 */ void* deleteParam;
    /* 0x48 */ DWCBuddyFriendCallback buddyCallback;
    /* 0x4C */ void* buddyParam;
    /* 0x50 */ DWCStorageLoginCallback persLoginCallback;
    /* 0x54 */ void* persLoginParam;
    /* 0x58 */ DWCSaveToServerCallback saveCallback;
    /* 0x5C */ DWCLoadFromServerCallback loadCallback;
    /* 0x60 */ GPProfile* reverseBuddyTargets; // argument of the search for reverse buddies
} DWCFriendControl;

u8 DWC_GetFriendStatusSC(const DWCAccount* account, u8* maxEntry, u8* numEntry, char* statusString);
void DWCi_FriendInit(DWCFriendControl* control, GPConnection* connection, const wchar_t* playerName, DWCAccount* list,
                 int listLength);
void DWCi_FriendProcess(void);
BOOL DWCi_IsUpdatingServers(void);
void DWCi_UpdateServersAsync(const char* authToken, const char* partnerChallenge, DWCUpdateServersCallback updateCallback, void* updateParam,
                 DWCFriendStatusCallback statusCallback, void* statusParam, DWCDeleteFriendListCallback deleteCallback,
                 void* deleteParam);
void DWCi_StopFriendProcess(int error, int code);
void DWCi_GPRecvBuddyRequestCallback(GPConnection* connection, GPRecvBuddyRequestArg* arg, void* param);
BOOL DWCi_GPRecvBuddyAuthCallback(GPConnection* connection, GPRecvBuddyAuthArg* arg, void* param);
void DWCi_GPRecvBuddyStatusCallback(GPConnection* connection, GPRecvBuddyStatusArg* arg, void* param);
int DWCi_GetProfileIDFromList(int index);
int DWCi_GetFriendListIndex(int profileId);
void DWCi_InitGPProcessCount(void);
GPResult DWCi_SetGPStatus(int status, const char* statusString, const char* locationString);
void DWCi_ShutdownFriend(void);
BOOL DWCi_GetFriendBuddyStatus(const DWCAccount* account, GPBuddyStatus* status);
void DWCi_BeginCloseStatsConnection(void);
void DWCi_EndCloseStatsConnection(void);

#ifdef __cplusplus
}
#endif

#endif
