#pragma once
#ifndef DB_MAPTABLE_H
#define DB_MAPTABLE_H

// LastWorld_tools.rso has both class names with their namespace (db::MapIDTable, db::ChapterTable).

namespace db {

// Numbers of the dungeons, dgNNN in map_id_table_xx.u16, that the code itself uses; the towns have numbers of their
// own. The names translate the titles of the table, a number at the end is that of the title.
enum {
    DUNGEON_MOTHERS_TOMB = 1,               // 「母の墓」
    DUNGEON_GURG_SHIP = 2,                  // 「グルグ船」
    DUNGEON_SARMANDLE_TAVERN = 3,           // 「酒場サルマンドル」
    DUNGEON_LIZARD_CAVE = 4,                // 「リザードの洞窟」
    DUNGEON_CASTLE_BALL = 5,                // 「ルリ城/舞踏会」
    DUNGEON_CLIFF_ROAD = 6,                 // 「崖へと続く道」
    DUNGEON_MANSION = 7,                    // 「貴族の館」
    DUNGEON_TOWN_ROAD = 8,                  // 「城下町へ向かう道」
    DUNGEON_ARENA = 9,                      // 「闘技場」
    DUNGEON_BANDIT_STOREHOUSE = 10,         // 「盗賊団の蔵」
    DUNGEON_LIZARD_HIDEOUT = 11,            // 「リザードのアジト」
    DUNGEON_GURG_BASE = 12,                 // 「グルグ基地」
    DUNGEON_HARBOR = 13,                    // 「港」
    DUNGEON_CASTLE_2 = 14,                  // 「瑠璃城2」
    DUNGEON_ARIEL_TAVERN_DAY = 15,          // 「アリエルの酒場・昼」
    DUNGEON_GURG_SHIP_2 = 16,               // 「グルグ船2」
    DUNGEON_SHIPWRECK = 17,                 // 「難破船」
    DUNGEON_MYSTIC_FOREST = 18,             // 「神秘の森」
    DUNGEON_UNDERGROUND_PASSAGE = 19,       // 「地下の抜け道」
    DUNGEON_DARK_CORRIDOR = 20,             // 「闇の意識の回廊」
    DUNGEON_CASTLE_3 = 21,                  // 「瑠璃城3」
    DUNGEON_TRIALS = 22,                    // 「試練のダンジョン」
    DUNGEON_CASTLE_4 = 24,                  // 「瑠璃城４」
    DUNGEON_CANNON_BASE = 25,               // 「砲台基部」
    DUNGEON_TRISTA_SHIP = 27,               // 「トリスタ船」
    DUNGEON_CASTLE_ESCAPE = 29,             // 「ルリ城/逃亡」
    DUNGEON_CASTLE_INFILTRATION = 30,       // 「ルリ城/潜入」
    DUNGEON_CASTLE_MOVING = 31,             // 「ルリ城/移動」
    DUNGEON_CASTLE_VICTORY = 33,            // 「ルリ城/戦勝と歌」
    DUNGEON_CASTLE_BEFORE_WEDDING = 34,     // 「ルリ城/結婚式準備前」
    DUNGEON_CASTLE_BOMBARDMENT = 35,        // 「ルリ城/要塞島の砲撃」
    DUNGEON_FORTRESS_ISLAND = 36,           // 「要塞島」
    DUNGEON_GURG_SHIP_TEMP = 38,            // 「（仮マップ）グルグ船」
    DUNGEON_LIZARD_CAVE_4 = 39,             // 「リザードの洞窟4」
    DUNGEON_LAST = 40,                      // 「ラストダンジョン」
    DUNGEON_CASTLE_POST_WAR = 41,           // 「ルリ城/戦後」
    DUNGEON_LIZARD_CAVE_5 = 42,             // 「リザードの洞窟5」
    DUNGEON_CASTLE_12_TEMP = 43,            // 「（仮マップ）瑠璃城12」
    DUNGEON_ARIEL_TAVERN_4 = 46,            // 「アリエルの酒場4（ルリ城脱獄後）」
    DUNGEON_STAR_TOWER_1 = 48,              // 「星見の塔1」
    DUNGEON_CASTLE_TO_WATCHTOWER = 51,      // 「ルリ城/移動(見張り台へ)」
    DUNGEON_STAR_TOWER_2 = 53,              // 「星見の塔2（エンディング）」
    DUNGEON_STAR_TOWER_3 = 54,              // 「星見の塔3（エンディング）」
    DUNGEON_ARIEL_TAVERN_NIGHT = 55,        // 「アリエルの酒場・夜」
    DUNGEON_ARIEL_TAVERN_3_TEMP = 56,       // 「（仮マップ）アリエルの酒場3」
    DUNGEON_ARIEL_TAVERN_4_TEMP = 57,       // 「（仮マップ）アリエルの酒場4」
    DUNGEON_ARIEL_TAVERN_5 = 58,            // 「アリエルの酒場5（Act3）」
    DUNGEON_ARIEL_TAVERN_6_TEMP = 59,       // 「（仮マップ）アリエルの酒場6」
    DUNGEON_CASTLE_BEFORE_GUARD = 60,       // 「ルリ城/舞踏会警備前」
    DUNGEON_CASTLE_14_TEMP = 61,            // 「（仮マップ）瑠璃城14」
    DUNGEON_WITCH_CORRIDOR = 63,            // 「魔女の回廊」
    DUNGEON_ARIEL_TAVERN_9 = 64,            // 「アリエルの酒場9（闘技場トリガー）」
    DUNGEON_ARIEL_TAVERN_10_TEMP = 65,      // 「（仮マップ）アリエルの酒場10」
    DUNGEON_QUARK_GRAVE = 66,               // 「クォークの墓」
    DUNGEON_TRIALS_TASHA = 67,              // 「試練のダンジョン・タシャ戦」
    DUNGEON_NORTH_GATE_SQUARE = 68,         // 「北門広場（イベント専用）」
    DUNGEON_STAR_TOWER_ENDING = 69,         // 「星見の塔（ED）」
    DUNGEON_BANDIT_STOREHOUSE_SLUICE = 71,  // 「盗賊団の蔵　水門より侵入」
    DUNGEON_TEST = 999                      // 「テストマップ」
};

// Motions that a map needs, the line of map_motion_table.csv. The name is in LastWorld_tools.rso, whose debug symbols
// have it directly behind MapIDTable; the size of its record says that it has one member.
struct MapMotionTable {
    MapMotionTable() : mFlags(0) {}

