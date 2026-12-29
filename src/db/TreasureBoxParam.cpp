#include "db/TreasureBoxParam.h"

#include <stdlib.h>
#include <string.h>

#include "MemoryTag.h"
#include "Random.h"
#include "MP/Manager2.h"
#include "atn/Csv.h"
#include "atn/Loader.h"
#include "atn/StringUtil.h"
#include "db/EquipParam.h"
#include "db/Item.h"

// Reads /boot/treasure_box_table.csv (0x8021E0B0). The file name is descriptive.
static const char* const sFileName = "/boot/treasure_box_table.csv";

enum { NUM_TREASURE_ITEMS = 16 };

static db::TreasureBoxParam* sTreasureBoxParams;
static db::TBItemTable* sTBItems;
static int sTreasureBoxParamNum;
static int sTBItemNum;

void LoadTreasureBoxParam() {
    atn::Csv csv;
    if (sTreasureBoxParams != 0) {
        return;
    }
    int size;
    char* data = atn::Loader::sInstance->ReadFile(sFileName, &size, 0x20);
    sTreasureBoxParamNum = 0;
    sTBItemNum = 0;
    csv.SetData(data, size);
    csv.NextLine();
    csv.NextLine();
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && cell[0] != '#' && strcmp(cell, "begin") == 0) {
            sTreasureBoxParamNum++;
            int count = 0;
            while (csv.NextLine()) {
                cell = csv.GetNextCell();
                if (cell[0] == ';' || cell[0] == '#') {
                    continue;
                }
                if (strcmp(cell, "end") == 0) {
                    break;
                }
                sTBItemNum++;
                count++;
                if (count >= NUM_TREASURE_ITEMS) {
                    break;
                }
            }
        }
    } while (csv.NextLine());

    sTreasureBoxParams = new (MEMORY_TAG_3, "", "", 0) db::TreasureBoxParam[sTreasureBoxParamNum];
    sTBItems = new (MEMORY_TAG_3, "", "", 0) db::TBItemTable[sTBItemNum];

    csv.SetData(data, size);
    csv.NextLine();
    csv.NextLine();
    int paramIndex = 0;
    int itemIndex = 0;
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && cell[0] != '#' && strcmp(cell, "begin") == 0) {
            db::TreasureBoxParam& boxParam = sTreasureBoxParams[paramIndex];
            boxParam.mId = atoi(csv.GetNextCell());
            csv.GetNextCell();
            boxParam.mItems = &sTBItems[itemIndex];
            boxParam.mItemNum = 0;
            int count = 0;
            while (csv.NextLine()) {
                cell = csv.GetNextCell();
                if (cell[0] == ';' || cell[0] == '#') {
                    continue;
                }
                if (strcmp(cell, "end") == 0) {
                    break;
                }
                db::TBItemTable& entry = sTBItems[itemIndex];
                boxParam.mItemNum++;
                entry.mRate = atn::atof(cell);
                csv.GetNextCell();
                entry.mItem.mItemId = atoi(csv.GetNextCell());
                entry.mItem.mNum = atoi(csv.GetNextCell());
                itemIndex++;
                count++;
                if (count >= NUM_TREASURE_ITEMS) {
                    break;
                }
            }
            paramIndex++;
        }
    } while (csv.NextLine());
    atn::Loader::sInstance->FreeFile(data);
}

namespace db {

const TreasureBoxParam* GetTreasureBoxParam(int id) {
    for (int i = 0; i < sTreasureBoxParamNum; i++) {
        if (id == sTreasureBoxParams[i].mId) {
            return &sTreasureBoxParams[i];
        }
    }
    return 0;
}

}  // namespace db

int CalcTreasureBoxPatternIndex(int id, unsigned int flags) {
    const db::TreasureBoxParam* boxParam = db::GetTreasureBoxParam(id);
    if (boxParam != 0) {
        return boxParam->CalcPatternIndex(flags);
    }
    return -1;
}

int GetTreasureBoxItem(int* itemId, int* num, int id, unsigned int flags) {
    const db::TreasureBoxParam* boxParam = db::GetTreasureBoxParam(id);
    if (boxParam != 0) {
        int index = boxParam->CalcPatternIndex(flags);
        if (index >= 0) {
            const db::TBItem& item = boxParam->mItems[index].mItem;
            *itemId = item.mItemId;
            *num = item.mNum;
            return 1;
        }
    }
    return 0;
}

