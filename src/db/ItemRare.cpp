#include "db/ItemRare.h"
#include "MapTask.h"

#include <stdlib.h>
#include <string.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Loader.h"
#include "db/EquipParam.h"
#include "db/Item.h"
#include "db/MapTable.h"

// Reads the list of the rare items. The file name is descriptive.

static const char* const sFileName = "/boot/item_rare.csv";

static db::ItemRare* sTable;
static int sTableNum;

int ParseItemName(const char* name, int& type, int& kind, int& no) {
    if (name == 0) {
        return 0;
    }
    if (strlen(name) >= 3 && (strncmp(name, "ws", 2) == 0 || strncmp(name, "wg", 2) == 0)) {
        type = 1;
        kind = name[1] != 's';
        no = atoi(name + 2);
    } else if (strlen(name) >= 3 && (strncmp(name, "qu", 2) == 0 || strncmp(name, "ql", 2) == 0)) {
        type = 2;
        kind = name[1] != 'u';
        no = atoi(name + 2);
    } else {
        type = 0;
        kind = 0;
        no = atoi(name);
    }
    return 1;
}

void LoadItemRare() {
    atn::Csv csv;
    int size;
    char* data = atn::Loader::Order()->ReadFile(sFileName, &size, 0x20);
    int num = 0;
    csv.SetData(data, size);
    while (csv.NextLine()) {
        if (csv.GetNextCell()[0] == 0) {
            num++;
        }
    }
    sTable = new (MEMORY_TAG_1, "", "", 0) db::ItemRare[num];
    sTableNum = num;

    csv.SetData(data, size);
    int index = 0;
    while (csv.NextLine()) {
        if (csv.GetNextCell()[0] == 0) {
            const char* mapName = csv.GetNextCell();
            db::ItemRare* rare = &sTable[index];
            db::GetMapIdFromName(mapName, rare->mMapType, rare->mMapNo, rare->mSubNo);
            csv.GetNextCell();
            while (true) {
                const char* cell = csv.GetNextCell();
                if (cell[0] == 0) {
                    break;
                }
                db::ItemRare::Entry entry;
                if (ParseItemName(cell, entry.mType, entry.mKind, entry.mNo)) {
                    const char* last = strchr(cell, '_');
                    if (last != 0) {
                        int type;
                        int kind;
                        ParseItemName(last + 1, type, kind, entry.mLastNo);
                    }
                    rare->mEntries.push_back(entry);
                }
            }
            index++;
        }
    }
    atn::Loader::Order()->FreeFile(data);
}

const db::ItemRare* GetItemRare(int mapType, int mapNo, int subNo) {
    if (mapType != MapTask::MAP_TYPE_DUNGEON) {
        return 0;
    }
    const db::ItemRare* rare = sTable;
    for (int i = 0; i < sTableNum; i++, rare++) {
        if (rare->mMapNo == mapNo) {
            if (rare->mMapNo == db::DUNGEON_ARENA) {
                if (rare->mSubNo == subNo) {
                    return rare;
                }
                if (rare->mSubNo < 10 && rare->mSubNo + 10 == subNo) {
                    return rare;
                }
            } else {
                return rare;
            }
        }
    }
    return 0;
}

int IsRareItemById(int id, int mapType, int mapNo, int subNo) {
    return db::IsRareItem(db::GetItem(id), mapType, mapNo, subNo);
}

int db::IsRareItem(const Item* item, int mapType, int mapNo, int subNo) {
    if (item == 0) {
        return 0;
    }
    if (IsWeaponItemId(item->mId)) {
        const ArmsParam* weapon = GetWeaponByItemId(item->mId);
        const ItemRare* rare = GetItemRare(mapType, mapNo, subNo);
        return weapon->mRare != 0 || (rare != 0 && rare->Contains(1, weapon->GetNumber(), weapon->mCategory));
    }
    if (IsArmorItemId(item->mId)) {
        const EquipParam* armor = GetArmorByItemId(item->mId);
        const ItemRare* rare = GetItemRare(mapType, mapNo, subNo);
        return rare != 0 && rare->Contains(2, armor->GetNumber(), armor->mCategory);
    }
    const ItemRare* rare = GetItemRare(mapType, mapNo, subNo);
    return item->mRare != 0 || (rare != 0 && rare->Contains(0, item->mId, 0));
}
