#pragma once
#ifndef DB_RANDOMITEMTABLE_H
#define DB_RANDOMITEMTABLE_H

#include <string.h>

#include "atn/static_string.h"
#include "atn/static_vector.h"

// The names of the types and of the members are descriptive.

// Contents of a treasure box with its probability, sizeof 0x18. Constructor 0x8021D574, destructor 0x8021CF4C.
struct RandomItemEntry {
    RandomItemEntry() : mTreasureId(0), mRate(10) {}

    int mTreasureId;                      // +0x00, column 「宝箱テーブルID」, number for GetTreasureBoxItem
    atn::static_string<16, char> mName;   // +0x04
    int mRate;                            // +0x14
};

// One of five lists: for the first thing that is taken, for the second and so on, columns 「1個目」 to 「5個目」.
// sizeof 0xC4. Constructor 0x8021D520, destructor 0x8021D58C.
typedef atn::static_vector<RandomItemEntry, 8> RandomItemList;

enum { NUM_RANDOM_ITEM_LISTS = 5 };

// Block "Random" of /boot/random_item_table.csv, for gmk::RandomItem, sizeof 0x3E0. Constructor 0x8021D4C4, destructor
// 0x8021D650.
struct RandomItemTable {
    RandomItemTable() : mType(0), mFirstChapter(0), mLastChapter(0) {}

    int mType;                                     // +0x00
    int mFirstChapter;                             // +0x04
    int mLastChapter;                              // +0x08
    RandomItemList mLists[NUM_RANDOM_ITEM_LISTS];  // +0x0C
};

// Block "Wind" of the same file, for gmk::WindyItem, sizeof 0x3DC. Constructor 0x8021D5F8, destructor 0x8021D6B8.
struct WindyItemTable {
    WindyItemTable() : mFirstChapter(0), mLastChapter(0) {}

    int mFirstChapter;                             // +0x00
    int mLastChapter;                              // +0x04
    RandomItemList mLists[NUM_RANDOM_ITEM_LISTS];  // +0x08
};

enum { NUM_MERCHANT_ITEMS = 16 };

// Block of /boot/marchant_item_table.csv, for RandomMerchant, sizeof 0x108. Constructor 0x8021DE50.
struct MerchantItemTable {
    MerchantItemTable() { memset(this, 0, sizeof(*this)); }

    int mFirstChapter;                  // +0x000
    int mLastChapter;                   // +0x004
    int mItemIds[NUM_MERCHANT_ITEMS];   // +0x008
    int mNums[NUM_MERCHANT_ITEMS];      // +0x048
    int mPrices[NUM_MERCHANT_ITEMS];    // +0x088
    float mRates[NUM_MERCHANT_ITEMS];   // +0x0C8
};

void LoadRandomItemTable();  // 0x8021CF8C, name descriptive: reads /boot/random_item_table.csv
void LoadMerchantItemTable();  // 0x8021DBEC, name descriptive: reads /boot/marchant_item_table.csv

const RandomItemTable* GetRandomItemTable(int chapter, int type);  // 0x8021D720, name descriptive: 0 if there is none
const WindyItemTable* GetWindyItemTable(int chapter);       // 0x8021D990, name descriptive: 0 if there is none
const MerchantItemTable* GetMerchantItemTable(int chapter);  // 0x8021DE88, name descriptive: 0 if there is none

// These choose an item by chance and return 0 if there is none. The first two give the number of a treasure box, not
// an item; takenIndex is how many were taken before.
// 0x8021D770, name descriptive: name may be 0
int DrawRandomItem(const RandomItemTable* table, int* treasureId, char* name, int takenIndex);
// 0x8021D9D4, name descriptive
int DrawRandomItem(const WindyItemTable* table, int* treasureId, char* name, int takenIndex);
// 0x8021DECC, name descriptive
int DrawMerchantItem(const MerchantItemTable* table, int* itemId, int* num, int* price);

#endif  // DB_RANDOMITEMTABLE_H
