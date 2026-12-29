#pragma once
#ifndef DB_MAPLINK_H
#define DB_MAPLINK_H

namespace db {

// The places of the map screen: where they lead to, how they are shown and their names. All names are descriptive.

// Numbers of the places of the map menu, maplink_name_xx.u16, that the code itself uses. The names translate the
// titles.
enum {
    PLACE_ARIEL_TAVERN = 201,         // 「アリエルの酒場」
    PLACE_ARENA = 203,                // 「闘技場」
    PLACE_CENTRAL_SQUARE = 205,       // 「中央広場」
    PLACE_SARMANDLE_TAVERN = 208,     // 「酒場サルマンドル」
    PLACE_CANNON_CONTROL_ROOM = 310,  // 「砲台管制室」
    PLACE_LIVING_AREA = 312,          // 「生活エリア」
    PLACE_TOWER_OF_TRIALS = 314,      // 「試練の塔」
    PLACE_GURG_SHIP = 403,            // 「グルグ船」
    PLACE_TO_GURG_SHIP = 504,         // 「グルグ船へ……」
    PLACE_TRISTA_SHIP = 630           // 「トリスタ船」
};

// Cell of /boot/maplink_jump.csv, like "wd000_00:1", sizeof 8. Constructor 0x80216488.
struct MapLinkJump {
    MapLinkJump() : mMapType(0), mMapNo(0), mSubNo(0), mPoint(0) {}
    bool operator==(const MapLinkJump& other) const {
        return mMapType == other.mMapType && mMapNo == other.mMapNo && mSubNo == other.mSubNo && mPoint == other.mPoint;
    }

    unsigned char mMapType;  // +0x00
    unsigned char mMapNo;    // +0x01
    unsigned char mSubNo;    // +0x02
    int mPoint;              // +0x04
};

// Cell of /boot/maplink_disp.csv, sizeof 2. Constructor 0x802164E8.
struct MapLinkDisp {
    MapLinkDisp() : mState(0), mIsBold(0) {}
    bool operator==(const MapLinkDisp& other) const { return mState == other.mState && mIsBold == other.mIsBold; }

    char mState;                // +0x00
    unsigned char mIsBold : 1;  // +0x01, the cell contains "bold"
};

}  // namespace db

// 0x802150F0, name descriptive: reads the three files
void LoadMapLink();
// 0x80216544, name descriptive: where a place leads to
const db::MapLinkJump* GetMapLinkJump(int id, int chapter, int flag);
const db::MapLinkDisp* GetMapLinkDisp(int id, int chapter, int flag);  // 0x80216700, name descriptive: state of a place
const wchar_t* GetMapLinkName(int id);                                 // 0x802168BC, name descriptive: name of a place
// 0x80216908, name descriptive: column 「枠タイプID」, 0 to 4, frame of the name
int GetMapLinkFrameType(int id);
// 0x80216954, name descriptive: number of a place
int GetMapLinkId(int index);
int GetMapLinkNum();                                                   // 0x80216988, name descriptive: number of places

#endif  // DB_MAPLINK_H
