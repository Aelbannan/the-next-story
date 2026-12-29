#include "db/Item.h"

#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "GameTask.h"
#include "Inventory.h"
#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/File.h"
#include "atn/MemoryManager.h"
#include "atn/StringUtil.h"
#include "db/EquipParam.h"

// Reads /boot/item_param.csv (0x80210ACC) and its texts (0x80211244).

enum {
    // The last entries of the table are kept free for items made while the game runs (0x80212790).
    NUM_FREE_ITEMS = 0x100,
    // The same for weapons and armor.
    NUM_FREE_WEAPONS = 0x80,
    NUM_FREE_ARMORS = 0x80,
    // An upgrade adds this to the id of an item.
    UPGRADE_ITEM_ID = 1000000
};

static const char* const sItemUseTypes[] = {"menu", "batt", "bowg", "inst", "scri", "trap"};
static const char* const sItemUsers[] = {"all", "elza"};
static const char* const sTextFileName = "/boot/item_param_text_xx.u16";

namespace db {

static Item* sItems;
static int sItemNum;
static char* sItemBuffer;
static wchar_t* sItemText;

}  // namespace db

static wchar_t (*sUpgradeNames)[32];

// The names of the following two functions are descriptive.
static inline int FindItemUseType(const char* name) {
    for (int i = 0; i < 6; i++) {
        if (strcmp(name, sItemUseTypes[i]) == 0) {
            return i;
        }
    }
    return 0;
}

static inline int FindItemUser(const char* name) {
    for (int i = 0; i < 2; i++) {
        if (strcmp(name, sItemUsers[i]) == 0) {
            return i;
        }
    }
    return 0;
}

void LoadItemParam() {
    unsigned int size = 0;
    char* data = atn::FileReadBuffer("/boot/item_param.csv", size, false);
    atn::Csv csv(data, size);
    int version = 0;
    if (strcmp(csv.GetNextCell(), "Version") == 0) {
        version = atoi(csv.GetNextCell());
    }
    csv.NextLine();

    db::sItemNum = 0;
    int bufferSize = 0;
    int textSize = 0;
    while (csv.NextLine()) {
        if (strcmp(csv.GetNextCell(), "") != 0) {
            db::sItemNum++;
        }
    }
    db::sItemNum += NUM_FREE_ITEMS;
    db::sItems = (db::Item*)atn::MemoryManager::Instance()->AllocFromMem2(
        db::sItemNum * sizeof(db::Item), 0x20, MEMORY_TAG_1, "", "", 0, 0);
    db::sItemBuffer = new (MEMORY_TAG_1, "", "", 0) char[bufferSize];  // bufferSize is always 0 here

    csv.SetData(data, size);
    int index = 0;
    csv.NextLine();
    bufferSize = 0;
    textSize = 0;
    while (csv.NextLine()) {
        db::Item& item = db::sItems[index];
        item.mKind = db::SkillBase::KIND_ITEM;
        item.ReadParam(csv, version, db::sItemBuffer, db::sItemText, bufferSize, textSize);
        item.mSuccessRate = 100;
        item.mMenuCategory = atoi(csv.GetNextCell());
        csv.GetNextCell();
        csv.GetNextCell();
        item.mSkillId = atoi(csv.GetNextCell());
        item.mPrice = atoi(csv.GetNextCell());
        // 14 columns that are not used.
        atoi(csv.GetNextCell());
        atoi(csv.GetNextCell());
        atoi(csv.GetNextCell());
        atoi(csv.GetNextCell());
        atoi(csv.GetNextCell());
        atoi(csv.GetNextCell());
        atoi(csv.GetNextCell());
        atoi(csv.GetNextCell());
        atoi(csv.GetNextCell());
        atoi(csv.GetNextCell());
        atoi(csv.GetNextCell());
        atoi(csv.GetNextCell());
        atoi(csv.GetNextCell());
        atoi(csv.GetNextCell());
        item.mUseType = FindItemUseType(csv.GetNextCell());
        item.mUser = FindItemUser(csv.GetNextCell());
        item.mRare = atoi(csv.GetNextCell());
        item.mSetNum = atoi(csv.GetNextCell());
        item.mDropMapFirst = csv.GetNextCell();
        if (item.mDropMapFirst == "0" || item.mDropMapFirst == "-1") {
            item.mDropMapFirst.clear();
        }
        item.mDropMapLast = csv.GetNextCell();
        if (item.mDropMapLast == "0" || item.mDropMapLast == "-1") {
            item.mDropMapLast.clear();
        }
        for (int i = 0; i < 2; i++) {
            item.mSPs[i].mType = atoi(csv.GetNextCell());
            item.mSPs[i].mValue = atoi(csv.GetNextCell());
            item.mSPs[i].mCondition = atoi(csv.GetNextCell());
            item.mSPs[i].mArgument = atoi(csv.GetNextCell());
            item.mSPs[i].mRate = atoi(csv.GetNextCell());
        }
        item.mDoping.mKind = atoi(csv.GetNextCell());
        item.mDoping.mValue = atn::atof(csv.GetNextCell());
        item.mDyeType = csv.GetNextCell();
        item.mUpgradePrice = atoi(csv.GetNextCell());
        for (int i = 0; i < 4; i++) {
            item.mMaterialIds[i] = atoi(csv.GetNextCell());
            item.mMaterialNums[i] = atoi(csv.GetNextCell());
        }
        item.mUpgradeId = atoi(csv.GetNextCell());
        item.mIconNo = atoi(csv.GetNextCell());
        index++;
    }
    for (; index < db::sItemNum; index++) {
        db::Item& item = db::sItems[index];
        item.mKind = db::SkillBase::KIND_ITEM;
        item.mId = -1;
        item.mMenuCategory = 10;
        item.mDropMapFirst.clear();
        item.mDropMapLast.clear();
    }
    atn::FileFreeBuffer(data, false);
    LoadItemParamText();
}

