#pragma once
#ifndef DB_COLORPALETTE_H
#define DB_COLORPALETTE_H

#include "atn/Color.h"
#include "atn/static_string.h"

namespace db {

// Colour or effect of the costume edit, sizeof 0x54. Constructor 0x8020BAC0, destructor 0x8020BACC, parser 0x8020B2BC.
// The name is in LastWorld_tools.rso.
struct ColorPalette {
    int mNo;                                // +0x00, index of the short name ("ef001"), 0 for colours
    atn::Color mColor;                      // +0x04, not for effects
    atn::static_string<0x20, wchar_t> mName;  // +0x14
};

}  // namespace db

void LoadColorPalette();  // 0x8020B2BC, name descriptive: reads the four tables of database/cosedit/palette
void LoadColorPreset();   // 0x8020BB0C, name descriptive: reads database/cosedit/preset/edit_preset.csv
namespace db {
const ColorPalette* GetColorPalette(int no);  // 0x8020BCEC, name in LastWorld_tools.rso: 0 if there is none
}  // namespace db
const db::ColorPalette* GetEffectPalette(int no);   // 0x8020BD14, name descriptive: the same for the effects
// 0x8020BD3C, name descriptive: short name of the group of a colour ("sv00")
const char* GetColorGroupName(int no);
const char* GetEffectColorName(int no);             // 0x8020BD78, name descriptive: short name of an effect
// 0x8020BDE0, name descriptive: number of the colour at a position of the menu
int GetColorNoByPosition(int position);
int GetEffectNoByPosition(int position);            // 0x8020BE10, name descriptive: the same for the effects
int GetColorPosition(int no);                       // 0x8020BE40, name descriptive: position of a colour
int GetEffectPosition(int no);                      // 0x8020BF20, name descriptive: the same for the effects
// 0x8020C000, name descriptive: eight colours for a member of the party
const int* GetColorPreset(int no);

namespace db {
const char* GetInvisibleName(int no);  // 0x8020BDAC: "inv_up" or "inv_low"
}  // namespace db

#endif  // DB_COLORPALETTE_H
