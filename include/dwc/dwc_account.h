// Accounts of the DWC library: login ids, friend keys and the user data that the game saves.
#ifndef DWC_ACCOUNT_H
#define DWC_ACCOUNT_H

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

// Kinds of an account entry (the lowest two flags).
enum DWCAccountType {
    DWC_FRIENDDATA_NODATA = 0,
    DWC_FRIENDDATA_LOGIN_ID = 1,   // user id and player id
    DWC_FRIENDDATA_FRIEND_KEY = 2, // friend key
    DWC_FRIENDDATA_GS_PROFILE_ID = 3  // GameSpy profile id
};

// Further flags of an account entry.
enum DWCAccountFlag {
    DWC_ACCOUNT_TYPE_MASK = 0x03,
    DWC_ACCOUNT_ESTABLISHED = 0x04, // both sides are buddies
    DWC_ACCOUNT_AUTHORIZED = 0x08, // name descriptive, after DWCi_IsFriendAuthorized
    DWC_ACCOUNT_MUTUAL_BUDDY = 0x10, // name descriptive, after DWCi_SetMutualBuddyFlag
    DWC_ACCOUNT_REQUEST_SENT = 0x20 // name descriptive, after DWCi_IsFriendRequestSent
};

// One entry of the friend list, or a login id. 0x0C bytes. The flags are common to all kinds; the way the game copies an entry
// (0x8050EBCC) shows that they are inside the union.
typedef union DWCAccount {
    /* 0x00 */ u32 mFlags; // 21 bits of flags, 11 bits of the user id
    struct {
        /* 0x00 */ u32 mFlags;
        /* 0x04 */ u32 mUserId; // low word
        /* 0x08 */ u32 mPlayerId;
    } mLoginId;
    struct {
        /* 0x00 */ u32 mFlags;
        /* 0x04 */ u32 mLow; // profile id
        /* 0x08 */ u32 mHigh; // check value
    } mFriendKey;
    struct {
        /* 0x00 */ u32 mFlags;
        /* 0x04 */ int mProfileId;
        /* 0x08 */ u32 mReserved; // cf-decomp
    } mProfile;
} DWCAccount;

// Data of the player; the game keeps it in its save. 0x40 bytes.
typedef struct DWCUserData {
    /* 0x00 */ u32 mSize;
    /* 0x04 */ DWCAccount mPseudo;
    /* 0x10 */ DWCAccount mAuthentic;
    /* 0x1C */ int mProfileId;
    /* 0x20 */ u32 mFlags; // 1: changed, must be saved
    /* 0x24 */ u32 mGameCode;
    /* 0x28 */ u32 mReserved[5];
    /* 0x3C */ u32 mCrc;
} DWCUserData;

// Login ids
u64 DWCi_Acc_GetUserId(const DWCAccount* account);
u32 DWCi_Acc_GetPlayerId(const DWCAccount* account);
void DWCi_Acc_SetUserId(DWCAccount* account, u64 userId);
void DWCi_Acc_SetPlayerId(DWCAccount* account, u32 playerId);

// Friend list entries
BOOL DWC_IsBuddyFriendData(const DWCAccount* account);
BOOL DWCi_IsBuddyFlagSet(const DWCAccount* account);
// 0x806CF160, name descriptive: it was a mutual friend, but is not authorized any more
BOOL DWCi_IsRemovedByFriend(const DWCAccount* account);
BOOL DWCi_IsFriendAuthorized(const DWCAccount* account);
BOOL DWCi_IsFriendRequestSent(const DWCAccount* account);
int DWC_GetFriendDataType(const DWCAccount* account);
void DWCi_SetBuddyFriendData(DWCAccount* account);
void DWCi_SetFriendAuthorized(DWCAccount* account, BOOL set);
void DWCi_SetMutualBuddyFlag(DWCAccount* account, BOOL set);
void DWCi_SetFriendRequestSent(DWCAccount* account, BOOL set);

BOOL DWC_CheckFriendKey(const DWCUserData* userData, u64 friendKey);
void DWCi_Acc_U64ToString32(u64 value, int bits, char* text);
void DWCi_Acc_LoginIdToUserName(const DWCAccount* account, u32 gameCode, char* text);
void DWCi_Acc_CreateUserData(DWCUserData* userData, u32 gameCode);
void DWCi_Acc_CreateTempLoginId(DWCAccount* account);
BOOL DWCi_Acc_CheckConsoleUserId(const DWCAccount* account);
BOOL DWCi_Acc_IsValidLoginId(const DWCAccount* account);
BOOL DWCi_Acc_IsAuthentic(const DWCUserData* userData);
BOOL DWC_IsValidFriendData(const DWCAccount* account);
BOOL DWCi_Acc_IsValidFriendData(const DWCAccount* account);
void DWC_CreateUserData(DWCUserData* userData);
BOOL DWC_CheckUserData(const DWCUserData* userData);
BOOL DWC_CheckHasProfile(const DWCUserData* userData);
void DWCi_Acc_SetLoginIdToUserData(DWCUserData* userData, const DWCAccount* account, int profileId);
BOOL DWC_CheckDirtyFlag(const DWCUserData* userData);
void DWC_ClearDirtyFlag(DWCUserData* userData);
void DWCi_Acc_ClearDirty(DWCUserData* userData);
u64 DWC_GetFriendKey(const DWCAccount* account);
int DWC_GetGsProfileId(const DWCUserData* userData, const DWCAccount* account);
u64 DWC_CreateFriendKey(const DWCUserData* userData);
void DWC_CreateFriendKeyToken(DWCAccount* account, u64 friendKey);
void DWC_SetGsProfileId(DWCAccount* account, int profileId);
void DWC_LoginIdToUserName(const DWCUserData* userData, const DWCAccount* account, char* text);
BOOL DWC_IsEqualFriendData(const DWCAccount* a, const DWCAccount* b);
void DWC_ReportFriendData(const DWCUserData* userData, const DWCAccount* account);
void DWC_ReportUserData(const DWCUserData* userData);

#ifdef __cplusplus
}
#endif

#endif
