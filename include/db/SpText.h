#pragma once
#ifndef DB_SPTEXT_H
#define DB_SPTEXT_H

#include "CharaStatus.h"

void LoadSpTypesText();  // 0x8021B060, name descriptive: reads /boot/sp_types_text_xx.u16
void LoadSpCondsText();  // 0x8021B2F8, name descriptive: reads /boot/sp_conds_text_xx.u16
void LoadSpText();   // 0x8021C3F4, name descriptive: reads /boot/sp_text_xx.u16

// These write the text and return 1, or return 0 if there is none.
int MakeSpTypeText(wchar_t* text, const db::wp::SP* sp);  // 0x8021BE98, name descriptive: effect of a skill of a weapon
// 0x8021BFA0, name descriptive: condition of the effect
int MakeSpCondText(wchar_t* text, int condition, int argument);
int MakeSpText(wchar_t* text, const db::wp::SP* sp);  // 0x8021C6A4, name descriptive: the whole skill

#endif  // DB_SPTEXT_H
