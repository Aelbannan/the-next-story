#pragma once
#ifndef DB_ITEM_H
#define DB_ITEM_H

#include "CharaStatus.h"
#include "atn/static_string.h"
#include "db/Skill.h"

// Ids of the items that the code itself uses, not all of item_param.csv. The names translate the titles; the English
// words of item_param_text_en.u16 where they mean the same.
enum {
    ITEM_DEBUG = 1,                  // 「デバッグアイテム」, stands for an item that does not exist
    ITEM_ARROW = 101,                // 「アロー」
    ITEM_BURST_ARROW = 105,          // 「バーストアロー」
    ITEM_DESTRUCT_ARROW = 108,       // 「デストラクトアロー」, "Annihilator Arrow"
    ITEM_CHARM_ARROW = 111,          // 「チャームアロー」
    ITEM_PRANK_BANANA = 112,         // 「いたずらバナナ」
    ITEM_FIREWORK = 113,             // 「花火」
    ITEM_HEAL_ARROW = 114,           // 「ヒールアロー」
    ITEM_WIZARD_SLAYER = 116,        // 「ウィザードキラー」
    ITEM_SALAMANDER_BONE = 301,      // 「サラマンダーの骨」
    ITEM_GNOME_COPPER = 311,         // 「ノームの銅塊」
    ITEM_GNOME_SILVER = 312,         // 「ノームの銀塊」
    ITEM_GNOME_GOLD = 313,           // 「ノームの金塊」
    ITEM_OUTSIDER_PARTICLE = 323,    // 「異邦の粒」
    ITEM_DRAGON_SKIN = 330,          // 「竜の皮」
    ITEM_JEWEL_OF_LIFE = 400,        // 「試練の勾玉」, "Jewel of Life"
    ITEM_TOY_COIN = 411,             // 「おもちゃのコイン」
    ITEM_LOTTA_RING = 412,           // 「ロッタの指輪」
    ITEM_LENSES = 413,               // 「レンズ」
    ITEM_INVISIBLE_DYE_UPPER = 450,  // 「透明にするアイテム(上)」
    ITEM_INVISIBLE_DYE_LOWER = 451,  // 「透明にするアイテム(下)」
    ITEM_PUMPKIN_SMALL = 621,        // 「小さなかぼちゃ」
    ITEM_PUMPKIN = 622,              // 「普通のかぼちゃ」
    ITEM_PUMPKIN_BIG = 623,          // 「大きなかぼちゃ」
    ITEM_PUMPKIN_OVERRIPE = 624,     // 「過熟のかぼちゃ(削除)」
    ITEM_FUR = 650,                  // 「毛皮」
    ITEM_SILK = 651,                 // 「絹」
    ITEM_COPPER = 661,               // 「銅」
    ITEM_IRON = 662,                 // 「鉄」
    ITEM_DIAMOND = 691,              // 「ダイヤ」
    ITEM_POINT_1 = 1101,             // 「1ポイント」
    ITEM_POINT_3 = 1102,             // 「3ポイント」
    ITEM_POINT_5 = 1103,             // 「5ポイント」
    ITEM_POINT_10 = 1104             // 「10ポイント」
};

// The same for weapons (db::IsWeaponItemId, 100000 and more) and armor (db::IsArmorItemId, 200000 and more).
enum {
    ITEM_ROGUE_EDGE_5 = 100313,         // 「ローグエッジ+5」
    ITEM_KILLER_CUTTER_5 = 100320,      // 「キラーカッター+5」
    ITEM_DULL_SWORD_COPPER = 100617,    // 「銅のなまくら剣」
    ITEM_DULL_SWORD_SILVER = 100618,    // 「銀のなまくら剣」
    ITEM_DULL_SWORD_GOLD = 100619,      // 「黄金のなまくら剣」
    ITEM_DULL_SWORD_DIAMOND = 100620,   // 「ダイヤのなまくら剣」
    ITEM_DULL_SWORD_TRUE = 100621,      // 「真のなまくら剣」
    ITEM_FANG = 100665,                 // 「ファング」
    ITEM_BRAVE_ARMOR_1 = 200061,        // 「ブレイブARMOR+1」
    ITEM_BRAVE_LEGS_1 = 201061          // 「ブレイブLEGS+1」
};

// Items of the drop tables that stand for something else (「ドロップテーブル用」 in item_param.csv): a random piece of a kind, or
// money.
enum {
    ITEM_RANDOM_WEAPON = 10001,            // 「武器」
    ITEM_RANDOM_ARMOR = 10002,             // 「防具」
    ITEM_RANDOM_ITEM = 10003,              // 「アイテム」
    ITEM_MONEY = 10004,                    // 「ゴールド」
    ITEM_RANDOM_WEAPON_EXPENSIVE = 10005,  // 「高い武器」
    ITEM_RANDOM_ARMOR_EXPENSIVE = 10006,   // 「高い防具」
    ITEM_RANDOM_GROWTH_ITEM = 10007,       // 「成長アイテム」
    ITEM_RANDOM_WEAPON_PLUS = 10008,       // 「プラスの武器」
    ITEM_MONEY_2 = 10009,                  // 「ゴールド金額固定」
    ITEM_RANDOM_WEAPON_RARE = 10010        // 「レア率5倍武器」
};

