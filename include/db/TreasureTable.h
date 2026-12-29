#pragma once
#ifndef DB_TREASURETABLE_H
#define DB_TREASURETABLE_H

namespace db {

// One treasure box of /boot/treasure_list.csv (parser 0x8021EB04). The name of the class is in
// LastWorld_tools.rso, the member names are descriptive.
struct TreasureTable {
    int mId;             // +0x00, number that GetTreasureTable looks for
    int mGimmickNo;      // +0x04, column 「モデルNo (gm021_XXX)」, added to 21000 (0x803A9FE4, 0x803CA604)
    int mTreasureBoxId;  // +0x08, column 「宝箱アイテムID」, number for GetTreasureBoxParam (0x8040E854)
    int mFlagNo;         // +0x0C, column 「管理Gフラグ」, global flag that is set when the box has been opened (0x803AA4E8)
};

// Record with the number, or 0. Named in LastWorld_tools.rso.
const TreasureTable* GetTreasureTable(int id);  // 0x8021ECD0

}  // namespace db

void LoadTreasureTable();  // 0x8021EB04, name descriptive: reads /boot/treasure_list.csv

#endif  // DB_TREASURETABLE_H
