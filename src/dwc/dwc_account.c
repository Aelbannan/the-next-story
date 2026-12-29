#include "dwc/dwc_account.h"

#include "dwc/dwc_auth_interface.h"
#include "dwc/dwc_init.h"
#include "dwc/dwc_nonport.h"
#include "dwc/dwc_report.h"
#include "dwc/dwci_np_math.h"

#include <revolution/OS.h>
#include <stdio.h>
#include <string.h>

#define USER_ID_BITS 43
#define PLAYER_ID_BITS 32
#define LOGIN_ID_LENGTH 21
#define FRIEND_KEY_LENGTH 13

#define CRC8_POLYNOMIAL 7
#define CRC32_POLYNOMIAL 0xEDB88320

#define FLAG_SHIFT 11
#define FLAG_MASK 0x1FFFFF
#define USER_ID_HIGH_MASK 0x7FF

static inline u32 DWCi_GetFlags(const DWCAccount* account) {
    return account->mFlags >> FLAG_SHIFT;
}

static inline void DWCi_SetFlags(DWCAccount* account, u32 flags) {
    if (flags & ~FLAG_MASK) {
        return;
    }

    account->mFlags = (account->mFlags & USER_ID_HIGH_MASK) | (flags << FLAG_SHIFT);
}

static inline u32 DWCi_GetType(const DWCAccount* account) {
    return DWCi_GetFlags(account) & DWC_ACCOUNT_TYPE_MASK;
}

static inline void DWCi_SetType(DWCAccount* account, u32 type) {
    DWCi_SetFlags(account, (DWCi_GetFlags(account) & ~DWC_ACCOUNT_TYPE_MASK) | type);
}

static inline u64 DWCi_GetFriendKey(const DWCAccount* account) {
    return ((u64)account->mFriendKey.mHigh << 32) | account->mFriendKey.mLow;
}

static inline void DWCi_ChangeFlag(DWCAccount* account, u32 flag, BOOL set) {
    u32 flags;

    if (set) {
        flags = DWCi_GetFlags(account);
        flags = (flags & (FLAG_MASK & ~flag)) | flag;
    } else {
        flags = DWCi_GetFlags(account);
        flags &= ~flag;
    }
    DWCi_SetFlags(account, flags);
}

// The checksum covers the words of the user data in little endian order, except the checksum itself.
#define USER_DATA_WORDS (sizeof(DWCUserData) / sizeof(u32))
#define CRC_SIZE (sizeof(DWCUserData) - sizeof(u32))

// This function follows the published source of dwc_account.c (github.com/ACreTeam/cf-decomp, DWC_Acc_CreateFriendKey).
// The high word of a friend key is a check value of the profile id and the game code.
static int DWCi_CalcCheckValue(int profileId, u32 gameCode, int version) {
    u32 code[2];
    int value;
    u32 data[2]; // code in little endian order
    u8 table[256];
    u8 digest[16];

    code[0] = profileId;
    code[1] = gameCode;
    DWCi_Np_ToLE(code, data, sizeof(code));

    switch (version) {
        case 0:
            MATHi_CRC8InitTable(table, CRC8_POLYNOMIAL);
            value = MATH_CalcCRC8(table, data, sizeof(data)) & 0x7F;
            break;
        case 1:
            MATH_CalcMD5(digest, data, sizeof(data));
            value = digest[0] >> 1;
            break;
    }
    return value;
}

static u64 DWCi_MakeFriendKey(int profileId, u32 gameCode, int version) {
    return ((u64)DWCi_CalcCheckValue(profileId, gameCode, version) << 32) | (u32)profileId;
}

static BOOL DWCi_CheckFriendKey(u64 friendKey, u32 gameCode, int version) {
    int profileId = (int)friendKey;

    if (profileId <= 0) {
        return FALSE;
    }

    return friendKey == DWCi_MakeFriendKey(profileId, gameCode, version);
}

// The place of its text, before all others of the file, shows that this is a function of its
// own, and not a static one.
void DWCi_FriendKeyToText(u64 friendKey, char* text) {
    snprintf(text, FRIEND_KEY_LENGTH, "%012llu", friendKey);
}