    unsigned int mFlags;  // +0x00, MapIDTable::MOTION_FLAG_
};

// Record of map_id_table_xx.u16, map_motion_table.csv and map_chara_list.csv, sizeof 0xCC.
// Constructor 0x802174E8, parsers 0x80216CD0 and 0x802174F4. The names of the members are descriptive.
struct MapIDTable {
    MapIDTable() {}
    // Bits of MapMotionTable::mFlags, translations of the column titles of map_motion_table.csv.
    enum {
        MOTION_FLAG_CLIFFHANGER = 0x1,          // 「クリフハンガー」
        MOTION_FLAG_PRY_DOOR = 0x2,             // 「扉こじ開け」
        MOTION_FLAG_COFFIN = 0x4,               // 「棺から出てくる」
        MOTION_FLAG_BAT = 0x8,                  // 「コウモリ」
        MOTION_FLAG_WALL_MOVE = 0x10,           // 「壁移動」
        MOTION_FLAG_CRAWL = 0x20,               // 「四つん這い」
        MOTION_FLAG_BLACK_SKELETON = 0x40,      // 「黒スケルトン」
        MOTION_FLAG_WAR_LION = 0x80,            // 「ウォーライオン」
        MOTION_FLAG_UNDERGROUND_QUEEN = 0x100,  // 「地底の女王」
        MOTION_FLAG_FOREST_SPIDER = 0x200,      // 「神秘の森クモ」
        MOTION_FLAG_JILL = 0x400,               // 「ジル」
        MOTION_FLAG_COCOON_DEMON = 0x800,       // 「繭の魔神」
        MOTION_FLAG_LAST_ZANGURG = 0x1000,      // 「ラストザングルグ」
        MOTION_FLAG_LAST_QUARK = 0x2000         // 「ラストクォーク」
    };

