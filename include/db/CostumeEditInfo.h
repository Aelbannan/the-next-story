#pragma once
#ifndef DB_COSTUMEEDITINFO_H
#define DB_COSTUMEEDITINFO_H

#include "CostumeEditParam.h"
#include "Inventory.h"
#include "atn/Color.h"
#include "atn/ModelBase.h"
#include "atn/static_string.h"

namespace db {

// Part of a model that can be switched off, sizeof 0x44. The names of this type and of CostumeEditInfo with its
// two types are in LastWorld_tools.rso; the names of the members are descriptive.
struct OptionInfo {
    atn::static_string<32, char> mName;  // +0x00, column 2, its checksum is in option_parts.csv
    atn::static_string<32, char> mParts;  // +0x20, column 3, name of the part in the model
    int mVisible;                         // +0x40, column 4; set from pc_set_%c_level.csv by ShowLevelOptions
};

// Content of a file in /database/cosedit, sizeof 0x10E0 (0x80564344). Read by ParseCostumeEditInfo.
struct CostumeEditInfo {
    // Line "color" of the file, sizeof 0x54.
    struct ColorInfo {
        atn::static_string<32, char> mTexture;  // +0x00
        atn::static_string<32, char> mMask;     // +0x20
        atn::Color mColor;                      // +0x40
        signed char mChannel;                   // +0x50, 0 "R", 1 "G", 2 all others
        signed char mCategory;                  // +0x51, index of one of eight letters, or -1
        signed char mCategory2;                 // +0x52, column 「UIカテゴリ2」, 0, 1 or 2; never read
        bool mEnabled;                          // +0x53
    };

    // Material that some of the parts hide, sizeof 0x64.
    struct HideInfo {
        atn::static_string<32, char> mMaterial;  // +0x00
        int mOptionNo[16];                       // +0x20, index in mOptions
        int mOptionNum;                          // +0x60
    };

    // Inlined in Protector::HideArmorMaterials and HideOwnerParts, where the loops read the number again each time.
    // The names are descriptive.
    int GetHideOptionNum(int i) const { return mHides[i].mOptionNum; }
    int GetHideOptionNo(int i, int no) const { return mHides[i].mOptionNo[no]; }
    int GetBodyHideOptionNum(int i) const { return mBodyHides[i].mOptionNum; }
    int GetBodyHideOptionNo(int i, int no) const { return mBodyHides[i].mOptionNo[no]; }

    OptionInfo mOptions[16];  // +0x0000
    ColorInfo mColors[24];    // +0x0440
    HideInfo mHides[8];       // +0x0C20, materials of the armor
    HideInfo mBodyHides[4];   // +0x0F40, materials of the character
    int mOptionNum;           // +0x10D0
    int mColorNum;            // +0x10D4
    int mHideNum;             // +0x10D8
    int mBodyHideNum;         // +0x10DC
};

}  // namespace db

#endif  // DB_COSTUMEEDITINFO_H
