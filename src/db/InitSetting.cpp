#include "db/InitSetting.h"

#include <stdlib.h>
#include <string.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Loader.h"
#include "atn/StringUtil.h"
#include "db/EquipNames.h"

// Reads the start equipment and the drop rates. The file name is descriptive.

static const char* const sWeaponKinds[] = {"ws", "wg", "wm"};
static const char* const sFileName = "/boot/init_setting.csv";

static db::InitSetting* sSetting;

void LoadInitSetting() {
    atn::Csv csv;
    if (sSetting != 0) {
        return;
    }
    int size;
    char* data = atn::Loader::Order()->ReadFile(sFileName, &size, 0x20);
    csv.SetData(data, size);
    sSetting = new (MEMORY_TAG_12, "", "", 0) db::InitSetting;

    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] == ';' || cell[0] == '#' || strcmp(cell, "begin") != 0) {
            continue;
        }
        cell = csv.GetNextCell();
        if (strcmp(cell, "Item") == 0) {
            int num = 0;
            while (csv.NextLine()) {
                cell = csv.GetNextCell();
                if (cell[0] == ';' || cell[0] == '#') {
                    continue;
                }
                if (strcmp(cell, "end") == 0) {
                    break;
                }
                int id = atoi(csv.GetCurrentCell());
                int count = atoi(csv.GetNextCell());
                if (id > 0 && count > 0) {
                    sSetting->mItems[num].mId = id;
                    sSetting->mItems[num].mNum = count;
                    num++;
                    if (num >= 32) {
                        break;
                    }
                }
            }
        } else if (strcmp(cell, "DropItem") == 0) {
            while (csv.NextLine()) {
                cell = csv.GetNextCell();
                if (cell[0] == ';' || cell[0] == '#') {
                    continue;
                }
                if (strcmp(cell, "end") == 0) {
                    break;
                }
                int kind = atoi(csv.GetCurrentCell());
                int rate = atoi(csv.GetNextCell());
                if (0 <= kind && kind < 10 && rate >= 0) {
                    sSetting->mDrop.mKindRates[kind] = rate;
                }
            }
        } else if (strcmp(cell, "DropItemRare") == 0) {
            int line = 0;
            while (csv.NextLine()) {
                cell = csv.GetNextCell();
                if (cell[0] == ';' || cell[0] == '#') {
                    continue;
                }
                if (strcmp(cell, "end") == 0) {
                    break;
                }
                if (line == 0) {
                    sSetting->mDrop.mWeaponRate = atn::atof(csv.GetCurrentCell());
                } else if (line == 1) {
                    sSetting->mDrop.mItemRate = atn::atof(csv.GetCurrentCell());
                } else if (line == 2) {
                    sSetting->mDrop.mGrowthItemRate = atn::atof(csv.GetCurrentCell());
                }
                line++;
            }
        } else if (strcmp(cell, "Protector") == 0) {
            int num = 0;
            while (csv.NextLine()) {
                cell = csv.GetNextCell();
                if (cell[0] == ';' || cell[0] == '#' || cell[0] == 0) {
                    continue;
                }
                if (strcmp(cell, "end") == 0) {
                    break;
                }
                int kind = -1;
                for (int i = 0; i < 5; i++) {
                    if (strncmp(cell, sArmorKinds[i], 2) == 0) {
                        kind = i;
                        break;
                    }
                }
                sSetting->mProtectors[num].mKind = kind;
                sSetting->mProtectors[num].mNo = atoi(cell + 2);
                sSetting->mProtectors[num].mNum = atoi(csv.GetNextCell());
                num++;
                if (num >= 32) {
                    break;
                }
            }
        } else if (strcmp(cell, "Weapon") == 0) {
            int num = 0;
            while (csv.NextLine()) {
                cell = csv.GetNextCell();
                if (cell[0] == ';' || cell[0] == '#' || cell[0] == 0) {
                    continue;
                }
                if (strcmp(cell, "end") == 0) {
                    break;
                }
                int kind = -1;
                for (int i = 0; i < 3; i++) {
                    if (strncmp(cell, sWeaponKinds[i], 2) == 0) {
                        kind = i;
                        break;
                    }
                }
                sSetting->mWeapons[num].mKind = kind;
                sSetting->mWeapons[num].mNo = atoi(cell + 2);
                sSetting->mWeapons[num].mNum = atoi(csv.GetNextCell());
                num++;
                if (num >= 32) {
                    break;
                }
            }
        }
    }
    atn::Loader::Order()->FreeFile(data);
}

const db::InitSetting* GetInitSetting() { return sSetting; }
