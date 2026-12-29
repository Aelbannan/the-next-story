#pragma once
#ifndef DB_EQUIPPARAM_H
#define DB_EQUIPPARAM_H

#include <string.h>

#include "CharaStatus.h"
#include "atn/static_string.h"

// ArmsParam and EquipParam are names from LastWorld_tools.rso
// (GetValueIntPtrWeapon<9ArmsParam>, GetItemIdByArmor__2dbFPC10EquipParam); they are not in a namespace.

// Record of weapon_param.csv, sizeof 0x130. Parser 0x80204E54, constructor 0x80205A78. The names of the members are
// descriptive.
struct ArmsParam : public BattleParam {
    // Bit of mFlags, column 「フラグ」 of weapon_param.csv. The name is descriptive, from CanSell.
    enum { FLAG_NO_SELL = 2 };
    // Bits of mUserFlags for weapons: who can equip it (CanEquipWeapon). The last seven have their names from the texts
    // of LoadArmsParam; the first five are the letters of the text for several users, their names are descriptive.
    enum {
        USER_GROUP_ELZA_QUARK = 1, USER_GROUP_KANAN_YURIS = 2, USER_GROUP_MANAMIA = 4, USER_GROUP_JACKAL = 8,
        USER_GROUP_SEIREN = 0x10, USER_ELZA = 0x8000, USER_YURIS = 0x10000, USER_KANAN = 0x20000, USER_QUARK = 0x40000,
        USER_SEIREN = 0x80000, USER_MANAMIA = 0x100000, USER_JACKAL = 0x200000
    };
    // Values of mCategory, also of Arms::mCategory. Names descriptive, from HasSwordArms and HasCrossbow.
    enum {
        CATEGORY_SWORD = 0,     // "ws"
        CATEGORY_CROSSBOW = 1,  // "wg"
        CATEGORY_MAGIC = 2      // "wm", column 「間合い：魔法」 of the AI table for this category
    };
    ArmsParam()  // 0x80205A78
        : mCategory(3), mNumber(0), mUserFlags(0), mAttackSpeed(0), mListPrice(0), mIsCursed(0), mRare(0),
          mRank(0), mUncursedCategory(0), mUncursedNumber(0), mIdentifyPrice(0), mUpgradeLevel(0), mFlags(0) {
        mShotMax = 1;
        memset(mSkillIds, 0, sizeof(mSkillIds));
        mName = 0;
        mHelp = 0;
    }

    int GetNumber() const { return mNumber; }  // inlined in db::IsRareItem, name descriptive

    int mCategory;            // +0x78, CATEGORY_, first two letters of column 1; 3 if there is none
    int mSubType;             // +0x7C, column 「サブタイプ」, 1: some other motions; the constructor leaves it out
    int mNumber;              // +0x80, digits of column 1; -1: free entry (ReleaseUpgradeItem)
    const wchar_t* mName;     // +0x84, first column of the text file
    const wchar_t* mHelp;     // +0x88, second column of the text file
    atn::static_string<32, char> mFileName;  // +0x8C
    int mSkillIds[3];         // +0xAC, column 「スキル：弱攻撃」 then 「スキル：中攻撃」 and 「スキル：強攻撃」 of the table
    int mKind;  // +0xB8, column 「不確定名」, 1 "DAGGER", 2 "SWORD", 3 "S.SWORD", 4 "G.SWORD", 5 "AXE", 6 "HAMMER", 7 X-BOLT
    unsigned int mUserFlags;  // +0xBC, column 「クラス」, bit flags of the characters that can use it (CanEquipWeapon)
    int mAttackSpeed;         // +0xC0, column 「攻撃速度」, never read
    db::wp::SP mSPs[2];       // +0xC4
    int mListPrice;           // +0xEC, column 「定価」 of weapon_param.csv
    int mIsCursed;            // +0xF0, column 「呪い」 of weapon_param.csv
    atn::static_string<16, char> mDropMapFirst;  // +0xF4, column 「登場1」 of weapon_param.csv
    atn::static_string<16, char> mDropMapLast;  // +0x104, column 「登場2」 of weapon_param.csv
    int mRare;                // +0x114, column 「レア」 of weapon_param.csv
    int mRank;                // +0x118, column 「グレード」, index of one of five words
    int mUncursedCategory;    // +0x11C, column 「解呪後の武器」, category of another weapon, never read
    int mUncursedNumber;      // +0x120, column 「解呪後の武器」, number of that weapon, never read
    int mIdentifyPrice;       // +0x124, column 「鑑定額」 of weapon_param.csv
    int mUpgradeLevel;        // +0x128, column 「強化LV」 of weapon_param.csv
    unsigned int mFlags;      // +0x12C, column 「フラグ」, bit flags; 0x2: refused by CanSell
};

namespace db {

// Record of /boot/weapon_effect.csv, sizeof 0x20. Loader 0x80206F44. LastWorld_tools.rso has the class name with
// its namespace.
struct WeaponEffect {
    WeaponEffect() : mCategory(-1), mNumber(0), mCondition(0) {}  // 0x80207250

    int mCategory;   // +0x00, CATEGORY_ of ArmsParam
    int mNumber;     // +0x04, number of the weapon below 1000
    int mCondition;  // +0x08, condition for the effect as in db::wp::SP::mCondition, column 3
    int mArgument;   // +0x0C, argument of the condition; the loader does not set it
    atn::static_string<16, char> mName;  // +0x10, name of the .efp file, column 4
};

}  // namespace db

