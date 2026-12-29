// Texts, sounds and item categories for the menus of the camp and the shops. The name of the file is descriptive.
#include "CampCommon.h"

#include <string.h>

#include "GameTextList.h"
#include "NewCampPartsOption.h"
#include "atn/D2A_Manager.h"
#include "atn/SE.h"
#include "atn/SoundManager.h"
#include "atn/StringUtil.h"
#include "db/Item.h"

// 0x807368F8, name descriptive: sounds of PlaySystemSe
static const char* const sSystemSe[] = {
    "SE_UICOM_009",
    "SE_UICOM_001",
    "SE_UICOM_002",
    "SE_UICOM_003",
    "SE_UICOM_003",
    "SE_UICOM_008",
    "SE_UICOM_013",
    "SE_UICOM_014",
    "SE_UICOM_015",
    "SE_UICOM_016",
    "SE_UICOM_017",
    "SE_UICOM_018",
    "SE_UICOM_025",
    "SE_UICOM_028",
    "SE_UICOM_048",
    "SE_UICOM_028",
    "SE_UICOM_042",
    "SE_UICOM_017",
    "SE_UICOM_028",
    "SE_UICOM_005",
    "SE_UI001_101",
    "SE_UI001_102",
    "SE_UI001_103",
    "SE_UI001_104",
    "SE_UI001_105",
    "SE_UI001_106",
    "SE_UI001_107",
    "SE_UI001_108",
    "SE_UI001_109",
    "SE_UI001_108",
    "SE_UICOM_017",
    "SE_UICOM_043",
    "SE_UICOM_044",
    "SE_UICOM_016",
    0,
};

static const char* const sParamPrefixes[] = {"atk_", "def_", "agi_", "mdef_", "matk_"};  // 0x807369AC, name descriptive

static const int sPaletteOrder[] = {5, 7, 2, 4, 6, 0, 1, 3};  // 0x807369C0, name descriptive: the color of each place

// Category of the items in a menu, sizeof 0x1C. The names are descriptive.
struct ItemCategory {
    int mText;      // +0x00, for list 0 of GetMenuText
    int mIsAll;     // +0x04
    int mOrder;     // +0x08
    int mKinds[4];  // +0x0C, db::Item::mMenuCategory, -1 for none
};

static const ItemCategory sItemCategories[] = {
    {800, 0, 0, {db::Item::CATEGORY_ARROW, -1, -1, -1}},
    {801, 0, 1, {db::Item::CATEGORY_WEAPON, -1, -1, -1}},
    {802, 0, 2, {db::Item::CATEGORY_ARMOR, -1, -1, -1}},
    {803, 0, 3, {db::Item::CATEGORY_TRADE, -1, -1, -1}},
    {804, 0, 4, {db::Item::CATEGORY_COLOR, db::Item::CATEGORY_ABILITY, db::Item::CATEGORY_HEAL, -1}},
    {805, 0, 5, {db::Item::CATEGORY_PRECIOUS, -1, -1, -1}},
    {806, 1, 6, {-1, -1, -1, -1}},
};

const atn::Color gBetterColor(20.0f, 100.0f, 200.0f, 255.0f);
const atn::Color gWorseColor(205.0f, 90.0f, 90.0f, 255.0f);
const atn::Color gSameColor(50.0f, 50.0f, 50.0f, 255.0f);
const atn::Color gShopSameColor(220.0f, 220.0f, 220.0f, 255.0f);

static std::wstring sText = L"";
static wchar_t sMenuTextBuffer[0x100];  // 0x807C78F0, name descriptive: text with its argument
static const wchar_t* const sEmptyText = L"";  // 0x8088171C, name descriptive: empty text

const wchar_t* GetMenuText(const MenuTextId* text) {
    return GetMenuText(text->mList, text->mIndex);
}

const wchar_t* GetMenuText(int list, int index) {
    sText = L"";
    if (list == 0) {
        atn::D2A_Manager::TextTable* texts = &atn::D2A_Manager::instance_->mTexts;
        if (texts != 0) {
            texts->FindText(sText, index);
        }
        return sText.c_str();
    }
    if (list == 1) {
        const wchar_t* text = GameTextList::instance_->GetText(index);
        if (text != 0) {
            return text;
        }
    }
    return sEmptyText;
}

const wchar_t* GetMenuTextFormat(int list, int index, const wchar_t* argument) {
    memset(sMenuTextBuffer, 0, sizeof(sMenuTextBuffer));
    atn::swprintf(sMenuTextBuffer, GetMenuText(list, index), argument);
    return sMenuTextBuffer;
}

const char* GetStatusParamPrefix(int index) {
    return sParamPrefixes[index];
}

int GetPaletteColorIndex(int index) {
    return sPaletteOrder[index];
}

atn::SoundHandle PlaySystemSe(int sound) {
    if (atn::SoundManager::instance_ != 0) {
        atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_SYSTEM;
    }
    atn::SoundHandle handle = atn::SE::Play(sSystemSe[sound], 1.0f, 0, -1);
    if (atn::SoundManager::instance_ != 0) {
        atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_NORMAL;
    }
    return handle;
}

int IsItemInCategory(int category, const db::Item* item) {
    if (item == 0) {
        return 0;
    }
    if (category == 99) {
        if (ITEM_PUMPKIN_SMALL <= item->mId && item->mId <= ITEM_PUMPKIN_OVERRIPE) {
            return 1;
        }
    } else if (category == 98) {
        return item->mMenuCategory != db::Item::CATEGORY_TRADE;
    } else {
        if (category < 0 || 7 <= category) {
            return 0;
        }
        if (sItemCategories[category].mIsAll != 0) {
            return 1;
        }
        for (int i = 0; i < 4; i++) {
            if (sItemCategories[category].mKinds[i] >= 0 &&
                item->mMenuCategory == sItemCategories[category].mKinds[i]) {
                return 1;
            }
        }
    }
    return 0;
}

int GetItemCategoryOrder(const db::Item* item) {
    if (item == 0) {
        return 100;
    }
    for (int i = 0; i < 6; i++) {
        const ItemCategory* category = &sItemCategories[i];
        for (int j = 0; j < 4; j++) {
            if (category->mKinds[j] >= 0 && item->mMenuCategory == category->mKinds[j]) {
                return category->mOrder;
            }
        }
    }
    return 100;
}

const wchar_t* GetItemCategoryName(int category) {
    if (category < 0 || 7 <= category) {
        return GetMenuText(0, 800);
    }
    return GetMenuText(0, sItemCategories[category].mText);
}
