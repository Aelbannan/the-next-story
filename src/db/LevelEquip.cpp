#include "db/LevelEquip.h"

#include <stdlib.h>
#include <string.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Loader.h"
#include "macros.h"

// Reads the equipment by level. The file name is descriptive.

static const char* const sFileName = "/boot/level_equip_table.csv";

static LevelEquip* sTable;
static int sTableNum;

void LoadLevelEquip() {
    atn::Csv csv;
    if (sTable != 0) {
        return;
    }
    const char* name;
    int size;
    char* data = atn::Loader::sInstance->ReadFile(sFileName, &size, 0x20);
    csv.SetData(data, size);
    while (csv.NextLine()) {
        if (csv.GetNextCell()[0] == '\0') {
            sTableNum++;
        }
    }
    sTable = new (MEMORY_TAG_12, "", "", 0) LevelEquip[sTableNum];

    csv.SetData(data, size);
    int index = 0;
    while (csv.NextLine()) {
        if (csv.GetNextCell()[0] == '\0') {
            LevelEquip* equip = &sTable[index];
            csv.GetNextCell();
            for (int i = 0; i < 2; i++) {
                name = csv.GetNextCell();  // the number follows two letters
                if (strlen(name) > 2) {
                    equip->mWeaponIds[i] = atoi(name + 2);
                } else {
                    equip->mWeaponIds[i] = 0;
                }
                for (int j = 0; j < 3; j++) {
                    equip->mArmorIds[i][j] = atoi(csv.GetNextCell());
                }
                csv.GetNextCell();
                csv.GetNextCell();
                csv.GetNextCell();
                csv.GetNextCell();
                csv.GetNextCell();
            }
            name = csv.GetNextCell();
            if (strlen(name) > 2) {
                equip->mCrossbowId = atoi(name + 2);
            } else {
                equip->mCrossbowId = 0;
            }
            index++;
        }
    }
    atn::Loader::sInstance->FreeFile(data);
}

namespace db {

int GetLevelWeaponIdByLevel(int level, int type) {
    if (type < 0 || 2 <= type) {
        return 0;
    }
    return sTable[MIN(MAX(level, 0), sTableNum - 1)].mWeaponIds[type];
}

int GetLevelArmorIdByLevel(int level, int type, int part) {
    if (type < 0 || 2 <= type) {
        return 0;
    }
    return sTable[MIN(MAX(level, 0), sTableNum - 1)].mArmorIds[type][part % 3];
}

int GetLevelCrossbowIdByLevel(int level, int type) { return sTable[MIN(MAX(level, 0), sTableNum - 1)].mCrossbowId; }

}  // namespace db
