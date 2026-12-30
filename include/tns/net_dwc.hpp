#pragma once

// Between the game and Nintendo's DWC library, whose servers are gone. With the setting `multiplayer_mode` the same
// functions work over the local network or a direct connection (src/tns/net/). Without it each of them only calls that
// of DWC, so that the game runs as before.
//
// The names and arguments are those of dwc/dwc_match.h and its neighbors, without the prefix. As in DWC, callbacks only
// come from processFriendsMatch().

#include "dwc/dwc.h"
#include "dwc/dwc_account.h"
#include "dwc/dwc_error.h"

#include <cstddef>

namespace tns {
namespace dwc {

// Reads the setting. From now to stop(), the functions stand for the native multiplayer if it is on. True if it is.
bool start();
void stop();
bool isActive();

// --- Login ---

void InitFriendsMatch(DWCUserData* userData, int productId, const char* secretKey, int sendSize, int recvSize,
                      DWCAccount* list, int listLength);
void ShutdownFriendsMatch();
void ProcessFriendsMatch();
BOOL LoginAsync(const wchar_t* playerName, const char* reserved, DWCLoginCallback callback, void* param);
// Whether the server has taken the name of the player
bool isNameAccepted();
BOOL UpdateServersAsync(const wchar_t* reserved, DWCUpdateServersCallback updateCallback, void* updateParam,
                        DWCFriendStatusCallback statusCallback, void* statusParam,
                        DWCDeleteFriendListCallback deleteCallback, void* deleteParam);
BOOL SetBuddyFriendCallback(DWCBuddyFriendCallback callback, void* param);
BOOL SavePublicDataAsync(char* data, void* param);
int GetLastErrorEx(int* code, u32* type);
void ClearError();

// --- Rooms ---

BOOL SetOwnStatusString(const char* statusString);
BOOL GetOwnStatusString(char* statusString);
u8 AddMatchKeyInt(u8 id, const char* name, const int* value);
u8 AddMatchKeyString(u8 id, const char* name, const char* value);
int GetMatchIntValue(int index, const char* key, int defaultValue);
const char* GetMatchStringValue(int index, const char* key, const char* defaultValue);
u32 GetLastMatchingType();
BOOL ConnectToAnybodyAsync(int type, u8 playerNum, const char* filter, DWCMatchedSCCallback callback, void* param,
                           DWCNewClientCallback newClientCallback, void* newClientParam,
                           DWCEvalPlayerCallback evalCallback, void* evalParam, DWCReservationCallback attemptCallback,
                           const u8* userData, void* attemptParam);
BOOL SetupGameServer(int type, u8 playerNum, DWCMatchedSCCallback callback, void* param,
                     DWCNewClientCallback newClientCallback, void* newClientParam,
                     DWCReservationCallback attemptCallback, const u8* userData, void* attemptParam);
BOOL ConnectToGameServerAsync(int type, int serverIndex, DWCMatchedSCCallback callback, void* param,
                              DWCNewClientCallback newClientCallback, void* newClientParam,
                              DWCReservationCallback attemptCallback, const u8* userData, void* attemptParam);
BOOL RequestSuspendMatchAsync(BOOL suspend, DWCSuspendCallback callback, void* param);
BOOL GetSuspendMatch();
BOOL SetConnectionClosedCallback(DWCConnectionClosedCallback callback, void* param);
int CloseAllConnectionsHard();
int CloseConnectionHard(u8 aid);

// --- The consoles of the room ---

int GetNumConnectionHost();
u8 GetMyAID();
int GetAIDList(u8** aids);
BOOL IsValidAID(u8 aid);
u8 GetServerAID();

// --- Messages ---

BOOL IsSendableReliable(u8 aid);
BOOL SendReliable(u8 aid, const void* buffer, int size);
BOOL SendUnreliable(u8 aid, const void* buffer, int size);
BOOL SetRecvBuffer(u8 aid, void* buffer, int size);
BOOL Ping(u8 aid);
BOOL SetUserSendCallback(DWCUserSendCallback callback, void* param);
BOOL SetUserRecvCallback(DWCUserRecvCallback callback, void* param);
BOOL SetUserRecvTimeoutCallback(DWCUserRecvTimeoutCallback callback, void* param);
BOOL SetUserPingCallback(DWCUserPingCallback callback, void* param);
BOOL SetSendSplitMax(u8 aid, u32 time);
BOOL SetConnectionKeepAliveTime(u32 time);

// --- Only for the native multiplayer ---

// The rooms of friends that were found, instead of a list of friends. A room keeps its number (0 to MAX_ROOMS - 1, for
// ConnectToGameServerAsync) as long as it is there.
constexpr int MAX_ROOMS = 32;

// Consoles in a room of the native multiplayer. Their numbers are smaller.
constexpr unsigned char MAX_MEMBERS = 6;
struct Room {
    int status = 0; // FRIEND_STATUS_ and the mode of MP::Manager2
    int mode = 0;
    int members = 0;
    int maxMembers = 0;
    wchar_t name[16] = {}; // of the host
};
// Looks which rooms are there now. The other two do not, so that the numbers stay as they are.
void updateRooms();
bool getRoom(int no, Room& room);

} // namespace dwc
} // namespace tns
