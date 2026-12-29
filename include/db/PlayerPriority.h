#pragma once
#ifndef DB_PLAYERPRIORITY_H
#define DB_PLAYERPRIORITY_H

// Order in which the equipment of a player type is chosen, sizeof 0xF4. The first entry
// with a difference decides. The names are descriptive.
struct PlayerPriority {
    // sizeof 8
    struct Entry {
        // Values of mType, 1 to 5 from the texts in db/PlayerPriority.cpp, the others descriptive.
        enum {
            TYPE_END = 0,
            TYPE_ATK = 1,
            TYPE_DEF = 2,
            TYPE_MATK = 3,
            TYPE_MDEF = 4,
            TYPE_AGI = 5,
            TYPE_SP = 6     // mNumber is a db::wp::SP::mType
        };
        int mType;    // +0x00
        int mNumber;  // +0x04, only for TYPE_SP
    };

    int mPlayerType;     // +0x00
    Entry mEntries[30];  // +0x04
};

// 0x802189EC, name descriptive: reads /boot/player_weapon_priority.csv and player_protector_priority.csv
void LoadPlayerPriority();
const PlayerPriority* GetProtectorPriority(int playerType);  // 0x80218BB4, name descriptive: for the armor
const PlayerPriority* GetWeaponPriority(int playerType);  // 0x80218BC4, name descriptive

#endif  // DB_PLAYERPRIORITY_H
