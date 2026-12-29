#pragma once
#ifndef DB_LEVELEQUIP_H
#define DB_LEVELEQUIP_H

// Record of /boot/level_equip_table.csv, the equipment for tests by level, sizeof 0x24. The name is descriptive.
struct LevelEquip {
    int mWeaponIds[2];    // +0x00
    int mArmorIds[2][3];  // +0x08
    int mCrossbowId;      // +0x20
};

void LoadLevelEquip();  // 0x8021414C, name descriptive: reads the file

namespace db {
int GetLevelWeaponIdByLevel(int level, int type);           // 0x80214394: 0 if there is none
int GetLevelArmorIdByLevel(int level, int type, int part);  // 0x802143EC: 0 if there is none
int GetLevelCrossbowIdByLevel(int level, int type);         // 0x8021446C: the type is not used
}  // namespace db

#endif  // DB_LEVELEQUIP_H