// Record of equip_param.csv, sizeof 0x10C. Parser 0x8020DF88, constructor 0x8020E990. The names of the members are
// descriptive.
struct EquipParam : public BattleParam {
    // Values of mCategory, names descriptive: "qu" for the upper and "ql" for the lower half of the body. "qg" is worn
    // together with "qu" and "qw" together with "ql" (ShopUpGrade). "qs" are the shields of enemies, called
    // 「グルグ用盾」 and so on in the column 「表示名」 of equip_param.csv.
    enum {
        CATEGORY_UPPER = 0,
        CATEGORY_LOWER = 1,
        CATEGORY_UPPER_2 = 2,
        CATEGORY_LOWER_2 = 3,
        CATEGORY_SHIELD = 4
    };
    // Values of mType, from the letter in the name of the model. 0 to 7 have their names from the column 「表示名」 of
    // equip_param.csv, 「レザーARMOR」 for the models with "a" and so on. The others are the dresses, which cover both
    // halves; their names are descriptive, from CanEquipArmor.
    enum {
        TYPE_LEATHER = 0,         // "a"
        TYPE_DRAGON = 1,          // "b"
        TYPE_BRAVE = 2,           // "d"
        TYPE_STEALTH = 3,         // "f"
        TYPE_HUNTER = 4,          // "g"
        TYPE_FEATHER = 5,         // "j"
        TYPE_CLOTH = 6,           // "l"
        TYPE_HEAVY = 7,           // "m"
        TYPE_DRESS_MEN = 8,       // "w", 「騎士の鎧」
        TYPE_DRESS_WOMEN = 9,     // "x", 「カナンのワンピ」
        TYPE_DRESS_WOMEN_2 = 10   // "y", 「カナンのドレス」
    };

    EquipParam() : mCategory(5), mNumber(0), mListPrice(0), mUpgradeLevel(0) {  // 0x8020E990
        memset(mSkillIds, 0, sizeof(mSkillIds));
        mName = 0;
        mHelp = 0;
    }

    int GetNumber() const { return mNumber; }  // inlined in db::IsRareItem, name descriptive

    int mCategory;            // +0x78, CATEGORY_, first two letters of column 1; -1 if
                              // there is none, 5 in a free entry
    int mNumber;              // +0x7C, digits of column 1; -1: free entry (ReleaseUpgradeItem)
    const wchar_t* mName;     // +0x80, first column of the text file
    const wchar_t* mHelp;     // +0x84, second column of the text file
    atn::static_string<32, char> mFileName;  // +0x88, file name; its tenth letter gives mType
    int mType;                                   // +0xA8, TYPE_, -1 for others
    int mSkillIds[4];                            // +0xAC, column 「スキル１」 to 「スキル４」, never read
    int mListPrice;                              // +0xBC, column 「定価」 of equip_param.csv
    atn::static_string<16, char> mDropMapFirst;  // +0xC0, column 「登場1」 of equip_param.csv
    atn::static_string<16, char> mDropMapLast;   // +0xD0, column 「登場2」 of equip_param.csv
    int mUpgradeLevel;                           // +0xE0, column 「LV」 of equip_param.csv
    db::wp::SP mSPs[2];                          // +0xE4
};

namespace db {

int GetArmsParamNumber();                             // 0x80206B68
ArmsParam* GetArmsParamByIndex(int index);            // 0x80206B70
int IsWeaponItemId(int id);                           // 0x80206B9C
ArmsParam* GetWeaponByItemId(int id);                 // 0x80206C50, 0 if there is none

int GetEquipParamNumber();                            // 0x8020EE58
EquipParam* GetEquipParam(int category, int number);  // 0x8020ED84, 0 if there is none
EquipParam* GetEquipParamByIndex(int index);          // 0x8020EE60
int IsArmorItemId(int id);                            // 0x8020EF04
int IsArmorDress(const EquipParam* armor);            // 0x8020EF4C
int GetItemIdByArmor(const EquipParam* armor);        // 0x8020EF80
EquipParam* GetArmorByItemId(int id);                 // 0x8020EFEC, 0 if there is none

}  // namespace db

// Counterparts for weapons that have no name in LastWorld_tools.rso.
void LoadArmsParam();                              // 0x80204E54, name descriptive: reads weapon_param.csv and its texts
void LoadArmsParamText();                          // 0x8020689C, name descriptive: reads the texts alone
// 0x80206D18, name descriptive: can this player type use it
int CanEquipWeapon(const ArmsParam* weapon, int player, int slot);
void LoadEquipParam();                             // 0x8020DF88, name descriptive: reads equip_param.csv and its texts
void LoadEquipParamText();                         // 0x8020EB0C, name descriptive: reads the texts alone
// 0x8020EE8C, name descriptive: number of a slot "up", "lo", "ga", "wa" or "qs", -1 if there is none
int GetArmorSlotFromName(const char* name);
// 0x8020F064, name descriptive: index of its first letter in "ABDFGJLMWXY", -1 if there is none
int GetArmorTypeFromName(const char* name);
int CanEquipArmor(const EquipParam* armor, int player);  // 0x8020F0AC, name descriptive: can this player type wear it
ArmsParam* GetArmsParam(int category, int number);  // 0x80206B14, name descriptive: 0 if there is none
int GetItemIdByWeapon(const ArmsParam* weapon);    // 0x80206BE4, name descriptive: id of its item, 0 without a weapon
void LoadWeaponEffect();                           // 0x80206F44, name descriptive: reads weapon_effect.csv
db::WeaponEffect* GetWeaponEffect(int category, int number);  // 0x802072AC, name descriptive: 0 if the weapon has none

#endif  // DB_EQUIPPARAM_H
