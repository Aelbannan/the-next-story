#pragma once
#ifndef MP_PROFILEDATA_H
#define MP_PROFILEDATA_H

#include <string.h>

#include "atn/Crc.h"
#include "atn/net/Manager.h"

namespace MP {

// Every file that uses the data has its own copy (0x804FF47C, D2AMpMenu, D2AMpMenuLobby, D2AMpMenuSetMessage).
// D2AMpMenuMessageList and D2AMpMenuResult have the constant as well, without a use.
static const int sCustomDataCrc = atn::crc32("CustomData");

// The start of atn::net::UserSetting as this program writes it, sizeof 0xC0. The names are those of
// atn::net::UserSetting.
struct ProfileData {
    struct MessageSlot {
        MessageSlot() : mCategory(-1), mIndex(0) {}

        short mCategory;  // +0x00
        short mIndex;     // +0x02
    };

    ProfileData() : mId(sCustomDataCrc), mVersion(5), mExp(0), mHelpFlags(0) { memset(mUnk10, 0, sizeof(mUnk10)); }

    // The messages of a new player. Descriptive names; inlined in MP::CheckUserSetting. The order of the two
    // functions follows from that of their tables (0x807596F0, 0x80759718).
    void SetSecondPage() {
        const int indices[10] = {24, 25, 26, 27, 28, 30, 41, 42, 16, 23};
        for (int i = 0; i < 10; i++) {
            mMessages[i + 10].mCategory = 20;
            mMessages[i + 10].mIndex = indices[i];
        }
    }

    void SetFirstPage() {
        const int indices[10] = {0, 14, 15, 12, 17, 24, 29, 27, 16, 23};
        for (int i = 0; i < 10; i++) {
            mMessages[i].mCategory = 20;
            mMessages[i].mIndex = indices[i];
        }
    }

    int mId;                     // +0x00
    int mVersion;                // +0x04
    int mExp;                    // +0x08
    int mHelpFlags;              // +0x0C
    unsigned char mUnk10[8];     // +0x10, never read
    MessageSlot mMessages[40];   // +0x18, four pages of ten messages
    unsigned char mVoiceNos[8];  // +0xB8, sentences on the cross pad and at events
};

inline int IsValid(const atn::net::UserSetting* data) {
    if (data == 0) {
        return 0;
    }
    if (data->mId != sCustomDataCrc || data->mVersion != 5) {
        return 0;
    }
    return 1;
}

}  // namespace MP

#endif  // MP_PROFILEDATA_H
