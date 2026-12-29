#pragma once
#ifndef DB_MEMBERTABLE_H
#define DB_MEMBERTABLE_H

#include <string.h>

namespace db {

enum { NUM_MEMBERS = 7 };

// Members of the party from a chapter on, sizeof 0x14. Constructor 0x80217D64. The name is in LastWorld_tools.rso.
struct MemberTable {
    MemberTable() { memset(this, 0, sizeof(*this)); }

    int mChapter;                             // +0x00
    unsigned char mMembers[NUM_MEMBERS];      // +0x04, by player type, /boot/member_list.csv
    unsigned char mMemberNum;                 // +0x0B
    unsigned char mCampMembers[NUM_MEMBERS];  // +0x0C, by player type, /boot/member_camp_list.csv
    unsigned char mCampMemberNum;             // +0x13
};

}  // namespace db

void LoadMemberTable();  // 0x802179FC, name descriptive: reads the two files

namespace db {
MemberTable* GetMember(int chapter);  // 0x80217D9C
}  // namespace db

#endif  // DB_MEMBERTABLE_H