void LoadItemParamText() {
    if (db::sItems == 0) {
        return;
    }
    if (db::sItemText != 0) {
        delete[] db::sItemText;
        db::sItemText = 0;
    }
    unsigned int size = 0;
    char* data = atn::FileReadBuffer(sTextFileName, size, false);
    atn::CsvU csv((wchar_t*)data, size / sizeof(wchar_t));
    csv.NextLine();
    int bufferSize = 0;
    int textSize = 0;
    while (csv.NextLine()) {
        if (wcscmp(csv.GetNextCell(), L"") != 0) {
            db::SkillBase::CountTextSize(csv, bufferSize, textSize);
        }
    }
    db::sItemText = new (MEMORY_TAG_1, "", "", 0) wchar_t[textSize];

    csv.SetData((wchar_t*)data, size / sizeof(wchar_t));
    csv.NextLine();
    bufferSize = 0;
    textSize = 0;
    int index = 0;
    while (csv.NextLine()) {
        const wchar_t* cell = csv.GetNextCell();
        if (*cell != 0 && *cell != L'#') {
            db::sItems[index].ReadText(csv, 0, db::sItemBuffer, db::sItemText, bufferSize, textSize);
            index++;
        }
    }
    atn::FileFreeBuffer(data, false);
}

namespace db {

Item* GetItem(int id) {
    int index = GetItemIndex(id);
    if (index >= 0) {
        return &sItems[index];
    }
    return 0;
}

int GetItemNum() { return sItemNum; }

Item* GetItemByIndex(int index) {
    if (index < 0 || sItemNum <= index) {
        return 0;
    }
    return &sItems[index];
}

}  // namespace db

int GetItemIndex(int id) {
    for (int i = 0; i < db::sItemNum; i++) {
        if (id == db::sItems[i].mId) {
            return i;
        }
    }
    return -1;
}

namespace db {

Item::Item()
    : mMenuCategory(1), mIconNo(0), mUseType(USE_TYPE_MENU), mUser(0), mRare(0), mSetNum(1), mSkillId(0), mPrice(0) {
    mUpgradePrice = 0;
    mUpgradeId = 0;
    mKind = KIND_ITEM;
    mType = TYPE_RECOVER;
    mEffect.mTargetType = SkillBase::Effect::TARGET_OWNER;
    memset(mMaterialIds, 0, sizeof(mMaterialIds));
    memset(mMaterialNums, 0, sizeof(mMaterialNums));
}

}  // namespace db