namespace db {

// Record of item_param.csv, sizeof 0x138. The type name is in LastWorld_tools.rso.
// Offsets and types come from the constructor 0x8021154C and the parser 0x80210ACC.
struct Item : public SkillBase {
    // Values of mMenuCategory. The words are those of the column, like "0:PRECIOUS"; the free entries for upgraded
    // items have 10.
    enum {
        CATEGORY_PRECIOUS = 0,
        CATEGORY_HEAL = 1,
        CATEGORY_WEAPON = 2,
        CATEGORY_ARMOR = 3,
        CATEGORY_ARROW = 5,
        CATEGORY_GROWTH = 6,
        CATEGORY_ABILITY = 7,
        CATEGORY_COLOR = 8,
        CATEGORY_TRADE = 9
    };

    // Values of mUseType, the texts of its column.
    enum {
        USE_TYPE_MENU = 0,
        USE_TYPE_BATTLE = 1,   // "batt"
        USE_TYPE_BOWGUN = 2,   // "bowg"
        USE_TYPE_INSTANT = 3,  // "inst"
        USE_TYPE_SCRIPT = 4,   // "scri"
        USE_TYPE_TRAP = 5
    };

    Item();  // 0x8021154C

    short mMenuCategory;  // +0xBC, column 「メニューカテゴリー」, CATEGORY_HEAL by default
    short mIconNo;                               // +0xBE, column 「アイテムアイコンID」, last column
    signed char mUseType;  // +0xC0, column 「使用方法」, index of "menu", "batt", "bowg", "inst", "scri", "trap"
    signed char mUser;                           // +0xC1, column 「使用制限」, index of "all", "elza"
    signed char mRare;                           // +0xC2, column 「レア」 of item_param.csv
    signed char mSetNum;                         // +0xC3, column 「セット数」, 1 by default
    int mSkillId;                                // +0xC4, column 「スキルID」 of item_param.csv
    int mPrice;                                  // +0xC8, column 「価格」 of item_param.csv
    atn::static_string<16, char> mDropMapFirst;  // +0xCC, column 「登場1」, cleared by the parser for one of two values
    atn::static_string<16, char> mDropMapLast;   // +0xDC, column 「登場2」, the same
    wp::SP mSPs[2];                              // +0xEC
    atn::static_string<8, char> mDyeType;        // +0x114, column 「染料タイプ」 of item_param.csv
    int mMaterialIds[4];                         // +0x11C, number of an item, four pairs with mMaterialNums
    signed char mMaterialNums[4];                // +0x12C
    int mUpgradePrice;                           // +0x130, column 「強化：コスト」 of item_param.csv
    int mUpgradeId;                              // +0x134, column 「強化：強化後」 of item_param.csv
};

Item* GetItem(int id);            // 0x80211480, 0 if there is none
int GetItemNum();                       // 0x802114D8
Item* GetItemByIndex(int index);  // 0x802114E0

}  // namespace db

struct ArmsParam;
struct EquipParam;

void LoadItemParam();                               // 0x80210ACC, name descriptive: reads item_param.csv and its texts
void LoadItemParamText();                           // 0x80211244, name descriptive: reads the texts alone
int CanSell(const db::Item* item);  // 0x80211648, name descriptive
int IsUnlimitedItem(const db::Item* item);          // 0x80211734, name descriptive: ITEM_ARROW or precious
int IsArrow(const db::Item* item);                  // 0x8021175C, name descriptive: ITEM_ARROW
// 0x80211770, name descriptive: makes the name of an upgraded item; index -1: only for a moment
const wchar_t* MakeUpgradeItemName(int id, int index);
namespace db {
// 0x80211940, name in LastWorld_tools.rso: makes the record of an upgraded item, returns its id or 0
int CreateUpgradeItem(const Item* item, int num);
}  // namespace db
// 0x802124B4, name descriptive: is there such a record or room for one
int CanMakeUpgradeItem(const db::Item* item, int num);
void ReleaseUpgradeItem(db::Item* item);  // 0x80212714, name descriptive: gives the record of an upgraded item back
void ReleaseUpgradeItemAll();             // 0x80212790, name descriptive: gives all of them back
// 0x80212840, name descriptive: makes a weapon with num more upgrades
void MakeUpgradeWeapon(ArmsParam* result, const ArmsParam* weapon, int num);
// 0x80212C34, name descriptive: the same for armor
void MakeUpgradeArmor(EquipParam* result, const EquipParam* armor, int num);

#endif  // DB_ITEM_H
