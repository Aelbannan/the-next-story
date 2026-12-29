#pragma once
#ifndef DB_ARROWSET_H
#define DB_ARROWSET_H

#include "atn/SimpleArray.h"

// Record of arrow_set.csv, sizeof 0xC. Constructor 0x802077F8, destructor 0x80207808. The name is descriptive.
struct ArrowSet {
    int mId;                         // +0x00
    atn::SimpleArray<int> mItemIds;  // +0x04, the numbers from column 3 on
};

void LoadArrowSet();                     // 0x80207310, name descriptive: reads /boot/arrow_set.csv
const ArrowSet* GetArrowSet(int id);     // 0x8020787C, name descriptive: 0 if there is none

#endif  // DB_ARROWSET_H
