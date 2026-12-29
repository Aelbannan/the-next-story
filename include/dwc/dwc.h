// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
// Interface of the DWC library (Nintendo Wi-Fi Connection) for a game: everything that needs no type of the GameSpy SDK.
// The other headers in this folder hold the rest, which only the library uses.
#ifndef DWC_DWC_H
#define DWC_DWC_H

#include "dwc/dwc_account.h"
#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

// Friends
// Status of a player that friends see (DWC_GetFriendStatus)
enum {
    DWC_STATUS_OFFLINE = 0,
    DWC_STATUS_ONLINE = 1,
    DWC_STATUS_PLAYING = 2,
    DWC_STATUS_MATCH_ANYBODY = 3,
    DWC_STATUS_MATCH_FRIEND = 4,
    DWC_STATUS_MATCH_SC_CL = 5,
    DWC_STATUS_MATCH_SC_SV = 6,
    DWC_STATUS_NUM = 7
};

typedef void (*DWCUpdateServersCallback)(int error, BOOL changed, void* param);
typedef void (*DWCFriendStatusCallback)(int index, u8 status, const char* statusString, void* param);
typedef void (*DWCDeleteFriendListCallback)(int deletedIndex, int sourceIndex, void* param);
typedef void (*DWCBuddyFriendCallback)(int index, void* param);

u8 DWC_GetFriendStatus(const DWCAccount* account, char* statusString);
BOOL DWC_SetOwnStatusString(const char* statusString);
BOOL DWC_GetOwnStatusString(char* statusString);
BOOL DWC_CanChangeFriendList(void);
void DWC_DeleteBuddyFriendData(DWCAccount* account);
BOOL DWC_SetBuddyFriendCallback(DWCBuddyFriendCallback callback, void* param);
BOOL DWC_SavePublicDataAsync(char* data, void* param);

// Login, matching and connections
typedef void (*DWCLoginCallback)(int error, int profileId, void* param);
typedef void (*DWCMatchedSCCallback)(int error, BOOL cancel, BOOL self, BOOL isServer, int index, void* param);
typedef void (*DWCSuspendCallback)(int error, int suspend, void* param);
typedef void (*DWCNewClientCallback)(int index, void* param);
typedef int (*DWCEvalPlayerCallback)(int index, void* param);
typedef BOOL (*DWCReservationCallback)(u8* userData, void* param);
typedef void (*DWCConnectionClosedCallback)(int error, BOOL isLocal, BOOL isServer, u8 aid, int index, void* param);

void DWC_InitFriendsMatch(DWCUserData* userData, int productId, const char* secretKey, int sendSize, int recvSize,
                 DWCAccount* list, int listLength);
void DWC_ShutdownFriendsMatch(void);
void DWC_ProcessFriendsMatch(void); // process
BOOL DWC_LoginAsync(const wchar_t* playerName, const char* reserved, DWCLoginCallback callback, void* param);
BOOL DWC_UpdateServersAsync(const wchar_t* reserved, DWCUpdateServersCallback updateCallback, void* updateParam,
                 DWCFriendStatusCallback statusCallback, void* statusParam, DWCDeleteFriendListCallback deleteCallback,
                 void* deleteParam);
BOOL DWC_ConnectToAnybodyAsync(int type, u8 playerNum, const char* filter, DWCMatchedSCCallback callback, void* param,
                 DWCNewClientCallback newClientCallback, void* newClientParam,
                 DWCEvalPlayerCallback evalCallback, void* evalParam,
                 DWCReservationCallback attemptCallback, const u8* userData, void* attemptParam);
BOOL DWC_SetupGameServer(int type, u8 playerNum, DWCMatchedSCCallback callback, void* param,
                 DWCNewClientCallback newClientCallback, void* newClientParam,
                 DWCReservationCallback attemptCallback, const u8* userData, void* attemptParam);
BOOL DWC_ConnectToGameServerAsync(int type, int serverIndex, DWCMatchedSCCallback callback, void* param,
                 DWCNewClientCallback newClientCallback, void* newClientParam,
                 DWCReservationCallback attemptCallback, const u8* userData, void* attemptParam);
BOOL DWC_SetConnectionClosedCallback(DWCConnectionClosedCallback callback, void* param);
int DWC_CloseAllConnectionsHard(void);
int DWC_CloseConnectionHard(u8 aid);

// A console of a match has an id ("aid"). 0xFF: none.
int DWC_GetNumConnectionHost(void);     // number of consoles
u8 DWC_GetMyAID(void);      // this console
int DWC_GetAIDList(u8** aids); // all consoles that are connected
BOOL DWC_IsValidAID(u8 aid);  // TRUE if the console can be used
u8 DWC_GetServerAID(void);      // the server

// Keys that the application adds to the server list, and the match
u8 DWC_AddMatchKeyInt(u8 id, const char* name, const int* value);
u8 DWC_AddMatchKeyString(u8 id, const char* name, const char* value);
int DWC_GetMatchIntValue(int index, const char* key, int defaultValue);
const char* DWC_GetMatchStringValue(int index, const char* key, const char* defaultValue);
u32 DWC_GetLastMatchingType(void); // id of the match
BOOL DWC_RequestSuspendMatchAsync(BOOL suspend, DWCSuspendCallback callback, void* param);
BOOL DWC_GetSuspendMatch(void); // TRUE if the match accepts no more consoles

// Transfer of data
typedef void (*DWCUserSendCallback)(int size, u8 aid, void* param);
typedef void (*DWCUserRecvCallback)(u8 aid, u8* buffer, int size, void* param);
typedef void (*DWCUserRecvTimeoutCallback)(u8 aid, void* param);
typedef void (*DWCUserPingCallback)(int latency, u8 aid, void* param);

BOOL DWC_IsSendableReliable(u8 aid);
BOOL DWC_SendReliable(u8 aid, const void* buffer, int size);
BOOL DWC_SendUnreliable(u8 aid, const void* buffer, int size);
BOOL DWC_SetRecvBuffer(u8 aid, void* buffer, int size);
BOOL DWC_Ping(u8 aid);
BOOL DWC_SetUserSendCallback(DWCUserSendCallback callback, void* param);
BOOL DWC_SetUserRecvCallback(DWCUserRecvCallback callback, void* param);
BOOL DWC_SetUserRecvTimeoutCallback(DWCUserRecvTimeoutCallback callback, void* param);
BOOL DWC_SetUserPingCallback(DWCUserPingCallback callback, void* param);
BOOL DWC_SetSendSplitMax(u8 aid, u32 time);
BOOL DWC_SetConnectionKeepAliveTime(u32 time);

// Match in the local network: start, callbacks, work of each frame and end; number of this console or -1, number of
// connected players, message to a player
void LanMatchStart(int arg0);  // 0x806A8200, name descriptive
void LanMatchSetRecvCallback(void (*callback)(int player, u8* message, int size));  // 0x806A8270, name descriptive
void LanMatchSetSendCallback(void (*callback)(int size, int player));  // 0x806A8280, name descriptive
void LanMatchProcess(void);  // 0x806A8290, name descriptive
BOOL LanMatchSetPlayerNum(int playerNum, void (*callback)(int result));  // 0x806A8D90, name descriptive
void LanMatchEnd(void);  // 0x806A8DB0, name descriptive
int LanMatchGetMyPlayer(void);  // 0x806A8E40, name descriptive
int LanMatchGetPlayerNum(void);  // 0x806A8E70, name descriptive
BOOL LanMatchSend(int player, const u8* message, int size, BOOL reliable);  // 0x806A8E80, name descriptive

#ifdef __cplusplus
}
#endif

#endif
