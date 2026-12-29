#pragma once
#ifndef DB_EVENTTABLE_H
#define DB_EVENTTABLE_H

#include "atn/SimpleArray.h"
#include "atn/static_string.h"
#include "std/basic_string.h"

namespace db {

// Ids of the events that the code treats in a special way, event_id_table.csv. The names translate the titles; mv01 and
// the like are movies.
enum {
    EVENT_MOVIE_1 = 405,              // 「mv01」
    EVENT_RETURN_TO_ABYSS = 413,      // 「深淵への回帰」, the last one of the demo version
    EVENT_MOVIE_6 = 507,              // 「mv06」
    EVENT_MERCENARY_TRADE = 804,      // 「傭兵稼業」
    EVENT_WAR_LION_END = 1248,        // 「ウォーライオンの最後」
    EVENT_MEET_TASHA = 1316,          // 「タシャと合流」
    EVENT_JILL_ASKS_ON = 1421,        // 「ジル更に追及」
    EVENT_LIFE_ON_THE_BLADE = 1508,   // 「刃の上を歩く人生」
    EVENT_MOVIE_4 = 1510,             // 「mv04」
    EVENT_ELZA_WAKES_UP = 1511,       // 「エルザ起床」
    EVENT_CONTROL_REALM = 2004,       // 「操りの領域」
    EVENT_ELZA_ROOM_2 = 2113,         // 「エルザの自室からパート２」
    EVENT_GURG_CASTLE = 3207,         // 「グルグ城」
    EVENT_ELZA_DEPRESSED = 3303,      // 「落ち込むエルザ」
    EVENT_LEAD_FRIENDS = 3604,        // 「仲間を導く」
    EVENT_SEIREN_TRAPPED = 3609,      // 「セイレン出てこれない」
    EVENT_JOIN_TALK = 3781,           // 「合流会話」
    EVENT_LAST_COMBO = 4021,          // 「ラストコンボ」
    EVENT_SONG = 4803,                // 「歌」
    EVENT_EMBRACE = 5403,             // 「抱きしめる」
    EVENT_STAFF_ROLL = 5406,          // 「スタッフロール」
    EVENT_SHIP_MOVIE = 5407,          // 「船RTMV」
    EVENT_DAY_TOWN_NARRATION = 9007,  // 「昼の町ナレーション」
    EVENT_LANDMARK_FIRST = 9101,      // 「ランドマーク紹介（教会）」
    EVENT_LANDMARK_FOUNTAIN = 9105,   // 「ランドマーク紹介（噴水広場（仮））」
    EVENT_LANDMARK_LAST = 9106,       // 「ランドマーク紹介（職人通り）」
    EVENT_FIND_PICKPOCKET = 9201,     // 「スリの青年発見」
    EVENT_ROBE_MAN = 9203,            // 「ローブの男＠噴水広場」
    EVENT_TOWN_REBUILT = 9901,        // 「街復興」
    EVENT_KANAN_SONG = 9998           // 「カナンの歌声（キャラオフ）」
};

namespace Event {

// Record of /boot/event_id_table.csv, sizeof 0x60. Constructor 0x8020F710.
// db::Event::Table::Entry is a name from LastWorld_tools.rso.
class Table {
public:
    struct Entry {
        // Values of mStartType. Also mEndType. Names from the words of the columns.
        enum {
            FADE_CAPTURE = 1,  // waits until the picture is dark; mEndType: cuts back to the player
            FADE_CAMERA = 2,   // from the current camera; mEndType: moves the camera
            FADE_TV = 3        // waits like FADE_CAPTURE
        };
        // Bits of mFlags: who is frozen during the event. The names are the titles of the columns of
        // event_id_table.csv, FLAG_PLAYER_STOP is a translation.
        enum {
            FLAG_PLAYER_FRIEND_OFF = 1,  // column 「Player&Friend OFF」
            FLAG_ENEMY_OFF = 2,          // column 「Enemy OFF」
            FLAG_TPC_OFF = 4,            // column 「TPC OFF」
            FLAG_CROWD_OFF = 8,          // column 「Crowd OFF」
            FLAG_PLAYER_STOP = 0x10      // column 「プレイヤー停止」: locked until the event begins
        };
        int mId;                              // +0x00, column 1
        atn::static_string<64, char> mName;   // +0x04, column 「#データベース」, column 3
        // The names below are descriptive.
        int mStartType;                       // +0x44, column 「#Startフェード」 of event_id_table.csv
        int mEndType;  // +0x48, column 「#Endフェード」, the same words, FADE_
        unsigned int mFlags;                  // +0x4C, bit flags of columns 6 to 9 and 14
        // For Event::Manager::mAutoLightFix (0x803A11D8).
        int mAutoLightFixType;                // +0x50, column 「#自動ライト タイプ」, 1 "CAMERA", 2 "ADD", 0 all others
        float mAutoLightFixRatio;             // +0x54, column 「#自動ライトparam」 of event_id_table.csv
        float mKeyIntensity;                  // +0x58, column 「keyライト強度」, 1.0 for an empty cell
        float mAmbientIntensity;              // +0x5C, column 「amb強度」, the same
    };

    static Table* Instance();                     // 0x8020F130, destructor 0x8020F1D0
    void Load();                                  // 0x8020F248, the name is descriptive
    int GetEntryNum() const { return mEntries.size(); }        // inlined in 0x8020F75C, the name is descriptive
    Entry* GetEntry(int index) { return &mEntries[index]; }    // the same
    Entry* GetEntryById(int id);                  // 0x8020F71C
    int GetIdByFilename(const char* filename);    // 0x8020F75C, -1 if there is none; the name is descriptive
    // Removed by the linker, the name is in LastWorld_tools.rso. 0 if there is none.
    Entry* GetEntryByFilename(const std::string& filename);

private:
    atn::SimpleArray<Entry> mEntries;  // +0x00
};

}  // namespace Event
}  // namespace db

#endif  // DB_EVENTTABLE_H
