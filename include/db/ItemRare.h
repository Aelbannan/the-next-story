#pragma once
#ifndef DB_ITEMRARE_H
#define DB_ITEMRARE_H

#include "atn/SimpleVector.h"

namespace db {

struct Item;

// Record of /boot/item_rare.csv, sizeof 0x18: the items that are rare on a map. Constructor 0x802137DC, destructor
// 0x80213A98. The names are descriptive.
struct ItemRare {
    // Constructor 0x80213A7C.
    struct Entry {
        Entry() : mType(3), mKind(0), mNo(0), mLastNo(0) {}

        int mType;    // +0x00, 0: item, 1: weapon, 2: armor
        int mKind;    // +0x04, ArmsParam::mCategory or EquipParam::mCategory; 0 for items
        int mNo;      // +0x08, or the first one of a range
        int mLastNo;  // +0x0C, 0 without a range
    };

    ItemRare() : mMapType(-1), mMapNo(-1), mSubNo(-1), mEntries(2) {}

    // Inlined in IsRareItemById and db::IsRareItem.
    int Contains(int type, int no, int kind) const {
        for (unsigned int i = 0; i < mEntries.size(); i++) {
            const Entry& entry = mEntries[i];
            if (entry.mType == type && entry.mKind == kind) {
                if (entry.mLastNo > 0) {
                    return entry.mNo <= no && no <= entry.mLastNo;
                }
                return entry.mNo == no;
            }
        }
        return 0;
    }

    int mMapType;                       // +0x00
    int mMapNo;                         // +0x04
    int mSubNo;                         // +0x08
    atn::SimpleVector<Entry> mEntries;  // +0x0C
};

// 0x80213E60. The name comes from LastWorld_tools.rso.
int IsRareItem(const Item* item, int mapType, int mapNo, int subNo);

}  // namespace db

// Splits a name like "ws001"; 0 without a name.
int ParseItemName(const char* name, int& type, int& kind, int& no);  // 0x80212F68, name descriptive
void LoadItemRare();                                                 // 0x802130BC, name descriptive: reads the file
const db::ItemRare* GetItemRare(int mapType, int mapNo, int subNo);  // 0x80213B08, name descriptive: 0 if there is none
// 0x80213B78, name descriptive: the same as db::IsRareItem for an item id
int IsRareItemById(int id, int mapType, int mapNo, int subNo);

#endif  // DB_ITEMRARE_H
