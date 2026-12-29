#pragma once
#ifndef DB_COLLIATTRTABLE_H
#define DB_COLLIATTRTABLE_H

// Ids of the surfaces that the code itself uses (atn::ColliAttribute::mId, column 「識別ID」 of colli_attr_table.csv).
// The names translate its column 「内容」.
enum {
    COLLI_ATTR_WATER = 20,           // 「水」
    COLLI_ATTR_MUDDY_WATER = 21,     // 「泥水」
    COLLI_ATTR_UNDERWATER = 26,      // 「水の中」
    COLLI_ATTR_WATER_SURFACE = 27,   // 「水面」
    COLLI_ATTR_WATER_KNEE = 28,      // 「水：ひざまで」
    COLLI_ATTR_WATER_WAIST = 29,     // 「水：腰まで」
    COLLI_ATTR_HEALING_SPRING = 31   // 「回復の泉」
};

// Record of colli_attr_table.csv, sizeof 0x80. Parser 0x8020AFF4. The name is descriptive.
struct ColliAttrTable {
    enum { SE_NUM = 3, EFF_NUM = 1, NUM = 33 };

    char mSeNames[SE_NUM][0x20];    // +0x00, for the types of sSeTypes
    char mEffNames[EFF_NUM][0x20];  // +0x60, for the types of GetEffTypeIndex
};

void LoadColliAttrTable();                   // 0x8020AFF4, name descriptive: reads /boot/colli_attr_table.csv
const ColliAttrTable* GetColliAttrTable(int id);  // 0x8020B1E0, name descriptive: 0 if there is none
int GetSeTypeIndex(const char* seType);      // 0x8020B208, name descriptive: index of ColliAttrTable::mSeNames
int GetEffTypeIndex(const char* effType);    // 0x8020B27C, name descriptive: always 0

#endif  // DB_COLLIATTRTABLE_H