int CanSell(const db::Item* item) {
    if (item->mMenuCategory == db::Item::CATEGORY_PRECIOUS || item->mMenuCategory == db::Item::CATEGORY_COLOR) {
        return 0;
    }
    if (item->mId == ITEM_ARROW) {
        return 0;
    }
    if (db::IsWeaponItemId(item->mId)) {
        if ((db::GetWeaponByItemId(item->mId)->mFlags & ArmsParam::FLAG_NO_SELL) == ArmsParam::FLAG_NO_SELL) {
            return 0;
        }
        if (item->mId == ITEM_DULL_SWORD_TRUE &&
            GameTask::instance_ != 0 &&
            GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH) == 0) {
            return 0;
        }
    }
    if (db::IsArmorItemId(item->mId)) {
        int type = db::GetArmorByItemId(item->mId)->mType;
        if (type >= 8 && type <= 10) {
            return 0;
        }
    }
    return 1;
}

int IsUnlimitedItem(const db::Item* item) {
    if (item->mMenuCategory == db::Item::CATEGORY_PRECIOUS) {
        return 1;
    }
    return item->mId == ITEM_ARROW;
}

int IsArrow(const db::Item* item) { return item->mId == ITEM_ARROW; }

const wchar_t* MakeUpgradeItemName(int id, int index) {
    wchar_t* name;
    int plus;
    const db::Item* item = db::GetItem(id % UPGRADE_ITEM_ID);
    if (item == 0) {
        return 0;
    }
    int upgrade = id / UPGRADE_ITEM_ID;
    if (index < 0) {
        index = NUM_FREE_ITEMS;
    }
    if (sUpgradeNames == 0) {
        sUpgradeNames = new (MEMORY_TAG_1, "", "", 0) wchar_t[NUM_FREE_ITEMS + 1][32];
    }
    name = sUpgradeNames[index];
    wcscpy(name, item->mName);
    plus = 0;
    wchar_t* sign = wcschr(name, L'+');
    if (sign != 0) {
        plus = sign[1] - L'0';
        if (sign[2] >= L'0' && sign[2] <= L'9') {
            plus = plus * 10 + sign[2] - L'0';
        }
        *sign = 0;
    }
    wchar_t text[32];
    if (plus != 0) {
        atn::swprintf(text, L"%s+%d", name, plus + upgrade);
    } else {
        atn::swprintf(text, L"%s +%d", name, plus + upgrade);
    }
    wcscpy(name, text);
    return name;
}

int db::CreateUpgradeItem(const db::Item* item, int num) {
    for (unsigned int i = 0; i < NUM_FREE_ITEMS; i++) {
        const db::Item* result = db::GetItemByIndex(db::sItemNum - NUM_FREE_ITEMS + i);
        if (result->mId == item->mId + num * UPGRADE_ITEM_ID) {
            return result->mId;
        }
    }
    for (unsigned int i = 0; i < NUM_FREE_ITEMS; i++) {
        db::Item* result = db::GetItemByIndex(db::sItemNum - NUM_FREE_ITEMS + i);
        if (result->mId < 0) {
            *result = *item;
            result->mId += num * UPGRADE_ITEM_ID;
            result->mName = MakeUpgradeItemName(result->mId, i);
            result->mPrice += num * 5000;
            if (db::IsWeaponItemId(result->mId)) {
                for (unsigned int j = 0; j < NUM_FREE_WEAPONS; j++) {
                    ArmsParam* weapon = db::GetArmsParamByIndex(db::GetArmsParamNumber() - NUM_FREE_WEAPONS + j);
                    const ArmsParam* source = db::GetWeaponByItemId(item->mId);
                    if (weapon->mNumber < 0 && source != 0) {
                        MakeUpgradeWeapon(weapon, source, num);
                        return result->mId;
                    }
                }
            } else if (db::IsArmorItemId(result->mId)) {
                for (unsigned int j = 0; j < NUM_FREE_ARMORS; j++) {
                    EquipParam* armor = db::GetEquipParamByIndex(db::GetEquipParamNumber() - NUM_FREE_ARMORS + j);
                    const EquipParam* source = db::GetArmorByItemId(item->mId);
                    if (armor->mNumber < 0 && source != 0) {
                        MakeUpgradeArmor(armor, source, num);
                        return result->mId;
                    }
                }
            }
            result->mId = -1;
            break;
        }
    }
    return 0;
}

