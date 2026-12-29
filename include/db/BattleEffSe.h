#pragma once
#ifndef DB_BATTLEEFFSE_H
#define DB_BATTLEEFFSE_H

namespace db {

// Record of battle_eff_se_table.csv, sizeof 0x12C. Parser 0x802078C4. The name is descriptive.
struct BattleEffSe {
    int mId;                    // +0x000
    char mApplyEfp[0x20];       // +0x004, column 「発動Efp」, see BattleEffSe::GetApplyEfp
    char mLoopEfp[0x20];        // +0x024, column 「継続Efp」, see BattleEffSe::GetLoopEfp
    char mBulletEff[0x20];      // +0x044, column 「弾Eff」, see BattleEffSe::GetBulletEff
    char mExplodeEfp[0x20];     // +0x064, column 「爆発Efp」, see BattleEffSe::GetExplodeEfp
    char mApplySe[0x20];        // +0x084, column 「発動SE」 of battle_eff_se_table.csv
    char mLoopSe[0x20];         // +0x0A4, column 「継続SE」 of battle_eff_se_table.csv
    char mBulletSe[0x20];       // +0x0C4, column 「弾発射SE」 of battle_eff_se_table.csv
    char mApplyCamera[0x20];    // +0x0E4, column 「発動カメラモーション」 of battle_eff_se_table.csv
    char mHitCamera[0x20];      // +0x104, column 「ヒットカメラモーション」 of battle_eff_se_table.csv
    int mUsedInTown;            // +0x124, column 「街で使う」 of battle_eff_se_table.csv
    unsigned char mMapNos[4];   // +0x128, column 「ダンジョン制限」, "a|b|c|d": the numbers it counts for, all if they are 0
};

}  // namespace db

// 0x802078C4, name descriptive: reads /boot/battle_eff_se_table.csv
void LoadBattleEffSe();
int GetBattleEffSeNum();                                        // 0x80207C00, name descriptive: number of records
const db::BattleEffSe* GetBattleEffSeByIndex(int index);        // 0x80207C08, name descriptive: 0 if there is none
// 0x80207C34, name descriptive: does the record count for the number
int IsEffSeOfMap(const db::BattleEffSe* record, int number);

#endif  // DB_BATTLEEFFSE_H