u64 DWCi_Acc_GetUserId(const DWCAccount* account) {
    return ((u64)(account->mFlags & USER_ID_HIGH_MASK) << 32) | account->mLoginId.mUserId;
}

u32 DWCi_Acc_GetPlayerId(const DWCAccount* account) {
    return account->mLoginId.mPlayerId;
}

void DWCi_Acc_SetUserId(DWCAccount* account, u64 userId) {
    u32 high = (u32)(userId >> 32);

    if (!(high & ~USER_ID_HIGH_MASK)) {
        account->mFlags = (account->mFlags & ~USER_ID_HIGH_MASK) | high;
    }
    account->mLoginId.mUserId = (u32)userId;
}

void DWCi_Acc_SetPlayerId(DWCAccount* account, u32 playerId) {
    account->mLoginId.mPlayerId = playerId;
}

BOOL DWC_IsBuddyFriendData(const DWCAccount* account) {
    u32 flags = DWCi_GetFlags(account);

    if (DWCi_IsBuddyFlagSet(account) && (flags & DWC_ACCOUNT_AUTHORIZED) == DWC_ACCOUNT_AUTHORIZED) {
        return TRUE;
    }

    return FALSE;
}

BOOL DWCi_IsBuddyFlagSet(const DWCAccount* account) {
    u32 flags = DWCi_GetFlags(account);

    if ((flags & DWC_ACCOUNT_TYPE_MASK) == DWC_FRIENDDATA_GS_PROFILE_ID) {
        return (flags & DWC_ACCOUNT_ESTABLISHED) == DWC_ACCOUNT_ESTABLISHED;
    }

    return FALSE;
}

BOOL DWCi_IsRemovedByFriend(const DWCAccount* account) {
    u32 flags = DWCi_GetFlags(account);

    if ((flags & DWC_ACCOUNT_MUTUAL_BUDDY) == DWC_ACCOUNT_MUTUAL_BUDDY &&
        (flags & DWC_ACCOUNT_AUTHORIZED) != DWC_ACCOUNT_AUTHORIZED) {
        return TRUE;
    }

    return FALSE;
}

BOOL DWCi_IsFriendAuthorized(const DWCAccount* account) {
    return (DWCi_GetFlags(account) & DWC_ACCOUNT_AUTHORIZED) == DWC_ACCOUNT_AUTHORIZED;
}

BOOL DWCi_IsFriendRequestSent(const DWCAccount* account) {
    return (DWCi_GetFlags(account) & DWC_ACCOUNT_REQUEST_SENT) == DWC_ACCOUNT_REQUEST_SENT;
}

int DWC_GetFriendDataType(const DWCAccount* account) {
    return DWCi_GetType(account);
}

void DWCi_SetBuddyFriendData(DWCAccount* account) {
    u32 flags = DWCi_GetFlags(account);

    if ((flags & DWC_ACCOUNT_TYPE_MASK) == DWC_FRIENDDATA_GS_PROFILE_ID) {
        DWCi_SetFlags(account, (flags & ~DWC_ACCOUNT_ESTABLISHED) | DWC_ACCOUNT_ESTABLISHED);
    }
}

void DWCi_SetFriendAuthorized(DWCAccount* account, BOOL set) {
    DWCi_ChangeFlag(account, DWC_ACCOUNT_AUTHORIZED, set);
}

void DWCi_SetMutualBuddyFlag(DWCAccount* account, BOOL set) {
    DWCi_ChangeFlag(account, DWC_ACCOUNT_MUTUAL_BUDDY, set);
}

void DWCi_SetFriendRequestSent(DWCAccount* account, BOOL set) {
    DWCi_ChangeFlag(account, DWC_ACCOUNT_REQUEST_SENT, set);
}

BOOL DWC_CheckFriendKey(const DWCUserData* userData, u64 friendKey) {
    return DWCi_CheckFriendKey(friendKey, userData->mGameCode, 1);
}

