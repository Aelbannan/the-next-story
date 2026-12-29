#pragma once
#ifndef DB_MAPENVSE_H
#define DB_MAPENVSE_H

#include "atn/SimpleVector.h"
#include "atn/static_string.h"

namespace db {

// Record of /boot/map_envse_table.csv, sizeof 0x18. Constructor 0x80214BF4, destructor 0x80214E24. The names MapEnvSe
// and Sound are descriptive.
struct MapEnvSe {
    struct Sound {
        Sound() : mNo(0), mSoundId(0) {}

        int mNo;                // +0x00
        unsigned int mSoundId;  // +0x04
    };

    MapEnvSe() : mMapType(-1), mMapNo(0), mSubNo(0), mSounds(2) {}

    int mMapType;                      // +0x00
    int mMapNo;                        // +0x04
    int mSubNo;                        // +0x08
    atn::SimpleVector<Sound> mSounds;  // +0x0C
};

// Record of /boot/loading_envse_table.csv, sizeof 0x14. Constructor 0x80214E14, destructor 0x80214E94. The name comes
// from LastWorld_tools.rso.
struct LoadingEnvSe {
    LoadingEnvSe() : mSoundId(0) {}

    unsigned int mSoundId;               // +0x00
    atn::static_string<16, char> mName;  // +0x04, name of the sound without its first nine letters
};

}  // namespace db

void LoadMapEnvSe();  // 0x802144A8, name descriptive: reads both files
const db::LoadingEnvSe* GetLoadingEnvSe(int mapType, int mapNo, int subNo, int no);  // 0x80214ED4, name descriptive
// 0x80214F38, name descriptive: 0 if there is none
const db::LoadingEnvSe* GetLoadingEnvSeBySoundId(unsigned int soundId);
// 0x80214F80, name descriptive: sound of the map, the first one by default
unsigned int GetMapEnvSeSoundId(int mapType, int mapNo, int subNo, int no);
// 0x80215018, name descriptive: name of the group; 0 without a name
int GetLoadingEnvSeGroupName(const db::LoadingEnvSe* se, char* dest);
// 0x80215084, name descriptive: name of the sound; 0 without a name
int GetLoadingEnvSeName(const db::LoadingEnvSe* se, char* dest);

#endif  // DB_MAPENVSE_H