int CanMakeUpgradeItem(const db::Item* item, int num) {
    for (unsigned int i = 0; i < NUM_FREE_ITEMS; i++) {
        const db::Item* result = db::GetItemByIndex(db::sItemNum - NUM_FREE_ITEMS + i);
        if (result->mId == item->mId + num * UPGRADE_ITEM_ID) {
            return 1;
        }
    }
    for (unsigned int i = 0; i < NUM_FREE_ITEMS; i++) {
        const db::Item* result = db::GetItemByIndex(db::sItemNum - NUM_FREE_ITEMS + i);
        if (result->mId < 0) {
            if (db::IsWeaponItemId(item->mId)) {
                for (unsigned int j = 0; j < NUM_FREE_WEAPONS; j++) {
                    const ArmsParam* weapon = db::GetArmsParamByIndex(db::GetArmsParamNumber() - NUM_FREE_WEAPONS + j);
                    const ArmsParam* source = db::GetWeaponByItemId(item->mId);
                    if (weapon->mNumber < 0 && source != 0) {
                        return 1;
                    }
                }
            } else if (db::IsArmorItemId(item->mId)) {
                for (unsigned int j = 0; j < NUM_FREE_ARMORS; j++) {
                    const EquipParam* armor =
                        db::GetEquipParamByIndex(db::GetEquipParamNumber() - NUM_FREE_ARMORS + j);
                    const EquipParam* source = db::GetArmorByItemId(item->mId);
                    if (armor->mNumber < 0 && source != 0) {
                        return 1;
                    }
                }
            }
            return 0;
        }
    }
    return 0;
}

// Gives the entry of an item made while the game runs back.
void ReleaseUpgradeItem(db::Item* item) {
    if (item != 0) {
        if (db::IsWeaponItemId(item->mId)) {
            ArmsParam* weapon = db::GetWeaponByItemId(item->mId);
            weapon->mNumber = -1;
        } else if (db::IsArmorItemId(item->mId)) {
            EquipParam* armor = db::GetArmorByItemId(item->mId);
            armor->mNumber = -1;
        }
        item->mId = -1;
    }
}

// Gives all of them back.
void ReleaseUpgradeItemAll() {
    db::Item* item;
    for (unsigned int i = 0; i < NUM_FREE_ITEMS; i++) {
        item = &db::sItems[db::sItemNum - NUM_FREE_ITEMS + i];
        if (item->mId > 0) {
            ReleaseUpgradeItem(item);
        }
    }
}

void MakeUpgradeWeapon(ArmsParam* result, const ArmsParam* weapon, int num) {
    const ArmsParam* source = GetArmsParam(weapon->mCategory, weapon->mNumber % 1000);
    num += weapon->mNumber / 1000;
    *result = *source;
    result->mNumber = source->mNumber + num * 1000;
    // The first upgrades give the most.
    int points = MIN(num, 15) * 200 + MIN(MAX(0, num - 15), 15) * 100 +
                 MIN(MAX(0, num - 30), 20) * 50 + MAX(0, num - 50) * 20;
    float sum = source->mAtk + source->mMAtk;
    if (sum > 0.001f) {
        float rate = source->mAtk / sum;
        result->mAtk += points * rate;
        result->mMAtk += points * (1.0f - rate);
    }
}

void MakeUpgradeArmor(EquipParam* result, const EquipParam* armor, int num) {
    const EquipParam* source = db::GetEquipParam(armor->mCategory, armor->mNumber % 1000);
    num += armor->mNumber / 1000;
    *result = *source;
    result->mNumber = source->mNumber + num * 1000;
    int points = num * 30;
    if (db::IsArmorDress(source)) {
        points += num * 30;
    }
    float sum = source->mDef + source->mMDef;
    if (sum > 0.001f) {
        float rate = source->mDef / sum;
        result->mDef += points * rate;
        result->mMDef += points * (1.0f - rate);
    }
}