// Writes a value in base 32.
void DWCi_Acc_U64ToString32(u64 value, int bits, char* text) {
    int i;
    int length = (bits + 4) / 5;
    const char* digits = "0123456789abcdefghijklmnopqrstuv";

    for (i = 0; i < length; i++) {
        *(text + length - 1 - i) = digits[value & 0x1F];
        value >>= 5;
    }
    text[length] = '\0';
}

// Name of a login id on the server: user id, game code and player id.
void DWCi_Acc_LoginIdToUserName(const DWCAccount* account, u32 gameCode, char* text) {
    char userId[LOGIN_ID_LENGTH];
    char playerId[LOGIN_ID_LENGTH];

    DWCi_Acc_U64ToString32(DWCi_Acc_GetUserId(account), USER_ID_BITS, userId);
    DWCi_Acc_U64ToString32(DWCi_Acc_GetPlayerId(account), PLAYER_ID_BITS, playerId);
    snprintf(text, LOGIN_ID_LENGTH, "%s%c%c%c%c%s", userId, gameCode >> 24, (gameCode >> 16) & 0xFF,
             (gameCode >> 8) & 0xFF, gameCode & 0xFF, playerId);
}

void DWCi_Acc_CreateUserData(DWCUserData* userData, u32 gameCode) {
    u32 table[256];
    u32 data[USER_DATA_WORDS];

    memset(userData, 0, sizeof(DWCUserData));
    userData->mSize = sizeof(DWCUserData);
    userData->mProfileId = 0;
    userData->mGameCode = gameCode;
    DWCi_Acc_CreateTempLoginId(&userData->mPseudo);
    DWCi_SetType(&userData->mAuthentic, DWC_FRIENDDATA_NODATA);
    MATHi_CRC32InitTableRev(table, CRC32_POLYNOMIAL);
    DWCi_Np_ToLE(userData, data, sizeof(DWCUserData));
    userData->mCrc = MATH_CalcCRC32(table, data, CRC_SIZE);
    userData->mFlags |= 1;
}

void DWCi_Acc_CreateTempLoginId(DWCAccount* account) {
    MATHRandContext32 context;

    MATH_InitRand32(&context, (u32)DWCi_Np_GetTick());
    DWCi_Acc_SetUserId(account, DWCi_Auth_GetConsoleUserId());
    DWCi_Acc_SetPlayerId(account, MATH_Rand32(&context, 0));
    DWCi_SetType(account, DWC_FRIENDDATA_LOGIN_ID);
}

BOOL DWCi_Acc_CheckConsoleUserId(const DWCAccount* account) {
    return DWCi_Acc_GetUserId(account) == DWCi_Auth_GetConsoleUserId();
}

BOOL DWCi_Acc_IsValidLoginId(const DWCAccount* account) {
    return DWCi_GetType(account) == DWC_FRIENDDATA_LOGIN_ID;
}

BOOL DWCi_Acc_IsAuthentic(const DWCUserData* userData) {
    return DWCi_Acc_IsValidLoginId(&userData->mAuthentic);
}

BOOL DWC_IsValidFriendData(const DWCAccount* account) {
    return DWCi_GetType(account) != DWC_FRIENDDATA_NODATA;
}

BOOL DWCi_Acc_IsValidFriendData(const DWCAccount* account) {
    return DWCi_GetType(account) != DWC_FRIENDDATA_NODATA;
}

void DWC_CreateUserData(DWCUserData* userData) {
    DWCi_Acc_CreateUserData(userData, DWCi_GetGamecode());
}

BOOL DWC_CheckUserData(const DWCUserData* userData) {
    u32 table[256];
    u32 data[USER_DATA_WORDS];
    u32 crc;

    MATHi_CRC32InitTableRev(table, CRC32_POLYNOMIAL);
    DWCi_Np_ToLE(userData, data, sizeof(DWCUserData));
    crc = MATH_CalcCRC32(table, data, CRC_SIZE);
    return crc == userData->mCrc;
}

