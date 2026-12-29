#pragma once
#ifndef MP_TABLE_H
#define MP_TABLE_H

#include <string.h>

#include "atn/SimpleArray.h"
#include "atn/SimpleVector.h"
#include "atn/ptr_string.h"
#include "atn/static_vector.h"

namespace MP {

// The three tables are members of MP::Manager2. The names of the classes follow the names of the files.

// Items that a player can win, item_table.csv. sizeof 0x23B4.
class ItemTable {
public:
    // Block that starts with its number, sizeof 0x104.
    struct Group {
        Group() { memset(this, 0, sizeof(*this)); }

        int mNo;           // +0x00
        int mItemIds[32];  // +0x04
        int mWeights[32];  // +0x84, 10 where the file has nothing
    };

    void Parse(const char* data, unsigned int size);        // 0x805061CC, name descriptive: reads the file
    const Group* GetGroup(int no) const;                    // 0x80506530, name descriptive: 0 if there is none
    int ChooseItem(int mode, int stage, int place) const;  // 0x80506560, name descriptive

private:
    // Inlined in MP::ItemTable::ChooseItem, GetGroup is the same function out of line.
    const Group* Find(int no) const {
        for (unsigned int i = 0; i < mGroups.size(); i++) {
            const Group& group = mGroups[i];
            if (group.mNo == no) {
                return &group;
            }
        }
        return 0;
    }

    atn::static_vector<Group, 32> mGroups;   // +0x0000
    atn::static_vector<int, 16> mPvp[6];     // +0x2084, numbers of groups by place, the last row is for the last one
    atn::static_vector<int, 16> mRaid[6];    // +0x221C, by stage, the last row is the group with the special items
};

// Voice message of the online game, sizeof 0x1C (0x804C54FC). The names are descriptive.
struct PlayMessage {
    // Copied as one block of 8 bytes.
    struct Info {
        unsigned int mGroups : 24;  // +0x00, one bit for each group of the message menu (0x804CCA7C)
        unsigned int mSentenceId : 8;  // the same sentence of another character has the same number
        unsigned int mSpeaker : 8;  // +0x04, category of the speaker, 19 for all (0x804CC27C)
        unsigned int mUnk04 : 24;  // never used
    };

    PlayMessage() { memset(this, 0, sizeof(*this)); }  // 0x805072C8

    const wchar_t* GetText() const { return mText.c_str(); }

    unsigned int mSound;         // +0x00, number for atn::SE::Play (0x804CA200)
    Info mInfo;                  // +0x04
    short mTime;                 // +0x0C, how long it is shown (MP::Manager2::ShowMessage)
    int mCharaId;                // +0x10, 0 for none (0x804CC244)
    atn::ptr_string_base<wchar_t, 0> mText;  // +0x14
};

// All messages by category, voice_table_xx.u16, sizeof 0x100, constructed at 0x804D059C. The names are descriptive.
class PlayMessageTable {
public:
    PlayMessageTable() : mText(0) {}
    ~PlayMessageTable() {
        if (mText != 0) {
            delete[] mText;
        }
        mText = 0;
    }

    enum {
        CATEGORY_COUNT = 20,
        GROUP_NUM = 20,
        CATEGORY_ALL = 21  // the index runs through the first 20 categories
    };

    void Parse(const char* data, unsigned int size);  // 0x80506D98, name descriptive: reads the file

    PlayMessage* Get(int category, int index);  // 0x804C54FC
    int GetCount(int category) const {
        if (category < 0 || CATEGORY_ALL < category) {
            return 0;
        }
        if (category < CATEGORY_ALL) {
            return mMessages[category].size();
        }
        int count = 0;
        for (int i = 0; i < CATEGORY_COUNT; i++) {
            count += mMessages[i].size();
        }
        return count;
    }

private:
    atn::SimpleVector<PlayMessage> mMessages[CATEGORY_ALL];  // +0x00
    wchar_t* mText;                                // +0xFC, freed with delete[] (0x804D23A8)
};

inline PlayMessage* PlayMessageTable::Get(int category, int index) {
    if (category < 0 || CATEGORY_ALL < category) {
        return 0;
    }
    if (category < CATEGORY_ALL) {
        if (index < 0 || (int)mMessages[category].size() <= index) {
            return 0;
        }
        return &mMessages[category][index];
    }
    if (index < 0) {
        return 0;
    }
    int i;
    for (i = 0; i < CATEGORY_COUNT && mMessages[i].size() <= index; i++) {
        index -= mMessages[i].size();
    }
    if (i < CATEGORY_COUNT) {
        return Get(i, index);
    }
    return 0;
}

// Titles of the players and points for a match, the blocks "title" and "point" of setting.csv. sizeof 0x8C.
class SettingTable {
public:
    SettingTable() { memset(this, 0, sizeof(*this)); }   // inlined in MP::Manager2::Manager2

    // sizeof 0x14.
    struct Rank {
        int mNo;     // +0x00, number for MP::Text (0x804FA890)
        int mPoint;  // +0x04, points at which the next rank comes, column 「称号UPまで(累計)」
        int mRange;  // +0x08, points that the next rank takes, 0 for the last
        int mItemId;  // +0x0C, column 「もらえるアイテム」 of setting.csv
        int mItemNum;  // +0x10, column 「もらえる個数」 of setting.csv
    };

    void Parse(const char* data, unsigned int size);  // 0x80507314, name descriptive: reads the file
    const Rank* FindRankByPoint(int point) const;     // 0x805075C8, name descriptive: rank with so many points
    // 0x80507614, name descriptive: last rank that is complete, 0 for none
    const Rank* FindReachedRank(int point) const;
    int IsRankChanged(int before, int after) const;   // 0x80507658, name descriptive: 1 if the rank changes
    int GetPoint(int mode, int stage, int placeKind) const;  // 0x805076FC, name descriptive
    int LimitPoint(int point) const;  // 0x80507768, name descriptive: limits it to 0..99999

    const Rank& GetRank(int index) const { return mRanks[index]; }  // the name is descriptive

private:
    atn::SimpleArray<Rank> mRanks;  // +0x00
    int mPoints[11][3];             // +0x08, a row for versus, 4 unused ones and 6 for the raids; won, good, lost
};

}  // namespace MP

#endif  // MP_TABLE_H