    const char* mFileName;     // +0x00
    wchar_t mName[0x20];       // +0x04
    int mMapType;              // +0x44, letters of mFileName: 0 "wd", 1 "tw", 2 "dg", 3 "mp" (db::GetMapIdFromName)
    int mMapNo;                // +0x48, first number of mFileName
    int mSubNo;                // +0x4C, second number of mFileName
    int mChapter;              // +0x50, column 「Chapter」, never read
    int mMemberMax;                // +0x54, column 「再訪メンバー数」 of map_id_table_xx.u16
    int mReflectScale;                // +0x58, column 「反射」 of map_id_table_xx.u16
    char* mCameraFile;              // +0x5C, column 「カメラ」 of map_id_table_xx.u16
    char* mAmbientCameraFile;              // +0x60, column 「環境カメラモーション」 of map_id_table_xx.u16
    float mAmbientCameraRate;              // +0x64, column 「環境カメラ適用率」 of map_id_table_xx.u16
    char* mSoundBank;              // +0x68, column 「SEバンク」 of map_id_table_xx.u16
    char* mEfpName;            // +0x6C, column 「環境キャラエフェクト」, ColliAttrManager loads it
    char* mTextureName;              // +0x70, column 「マップ絵」 of map_id_table_xx.u16
    int mAttrIds[16];          // +0x74, column 「colliAttr1」 to 「colliAttr16」, for ColliAttrManager::LoadAttr
    MapMotionTable mMotionTable;  // +0xB4
    int* mCharaIds;               // +0xB8, numbers from map_chara_list.csv, ended by -1; 0 if there is no line
    int mLevelAdd;                // +0xBC, column 「ランクオフセット」 of map_sub_id_table.csv
    int mRevisitLevelAdd;          // +0xC0, column 「再訪ランクオフセット」 of map_sub_id_table.csv
    float mRevisitLevelRate;       // +0xC4, column 「再訪ランク倍率」 of map_sub_id_table.csv
    int mRevisitShownLevel;    // +0xC8, column 「再訪表示難易度」, the map of the menu shows it
};

// Record of chapter_list.csv, sizeof 0x64. Constructor 0x802085B4, parser 0x80208144. The names of the members are
// descriptive.
struct ChapterTable {
    ChapterTable()
        : mChapter(0), mMapType(-1), mMapNo(0), mSubNo(0), mLevel(0), mAddLevel(0), mPrev(0), mNext(0) {}

    int mAct;             // +0x00, column 「Act」, first column, never read
    int mChapter;         // +0x04, column 「チャプター」, second column, ascending
    int mMapType;         // +0x08
    int mMapNo;           // +0x0C
    int mSubNo;           // +0x10
    char mName[0x40];     // +0x14, "debug" in the first record
    int mLevel;           // +0x54, column 「想定ＬＶ」 of chapter_list.csv
    int mAddLevel;        // +0x58, column 「敵ＲＫオフセット」 of chapter_list.csv
    ChapterTable* mPrev;  // +0x5C
    ChapterTable* mNext;  // +0x60
};

// Splits a map name like "wd000_00".
int GetMapIdFromName(const char* name, int& mapType, int& mapNo, int& subNo);  // 0x80216AFC
MapIDTable* GetMapIdTableFromId(int mapType, int mapNo, int subNo);      // 0x8021771C, 0 if there is none

// 0x802085E0, the first record if there is none
const ChapterTable* GetChapterTable(int mapType, int mapNo);
const ChapterTable* GetChapterTableInSubId(int mapType, int mapNo, int subNo); // 0x80208634
const ChapterTable* GetChapterTableByChapter(int chapter);                     // 0x80208694
const ChapterTable* GetChapterTableByIndex(int index);                         // 0x80208714, 0 if there is none
int GetChapterTableSize();                                                     // 0x80208740

int GetMotionIdFromMotionName(const char* name);                               // 0x802180A8, -1 if there is none

}  // namespace db

void LoadChapterTable();  // 0x80208144, name descriptive: reads /boot/chapter_list.csv
// 0x8020805C, name descriptive: splits a map name like "dg000_00"
void ParseMapName(const char* name, int* mapType, int* mapNo, int* subNo);
// 0x80216CD0, name descriptive: reads /boot/map_id_table_xx.u16 and the other tables of the maps
void LoadMapIdTable();
void LoadMapCharaList();  // 0x802174F4, name descriptive: reads /boot/map_chara_list.csv

#endif  // DB_MAPTABLE_H
