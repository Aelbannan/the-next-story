#include "db/ColliAttrTable.h"

#include <string.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Loader.h"
#include "atn/StringUtil.h"

// Reads /boot/colli_attr_table.csv (0x8020AFF4). The file name is descriptive.
static const char sSeTypes[ColliAttrTable::SE_NUM][0x20] = {"ATR_HUMAN_SE", "ATR_CREATURE_SE", "ATR_MACHINE_SE"};
static const char sEffTypes[1][0x20] = {"ATR_EFF"};

static const char* const sFileName = "/boot/colli_attr_table.csv";

static ColliAttrTable* sColliAttrs;

void LoadColliAttrTable() {
    int size = 0;
    char* data;
    atn::Csv csv;
    if (sColliAttrs != 0) {
        return;
    }
    sColliAttrs = new (MEMORY_TAG_1, "", "", 0) ColliAttrTable[ColliAttrTable::NUM];
    for (int i = 0; i < ColliAttrTable::NUM; i++) {
        ColliAttrTable& table = sColliAttrs[i];
        for (int j = 0; j < ColliAttrTable::SE_NUM; j++) {
            memset(table.mSeNames[j], 0, sizeof(table.mSeNames[j]));
        }
        memset(table.mSeNames, 0, sizeof(table.mEffNames[0]));  // BUG: mEffNames is meant
    }
    data = atn::Loader::sInstance->ReadFile(sFileName, &size, 0x20);
    csv.SetData(data, size);
    while (csv.NextLine()) {
        int id = atn::atoi(csv.GetNextCell());
        csv.GetNextCell();
        if (id < 0 || ColliAttrTable::NUM <= id) {
            continue;
        }
        ColliAttrTable& table = sColliAttrs[id];
        strncpy(table.mEffNames[0], csv.GetNextCell(), sizeof(table.mEffNames[0]));
        strncpy(table.mSeNames[0], csv.GetNextCell(), sizeof(table.mSeNames[0]));
        strncpy(table.mSeNames[1], csv.GetNextCell(), sizeof(table.mSeNames[1]));
        strncpy(table.mSeNames[2], csv.GetNextCell(), sizeof(table.mSeNames[2]));
    }
    atn::Loader::sInstance->FreeFile(data);
}

const ColliAttrTable* GetColliAttrTable(int id) {
    if (id < 0 || ColliAttrTable::NUM <= id) {
        return 0;
    }
    return &sColliAttrs[id];
}

int GetSeTypeIndex(const char* seType) {
    for (int i = 0; i < ColliAttrTable::SE_NUM; i++) {
        if (strcmp(sSeTypes[i], seType) == 0) {
            return i;
        }
    }
    return 0;
}

int GetEffTypeIndex(const char* effType) {
    for (int i = 0; i < 1; i++) {
        if (strcmp(sEffTypes[i], effType) == 0) {
            return i;
        }
    }
    return 0;
}
