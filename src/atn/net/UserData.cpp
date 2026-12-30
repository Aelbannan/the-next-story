// The account of the player and his friends. The names of the file and of its class are descriptive.
#include <string.h>
#include <wchar.h>

#include "atn/Font.h"
#include "atn/NandManager.h"
#include "atn/StringUtil.h"
#include "atn/net/Manager.h"
#include "dwc/dwc.h"
#include "dwc/dwc_account.h"
#include "tns/save_format.hpp"

namespace atn {
namespace net {

// Names of the keys for the search of a session.
static const char* sKeyNames[] = {"lw_mode", "lw_group", "lw_level", "lw_penalty", "lw_invite"};

int UserData::sFriendIndex;

UserData::UserData() : mVersion(1), mUnk1E4(0), mPenalty(0), mEndCount(0), mKey(0), mError(0) {
    mName[0] = 0;
    memset(&mSetting, 0, sizeof(mSetting));
    memset(mFriendNames, 0, sizeof(mFriendNames));
    memset(mKeys, 0, sizeof(mKeys));
    for (int i = 0; i < FRIEND_NUM; i++) {
        atn::swprintf(mFriendNames[i], L"Friend%02d\0", i + 1);
    }
}

// Writes the friends to the log of the SDK.
// Follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
inline void UserData::ReportFriends() const {
    for (int i = 0; i < FRIEND_NUM; i++) {
        if (DWC_IsValidFriendData(&mFriends[i])) {
            char status[0x101];
            status[0] = 0;
            std::wstring text(GetFriendStatusName(&mFriends[i], status, 0));
            char sjis[0x200];
            atn::Font::instance_->ConvertSjis(sjis, text.c_str(), sizeof(sjis));
            DWC_ReportFriendData(&mUserData, &mFriends[i]);
        }
    }
}

inline void UserData::ClearFriends() {
    memset(mFriends, 0, sizeof(mFriends));
    ReportFriends();
}

int UserData::Create() {
    DWC_CreateUserData(&mUserData);
    DWC_ReportUserData(&mUserData);
    ClearFriends();
    wcsncpy(mName, L"", 16);
    memset(&mSetting, 0, sizeof(mSetting));
    return 1;
}

int UserData::IsDirty() {
    return DWC_CheckDirtyFlag(&mUserData);
}

// It is that of the file, see tns/save_format.hpp.
unsigned int UserData::CalcCheckSum() const {
    return tns::save::calcUserDataCheckSum(*this);
}

int UserData::UpdateCheckSum() {
    mVersion = 1;
    mCheckSum = CalcCheckSum();
    return 1;
}

int UserData::IsBroken() const {
    if (mVersion >= 1) {
        return mCheckSum != CalcCheckSum();
    }
    return 0;
}

int UserData::CreateFriendKey() {
    mKey = DWC_CreateFriendKey(&mUserData);
    return mKey != 0;
}

void UserData::Save() {
    const bool isDirty = DWC_CheckDirtyFlag(&mUserData);
    if (isDirty) {
        DWC_ClearDirtyFlag(&mUserData);
    }
    char file[SAVE_SIZE];
    tns::save::encodeUserData(*this, file);
    if (isDirty) {
        atn::NandManager::WriteFile("online/playerinfo7", 0, file, sizeof(mUserData));
    }
    atn::NandManager::WriteFile("online/playerinfo7", sizeof(mUserData), file + sizeof(mUserData), 0x9B0);
}

inline int UserData::HasFriend(const DWCAccount* account) const {
    for (int i = 0; i < FRIEND_NUM; i++) {
        if (DWC_IsEqualFriendData(&mFriends[i], account)) {
            return 1;
        }
    }
    return 0;
}

int UserData::AddFriend(u64 key, int save) {
    char text[0x200];
    atn::Font::instance_->ConvertSjis(text, MakeFriendKeyText(key).c_str(), sizeof(text));
    if (key == mKey && key != 0) {
        mError = 1;
        return 0;
    }
    if (key == 0 || !DWC_CheckFriendKey(&mUserData, key)) {
        mError = 3;
        return 0;
    }
    int no;
    for (no = GetFirstFriend(0); no != -1; no = GetNextFriend(0)) {
        if (key == GetFriendKey(no)) {
            mError = 2;
            return 0;
        }
    }
    no = FindFreeFriend();
    if (no == -1) {
        mError = 4;
        return 0;
    }
    if (!DWC_CanChangeFriendList()) {
        mError = 5;
        return 0;
    }
    DWCAccount account;
    DWC_CreateFriendKeyToken(&account, key);
    if (HasFriend(&account)) {
        return 0;
    }
    mFriends[no] = account;
    SetFriendName(no, L"");
    memcpy(&mKeys[no], &key, sizeof(key));
    if (save) {
        Save();
    }
    mError = 0;
    return 1;
}

int UserData::DeleteFriend(int no, int save) {
    if (!DWC_CanChangeFriendList()) {
        return 0;
    }
    DWC_DeleteBuddyFriendData(&mFriends[no]);
    if (save) {
        Save();
    }
    return 1;
}

void UserData::SetName(const wchar_t* name, int save) {
    if (wcscmp(mName, name) != 0) {
        wcscpy(mName, name);
        if (save) {
            Save();
        }
        SendName();
    }
}

void UserData::SendName() {
    std::wstring text(L"\\name\\");
    text += mName;
    char sjis[0x100];
    atn::Font::instance_->ConvertSjis(sjis, text.c_str(), text.size() * sizeof(wchar_t));
    tns::dwc::SavePublicDataAsync(sjis, 0);
}

const wchar_t* UserData::GetFriendStatusName(const DWCAccount* account, char* status, int* state) const {
    if (status != 0) {
        status[0] = 0;
    }
    if (account == 0) {
        return 0;
    }
    unsigned char result = DWC_GetFriendStatus(account, status);
    if (state != 0) {
        *state = result;
    }
    switch (result) {
        case DWC_STATUS_OFFLINE:
            return L"OFFLINE";
        case DWC_STATUS_ONLINE:
            return L"ONLINE";
        case DWC_STATUS_PLAYING:
            return L"PLAYING";
        case DWC_STATUS_MATCH_ANYBODY:
            return L"MATCH ANYBODY";
        case DWC_STATUS_MATCH_FRIEND:
            return L"MATCH FRIEND";
        case DWC_STATUS_MATCH_SC_SV:
            return L"MATCH SERVER";
        case DWC_STATUS_MATCH_SC_CL:
            return L"MATCH CLIENT";
        default:
            return 0;
    }
}

int UserData::FindFreeFriend() const {
    for (int i = 0; i < FRIEND_NUM; i++) {
        if (!DWC_IsValidFriendData(&mFriends[i])) {
            return i;
        }
    }
    return -1;
}

std::wstring UserData::GetFriendKeyText() const {
    return MakeFriendKeyText(mKey);
}

std::wstring UserData::MakeFriendKeyText(u64 key) {
    wchar_t text[0x100];
    if (key != 0) {
        u64 high = key / 10000;
        int part2 = key % 10000;
        int part1 = high % 10000;
        int part0 = high / 10000 % 10000;
        atn::swprintf(text, L"%04d-%04d-%04d", part0, part1, part2);
    } else {
        atn::swprintf(text, L"--------------");
    }
    return std::wstring(text);
}

inline bool UserData::IsAccepted(const DWCAccount* account) {
    if (DWC_GetFriendDataType(account) == DWC_FRIENDDATA_GS_PROFILE_ID && DWC_IsBuddyFriendData(account)) {
        return true;
    }
    return false;
}

int UserData::GetFirstFriend(unsigned int kind) {
    sFriendIndex = 0;
    return GetNextFriend(kind);
}

int UserData::GetNextFriend(unsigned int kind) {
    for (int i = sFriendIndex; i < sizeof(mFriends) / sizeof(mFriends[0]); i++) {
        sFriendIndex++;
        if (kind == 1 && !IsAccepted(&mFriends[i])) {
            continue;
        }
        if (DWC_IsValidFriendData(&mFriends[i])) {
            return i;
        }
    }
    return -1;
}

const wchar_t* UserData::GetFriendName(int no) const {
    return mFriendNames[no];
}

void UserData::SetFriendName(int no, const wchar_t* name) {
    atn::swprintf(mFriendNames[no], L"%s\0", name);
}

int UserData::GetFriendProfileId(int no) const {
    return DWC_GetGsProfileId(&mUserData, &mFriends[no]);
}

u64 UserData::GetFriendKey(int no) const {
    u64 key = DWC_GetFriendKey(&mFriends[no]);
    if (key == 0) {
        memcpy(&key, &mKeys[no], sizeof(key));
    }
    return key;
}

int UserData::GetFriendState(int no) const {
    switch (DWC_GetFriendStatus(&mFriends[no], 0)) {
        case DWC_STATUS_OFFLINE:
            return FRIEND_STATE_OFFLINE;
        case DWC_STATUS_ONLINE:
            return FRIEND_STATE_ONLINE;
        case DWC_STATUS_PLAYING:
        case DWC_STATUS_MATCH_ANYBODY:
        case DWC_STATUS_MATCH_FRIEND:
        case DWC_STATUS_MATCH_SC_CL:
            return FRIEND_STATE_PLAYING;
        case DWC_STATUS_MATCH_SC_SV:
            return FRIEND_STATE_SERVER;
        default:
            return -1;
    }
}

const wchar_t* UserData::GetFriendStatus(int no, char* status, int* state) const {
    return GetFriendStatusName(&mFriends[no], status, state);
}

bool UserData::IsFriendAccepted(int no) const {
    return DWC_GetFriendDataType(&mFriends[no]) == DWC_FRIENDDATA_GS_PROFILE_ID;
}

int UserData::IsRemovedByFriend(int no) const {
    return DWCi_IsRemovedByFriend(&mFriends[no]);
}

const char* UserData::GetKeyName(int no) const {
    return sKeyNames[no];
}

void UserData::UpdatePenalty(unsigned int start) {
    if (start == 1) {
        mPenalty += 5;
        if (mPenalty > 0x80) {
            mPenalty = 0x80;
        }
    } else {
        mEndCount++;
        if (mEndCount % 10 == 0) {
            mPenalty -= 10;
        }
        mPenalty -= 5;
        if (mPenalty < 0) {
            mPenalty = 0;
        }
    }
}

}  // namespace net
}  // namespace atn