// Removed by the linker. Reconstructed from the texts at 0x807C1CF4, 0x807C1D00 and 0x807C1D08; the name and body are not
// proven. Prints the words of the user data and if its checksum is right.
void DWCi_DumpUserData(const DWCUserData* userData) {
    const u32* data = (const u32*)userData;
    int i;

    for (i = 0; i < USER_DATA_WORDS; i++) {
        DWC_Printf(DWC_REPORTFLAG_ALL, "%08x: %08x\n", i * sizeof(u32), data[i]);
    }

    if (DWC_CheckUserData(userData)) {
        DWC_Printf(DWC_REPORTFLAG_ALL, "valid\n");
    } else {
        DWC_Printf(DWC_REPORTFLAG_ALL, "invalid\n");
    }
}

BOOL DWC_CheckHasProfile(const DWCUserData* userData) {
    return (DWCi_Acc_IsAuthentic(userData) && userData->mProfileId > 0) ? TRUE : FALSE;
}

void DWCi_Acc_SetLoginIdToUserData(DWCUserData* userData, const DWCAccount* account, int profileId) {
    u32 table[256];
    u32 data[USER_DATA_WORDS];

    userData->mAuthentic = *account;
    userData->mProfileId = profileId;
    MATHi_CRC32InitTableRev(table, CRC32_POLYNOMIAL);
    DWCi_Np_ToLE(userData, data, sizeof(DWCUserData));
    userData->mCrc = MATH_CalcCRC32(table, data, CRC_SIZE);
    userData->mFlags |= 1;
}

BOOL DWC_CheckDirtyFlag(const DWCUserData* userData) {
    return userData->mFlags & 1;
}

void DWC_ClearDirtyFlag(DWCUserData* userData) {
    DWCi_Acc_ClearDirty(userData);
}

void DWCi_Acc_ClearDirty(DWCUserData* userData) {
    u32 table[256];
    u32 data[USER_DATA_WORDS];

    userData->mFlags &= ~1;
    MATHi_CRC32InitTableRev(table, CRC32_POLYNOMIAL);
    DWCi_Np_ToLE(userData, data, sizeof(DWCUserData));
    userData->mCrc = MATH_CalcCRC32(table, data, CRC_SIZE);
}

u64 DWC_GetFriendKey(const DWCAccount* account) {
    if (DWCi_GetType(account) == DWC_FRIENDDATA_FRIEND_KEY) {
        return DWCi_GetFriendKey(account);
    }

    return 0;
}

static int DWCi_GetProfileId(u64 friendKey, u32 gameCode) {
    int i;

    for (i = 0; i < 2; i++) {
        if (DWCi_CheckFriendKey(friendKey, gameCode, i)) {
            return (int)(friendKey & 0xFFFFFFFF);
        }
    }

    return 0;
}

// Profile id of an entry: 0 if it is not valid, -1 if it is not known yet.
int DWC_GetGsProfileId(const DWCUserData* userData, const DWCAccount* account) {
    switch (DWCi_GetType(account)) {
        case DWC_FRIENDDATA_FRIEND_KEY:
            return DWCi_GetProfileId(DWC_GetFriendKey(account), userData->mGameCode);
        case DWC_FRIENDDATA_GS_PROFILE_ID:
            return account->mProfile.mProfileId;
        case DWC_FRIENDDATA_LOGIN_ID:
            return -1;
        default:
            return 0;
    }
}

u64 DWC_CreateFriendKey(const DWCUserData* userData) {
    u64 friendKey = 0;

    if (userData->mProfileId != 0) {
        friendKey = DWCi_MakeFriendKey(userData->mProfileId, userData->mGameCode, 1);
    }

    return friendKey;
}

void DWC_CreateFriendKeyToken(DWCAccount* account, u64 friendKey) {
    memset(account, 0, sizeof(DWCAccount));
    account->mFriendKey.mLow = (u32)friendKey;
    account->mFriendKey.mHigh = (u32)(friendKey >> 32);
    DWCi_SetType(account, DWC_FRIENDDATA_FRIEND_KEY);
}

void DWC_SetGsProfileId(DWCAccount* account, int profileId) {
    memset(account, 0, sizeof(DWCAccount));
    account->mProfile.mProfileId = profileId;
    DWCi_SetType(account, DWC_FRIENDDATA_GS_PROFILE_ID);
}

