#include "db/BattleEffSe.h"

#include <stdlib.h>
#include <string.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Loader.h"

// Reads /boot/battle_eff_se_table.csv (0x802078C4). The file name is descriptive.
static const char* const sFileName = "/boot/battle_eff_se_table.csv";

static db::BattleEffSe* sBattleEffSes;
static int sBattleEffSeNum;

void LoadBattleEffSe() {
    int size = 0;
    char* data = atn::Loader::sInstance->ReadFile(sFileName, &size, 0x20);
    atn::Csv csv(data, size);
    int num = 0;
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] != '\0' && cell[0] != ';') {
            num++;
        }
    }
    sBattleEffSes = new (MEMORY_TAG_1, "", "", 0) db::BattleEffSe[num];
    sBattleEffSeNum = num;

    csv.SetData(data, size);
    int index = 0;
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] != '\0' && cell[0] != ';') {
            db::BattleEffSe& record = sBattleEffSes[index];
            record.mId = atoi(cell);
            strncpy(record.mApplyEfp, csv.GetNextCell(), sizeof(record.mApplyEfp));
            strncpy(record.mLoopEfp, csv.GetNextCell(), sizeof(record.mLoopEfp));
            strncpy(record.mBulletEff, csv.GetNextCell(), sizeof(record.mBulletEff));
            strncpy(record.mExplodeEfp, csv.GetNextCell(), sizeof(record.mExplodeEfp));
            strncpy(record.mApplySe, csv.GetNextCell(), sizeof(record.mApplySe));
            strncpy(record.mLoopSe, csv.GetNextCell(), sizeof(record.mLoopSe));
            strncpy(record.mBulletSe, csv.GetNextCell(), sizeof(record.mBulletSe));
            strncpy(record.mApplyCamera, csv.GetNextCell(), sizeof(record.mApplyCamera));
            strncpy(record.mHitCamera, csv.GetNextCell(), sizeof(record.mHitCamera));
            record.mUsedInTown = atoi(csv.GetNextCell());
            memset(record.mMapNos, 0, sizeof(record.mMapNos));
            cell = csv.GetNextCell();
            atn::CsvPipe pipe(cell, strlen(cell));
            for (int i = 0; i < 4; i++) {
                record.mMapNos[i] = atoi(pipe.GetNextCell());
            }
            index++;
        }
    }
    atn::Loader::sInstance->FreeFile(data);
}

int GetBattleEffSeNum() { return sBattleEffSeNum; }

const db::BattleEffSe* GetBattleEffSeByIndex(int index) {
    if (index < 0 || index >= sBattleEffSeNum) {
        return 0;
    }
    return &sBattleEffSes[index];
}

int IsEffSeOfMap(const db::BattleEffSe* record, int number) {
    int result = 1;
    for (int i = 0; i < 4; i++) {
        if (number == record->mMapNos[i]) {
            result = 1;
            break;
        }
        if (record->mMapNos[i] != 0) {
            result = 0;
        }
    }
    return result;
}
