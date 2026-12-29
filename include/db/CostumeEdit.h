#pragma once
#ifndef DB_COSTUMEEDIT_H
#define DB_COSTUMEEDIT_H

#include <string.h>

#include "atn/static_string.h"
#include "db/CostumeEditInfo.h"

namespace db {

// Part for the menu, sizeof 0x54. Loader 0x8020D688. The name is descriptive.
struct OptionName {
    int mNo;                                  // +0x00, column 3
    unsigned int mNameCrcs[3];                // +0x04, checksums of columns 4 to 6 for GetOptionIndex, 0: none
    atn::static_string<32, wchar_t> mName;    // +0x10, from option_parts_name_xx.u16
    int mFree;                                // +0x50, 1 if column 8 begins with "FREE"; the others are not in the menu
                                              // (0x801D6B50)
};

// Parts of one place of the body, sizeof 0x544. Constructor 0x8020DA08, destructor 0x8020DAB4. The name is descriptive.
struct OptionList {
    OptionList() {
        memset(mOptions, 0, sizeof(mOptions));
        mNum = 0;
    }

    OptionName mOptions[16];  // +0x000
    unsigned int mNum;        // +0x540
};

}  // namespace db

// Colours of the parts from eight palette numbers, one per category.
// 0x8020C4C8, name descriptive
void SetPartColors(const CostumeEditParamEx* colors, const db::CostumeEditInfo& info, CostumeEditParam* param);
// 0x8020C5D4, name descriptive: reads the text file
void ParseCostumeEditInfo(db::CostumeEditInfo& info, const char* data, unsigned int size);
// Replaces the textures of the model by coloured ones; without param the colours of the file are used.
// 0x8020CC64, name descriptive
void ApplyCostumeColors(atn::ModelBase* model, const db::CostumeEditInfo& info, const CostumeEditParam* param);
// 0x8020D608, name descriptive: index of a part or -1
int GetOptionIndex(const db::CostumeEditInfo* info, unsigned int nameCrc);
void LoadOptionParts();  // 0x8020D688, name descriptive: reads database/cosedit/option/option_parts.csv and its names
db::OptionList* GetOptionList(int type, int place);  // 0x8020DB18, name descriptive
void LoadOptionLevel();  // 0x8020DB58, name descriptive: reads database/cosedit/option/pc_set_%c_level.csv
// 0x8020DE0C, name descriptive: shows the parts of the level in the name
void ShowLevelOptions(db::CostumeEditInfo& info, const char* name);

#endif  // DB_COSTUMEEDIT_H