// The next three are inlined in CalcPatternIndex, their names are descriptive.
static bool IsMaterial(int id) {
    // Inferred: a list like the one in IsMoney. The object code has three ranges in this order; with ranges written
    // here the loops of CalcPatternIndex come out differently.
    if (id == ITEM_MONEY || id == ITEM_RANDOM_WEAPON_EXPENSIVE || id == ITEM_RANDOM_ARMOR_EXPENSIVE ||
        id == ITEM_RANDOM_WEAPON_PLUS || id == ITEM_MONEY_2 || id == ITEM_RANDOM_WEAPON_RARE ||
        id == ITEM_RANDOM_WEAPON || id == ITEM_RANDOM_ARMOR) {
        return false;
    }
    if (db::IsWeaponItemId(id) || db::IsArmorItemId(id)) {
        return false;
    }
    return true;
}

static bool IsMoney(int id) {
    if (id == ITEM_MONEY || id == ITEM_MONEY_2) {
        return true;
    }
    return false;
}

static bool IsItemKind(int id, int kind) {
    const db::Item* item = id > 0 ? db::GetItem(id) : 0;
    if (item != 0 && item->mMenuCategory == kind) {
        return true;
    }
    return false;
}

// Factor for the rate of an item, by the flags. Inlined in CalcPatternIndex, the name is descriptive. Inferred: the
// factor is stored in the caller's variable.
static inline void GetRate(const db::TBItem& item, unsigned int flags, float& rate) {
    rate = 1.0f;
    if ((flags & db::TreasureBoxParam::FLAG_MORE_MATERIAL) == db::TreasureBoxParam::FLAG_MORE_MATERIAL &&
        IsMaterial(item.mItemId)) {
        rate *= 1.5f;
    }
    if ((flags & db::TreasureBoxParam::FLAG_MORE_MONEY) == db::TreasureBoxParam::FLAG_MORE_MONEY &&
        IsMoney(item.mItemId)) {
        rate *= 2.0f;
    }
    if ((flags & db::TreasureBoxParam::FLAG_NO_MONEY) == db::TreasureBoxParam::FLAG_NO_MONEY && IsMoney(item.mItemId)) {
        rate = 0.0f;
    }
    if ((flags & db::TreasureBoxParam::FLAG_NO_PRECIOUS) == db::TreasureBoxParam::FLAG_NO_PRECIOUS &&
        IsItemKind(item.mItemId, db::Item::CATEGORY_PRECIOUS)) {
        rate = 0.0f;
    }
    if ((flags & db::TreasureBoxParam::FLAG_NO_WEAPON) == db::TreasureBoxParam::FLAG_NO_WEAPON &&
        db::IsWeaponItemId(item.mItemId)) {
        rate = 0.0f;
    }
    if ((flags & db::TreasureBoxParam::FLAG_NO_GROWTH) == db::TreasureBoxParam::FLAG_NO_GROWTH &&
        IsItemKind(item.mItemId, db::Item::CATEGORY_GROWTH)) {
        rate = 0.0f;
    }
    if (MP::Manager2::instance_ != 0 && MP::Manager2::instance_->GetMode() == MP::GAME_MODE_RAID &&
        item.mItemId >= ITEM_POINT_1 && item.mItemId <= ITEM_POINT_10) {
        rate = 0.0f;
    }
}

int db::TreasureBoxParam::CalcPatternIndex(unsigned int flags) const {
    int result = -1;
    float total = 0.0f;
    for (unsigned int i = 0; i < mItemNum; i++) {
        const db::TBItemTable& entry = GetItem(i);
        float rate;
        GetRate(entry.mItem, flags, rate);
        total += entry.mRate * rate;
    }
    if (total > 0.0f) {
        if ((flags & db::TreasureBoxParam::FLAG_ALWAYS) != db::TreasureBoxParam::FLAG_ALWAYS && total < 100.0f) {
            total = 100.0f;
        }
        float value = (int)(100.0f * (total * RANDOM_RATE())) / 100.0f;
        for (unsigned int i = 0; i < mItemNum; i++) {
            const db::TBItemTable& entry = GetItem(i);
            float rate;
            GetRate(entry.mItem, flags, rate);
            value -= entry.mRate * rate;
            if (value < 0.01f) {
                result = i;
                break;
            }
        }
    }
    return result;
}
