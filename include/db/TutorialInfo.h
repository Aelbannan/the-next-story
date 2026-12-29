#pragma once
#ifndef DB_TUTORIALINFO_H
#define DB_TUTORIALINFO_H

#include "atn/static_string.h"

namespace db {

// Record of /boot/tutorial_table_xx.u16, sizeof 0xEC. Constructor 0x8021F040, destructor 0x8021F054. The name comes
// from db::GetTutorialInfo in LastWorld_tools.rso, the names of the members are descriptive.
struct TutorialInfo {
    int mNo;                                    // +0x00
    int mIsPopup;                               // +0x04
    atn::static_string<32, char> mFileName;     // +0x08, file in database/tutorial, or the layout of a popup
    atn::static_string<64, wchar_t> mItemText;  // +0x28
    int mCategory;                              // +0xA8
    atn::static_string<64, char> mComment;      // +0xAC, name of the text in the layout
};

const TutorialInfo* GetTutorialInfo(int no);  // 0x8021F09C, 0 if there is none

}  // namespace db

void LoadTutorialInfo();                         // 0x8021ED08, name descriptive: reads the file
int GetTutorialInfoNum();                        // 0x8021F094, name descriptive: number of records
const db::TutorialInfo* GetTutorialInfoByIndex(int index);  // 0x8021F0D4, name descriptive: 0 if there is none

#endif  // DB_TUTORIALINFO_H
