#pragma once
#ifndef DB_EQUIPNAMES_H
#define DB_EQUIPNAMES_H

// Names in the tables of the weapons and armor. A shared header is an inference: the strings of the first two tables
// that db/CostumeEdit.cpp has for other reasons ("S", "A", "B" and "qs") stand at 0x80882E30 in front of its own ones,
// in the order of these tables, although it does not use them. The names of the tables are descriptive.
static const char* const sWeaponRanks[] = {"\x81\x7c", "S", "A", "B", "C"};    // used in LoadArmsParam
static const char* const sArmorKinds[] = {"qu", "ql", "qg", "qw", "qs"};       // used in 0x8020DF88 and 0x80210244
// used in GetArmorSlotFromName and db/CostumeEdit.cpp
static const char* const sArmorSlots[] = {"up", "lo", "ga", "wa", "qs"};

#endif  // DB_EQUIPNAMES_H