void DWC_LoginIdToUserName(const DWCUserData* userData, const DWCAccount* account, char* text) {
    DWCi_Acc_LoginIdToUserName(account, userData->mGameCode, text);
}

BOOL DWC_IsEqualFriendData(const DWCAccount* a, const DWCAccount* b) {
    u32 type = DWCi_GetType(a);

    if (type != DWCi_GetType(b)) {
        return FALSE;
    }

    if (type == DWC_FRIENDDATA_GS_PROFILE_ID) {
        return a->mProfile.mProfileId == b->mProfile.mProfileId;
    }
    if (type == DWC_FRIENDDATA_LOGIN_ID) {
        return DWCi_Acc_GetUserId(a) == DWCi_Acc_GetUserId(b) && DWCi_Acc_GetPlayerId(a) == DWCi_Acc_GetPlayerId(b);
    }
    if (type == DWC_FRIENDDATA_FRIEND_KEY) {
        return DWCi_GetFriendKey(a) == DWCi_GetFriendKey(b);
    }

    return FALSE;
}

// TRUE if the entry is a GameSpy profile id with both of its flags.
static inline BOOL DWCi_HasProfileFlags(const DWCAccount* account) {
    if (DWCi_GetType(account) == DWC_FRIENDDATA_GS_PROFILE_ID &&
        (DWCi_GetFlags(account) & DWC_ACCOUNT_ESTABLISHED) == DWC_ACCOUNT_ESTABLISHED &&
        (DWCi_GetFlags(account) & DWC_ACCOUNT_AUTHORIZED) == DWC_ACCOUNT_AUTHORIZED) {
        return TRUE;
    }

    return FALSE;
}

void DWC_ReportFriendData(const DWCUserData* userData, const DWCAccount* account) {
    char loginId[LOGIN_ID_LENGTH];
    char friendKey[FRIEND_KEY_LENGTH];
    u32 type = DWCi_GetType(account);

    if (type == DWC_FRIENDDATA_GS_PROFILE_ID) {
        if (DWCi_HasProfileFlags(account)) {
            DWC_Printf(DWC_REPORTFLAG_DEBUG, " GS_ID : %d (ok)\n", account->mProfile.mProfileId);
        } else {
            DWC_Printf(DWC_REPORTFLAG_DEBUG, " GS_ID : %d\n", account->mProfile.mProfileId);
        }
    } else if (type == DWC_FRIENDDATA_FRIEND_KEY) {
        DWCi_FriendKeyToText(DWCi_GetFriendKey(account), friendKey);
        DWC_Printf(DWC_REPORTFLAG_DEBUG, " F_KEY : %s\n", friendKey);
    } else if (type == DWC_FRIENDDATA_LOGIN_ID) {
        DWCi_Acc_LoginIdToUserName(account, userData->mGameCode, loginId);
        DWC_Printf(DWC_REPORTFLAG_DEBUG, " LN_ID : %s\n", loginId);
    } else {
        DWC_Printf(DWC_REPORTFLAG_DEBUG, " NO_DATA \n");
    }
}

void DWC_ReportUserData(const DWCUserData* userData) {
    DWC_Printf(DWC_REPORTFLAG_ALL, "*******************************\n");
    DWC_Printf(DWC_REPORTFLAG_ALL, " [pseudo login id]\n");
    DWC_ReportFriendData(userData, &userData->mPseudo);
    DWC_Printf(DWC_REPORTFLAG_ALL, "+++++++++++++++++++++++++++++++\n");
    DWC_Printf(DWC_REPORTFLAG_ALL, " [authentic login id]\n");
    DWC_ReportFriendData(userData, &userData->mAuthentic);
    DWC_Printf(DWC_REPORTFLAG_ALL, "+++++++++++++++++++++++++++++++\n");
    DWC_Printf(DWC_REPORTFLAG_ALL, " GS_ID : %d\n", userData->mProfileId);
    DWC_Printf(DWC_REPORTFLAG_ALL, "*******************************\n");
}
