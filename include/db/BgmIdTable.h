#pragma once
#ifndef DB_BGMIDTABLE_H
#define DB_BGMIDTABLE_H

// Record of bgm_id_table.csv, sizeof 0x28. Parser 0x80207CC0. The name is descriptive.
struct BgmIdTable {
    int mId;             // +0x00
    char mName[0x20];    // +0x04
    int mKeepsPosition;  // +0x24, not 0: the position is kept when the music stops (GameBgm)
};

void LoadBgmIdTable();               // 0x80207CC0, name descriptive: reads /boot/bgm_id_table.csv
const char* GetBgmName(int id);      // 0x80207EE8, name descriptive: name, "" if there is none
int KeepsBgmPosition(int id);        // 0x80207F34, name descriptive: BgmIdTable::mKeepsPosition, 0 if there is none

#endif  // DB_BGMIDTABLE_H
