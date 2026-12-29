#include "db/PlayerPriority.h"

#include <string.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Loader.h"
#include "atn/StringUtil.h"

// Reads the order in which equipment is chosen. The file name is descriptive.

static const char* const sProtectorFileName = "/boot/player_protector_priority.csv";
static const char* const sWeaponFileName = "/boot/player_weapon_priority.csv";

enum { NUM_PLAYER_TYPES = 7, NUM_ENTRIES = 30 };

static PlayerPriority* sProtectorPriorities;
static PlayerPriority* sWeaponPriorities;

void ReadPlayerPriority(atn::Csv* csv, PlayerPriority* priority) {  // 0x802188B4, name descriptive
    priority->mPlayerType = atn::atoi(csv->GetNextCell());
    const char* cell;
    for (int i = 0; i < NUM_ENTRIES; i++) {
        cell = csv->GetNextCell();
        if (cell[0] == '\0') {
            break;
        }
        if (strncmp(cell, "ATK", 3) == 0) {
            priority->mEntries[i].mType = PlayerPriority::Entry::TYPE_ATK;
        } else if (strncmp(cell, "DEF", 3) == 0) {
            priority->mEntries[i].mType = PlayerPriority::Entry::TYPE_DEF;
        } else if (strncmp(cell, "MATK", 4) == 0) {
            priority->mEntries[i].mType = PlayerPriority::Entry::TYPE_MATK;
        } else if (strncmp(cell, "MDEF", 4) == 0) {
            priority->mEntries[i].mType = PlayerPriority::Entry::TYPE_MDEF;
        } else if (strncmp(cell, "AGI", 3) == 0) {
            priority->mEntries[i].mType = PlayerPriority::Entry::TYPE_AGI;
        } else {
            int number = atn::atoi(cell);
            if (number > 0) {
                priority->mEntries[i].mType = PlayerPriority::Entry::TYPE_SP;
                priority->mEntries[i].mNumber = number;
            }
        }
    }
}

void LoadPlayerPriority() {
    atn::Csv csv;
    sProtectorPriorities = new (MEMORY_TAG_1, "", "", 0) PlayerPriority[NUM_PLAYER_TYPES];
    sWeaponPriorities = new (MEMORY_TAG_1, "", "", 0) PlayerPriority[NUM_PLAYER_TYPES];
    memset(sWeaponPriorities, 0, sizeof(PlayerPriority) * NUM_PLAYER_TYPES);
    memset(sProtectorPriorities, 0, sizeof(PlayerPriority) * NUM_PLAYER_TYPES);

    int size;
    char* data = atn::Loader::sInstance->ReadFile(sWeaponFileName, &size, 0x20);
    csv.SetData(data, size);
    for (int i = 0; csv.NextLine(); i++) {
        csv.GetNextCell();
        ReadPlayerPriority(&csv, &sWeaponPriorities[i]);
    }
    atn::Loader::sInstance->FreeFile(data);

    data = atn::Loader::sInstance->ReadFile(sProtectorFileName, &size, 0x20);
    csv.SetData(data, size);
    for (int i = 0; csv.NextLine(); i++) {
        csv.GetNextCell();
        ReadPlayerPriority(&csv, &sProtectorPriorities[i]);
    }
    atn::Loader::sInstance->FreeFile(data);
}

const PlayerPriority* GetProtectorPriority(int playerType) { return &sProtectorPriorities[playerType]; }

const PlayerPriority* GetWeaponPriority(int playerType) { return &sWeaponPriorities[playerType]; }
