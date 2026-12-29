#pragma once
#ifndef CAMPCOMMON_H
#define CAMPCOMMON_H

#include <macros.h>

#include "atn/Color.h"
#include "atn/SoundHandle.h"

struct MenuTextId;

namespace db {
struct Item;
}

// Helpers of the menus (src/CampCommon.cpp). The name of the header is descriptive.

extern const atn::Color gBetterColor;  // for a better value
extern const atn::Color gWorseColor;   // for a worse one
extern const atn::Color gSameColor;    // for the same one, in the equipment page
extern const atn::Color gShopSameColor;  // for the same one, in the shop

const wchar_t* GetMenuText(const MenuTextId* text);  // 0x80116EB8, name descriptive: the text of a reference
// 0x80116FC0, name descriptive: menu text by number; list 1 is GameTextList::instance_, list 0 the texts of
// atn::D2A_Manager
const wchar_t* GetMenuText(int list, int index);
// 0x801170C8, name descriptive: a menu text with an argument
const wchar_t* GetMenuTextFormat(int list, int index, const wchar_t* argument);
const char* GetStatusParamPrefix(int index);  // 0x80117200, name descriptive: "atk_" to "matk_", prefix of variables
// 0x80117214, name descriptive: index in CostumeEditParamEx for a palette place
int GetPaletteColorIndex(int index);
// 0x80117228, name descriptive: plays a menu sound by its number (name table at 0x807368F8)
atn::SoundHandle PlaySystemSe(int sound);
// 0x8011728C, name descriptive: is the item in a category of the menu
int IsItemInCategory(int category, const db::Item* item);
// 0x801173A8, name descriptive: place of the category of an item, 100 for none
int GetItemCategoryOrder(const db::Item* item);
const wchar_t* GetItemCategoryName(int category);  // 0x8011745C, name descriptive

// Brings a value back to 0. Inlined in the option and the status page; the name and the place are descriptive.
inline void ApproachZero(float& value, float step) {
    if (value > 0.0f) {
        value = MAX(0.0f, value - step);
    } else if (value < 0.0f) {
        value = MIN(0.0f, step + value);
    }
}

#endif  // CAMPCOMMON_H
