#include "db/EventTable.h"

#include <stdlib.h>
#include <string.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/File.h"
#include "atn/StringUtil.h"

// Reads the list of the events. The file name is descriptive.

static const char* const sFileName = "/boot/event_id_table.csv";

namespace db {
namespace Event {

// The name is descriptive.
static inline int GetFadeType(const char* name) {
    if (strcmp(name, "CAPTURE") == 0) {
        return 1;
    }
    if (strcmp(name, "CAMERA") == 0) {
        return 2;
    }
    return strcmp(name, "TV") != 0 ? 0 : 3;
}

// The name is descriptive.
static inline int GetAutoLightFixType(const char* name) {
    if (strcmp(name, "CAMERA") == 0) {
        return 1;
    }
    return strcmp(name, "ADD") != 0 ? 0 : 2;
}

Table* Table::Instance() {
    static Table instance;
    return &instance;
}

void Table::Load() {
    unsigned int size = 0;
    char* data = atn::FileReadBuffer(sFileName, size, false);
    if (data == 0) {
        return;
    }
    atn::Csv csv;
    int count = 0;
    csv.SetData(data, size);
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] != '\0' && cell[0] != '#') {
            count++;
        }
    }

    mEntries.Create(count, MEMORY_TAG_4, "");

    int index = 0;
    Entry entry;
    csv.SetData(data, size);
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] == '\0' || cell[0] == '#') {
            continue;
        }
        entry.mId = atoi(cell);
        csv.GetNextCell();
        entry.mName = csv.GetNextCell();
        entry.mStartType = GetFadeType(csv.GetNextCell());
        entry.mEndType = GetFadeType(csv.GetNextCell());
        entry.mFlags = 0;
        entry.mFlags |= atoi(csv.GetNextCell()) != 0 ? Entry::FLAG_PLAYER_FRIEND_OFF : 0;
        entry.mFlags |= atoi(csv.GetNextCell()) != 0 ? Entry::FLAG_ENEMY_OFF : 0;
        entry.mFlags |= atoi(csv.GetNextCell()) != 0 ? Entry::FLAG_TPC_OFF : 0;
        entry.mFlags |= atoi(csv.GetNextCell()) != 0 ? Entry::FLAG_CROWD_OFF : 0;
        entry.mAutoLightFixType = GetAutoLightFixType(csv.GetNextCell());
        entry.mAutoLightFixRatio = atn::atof(csv.GetNextCell());
        entry.mKeyIntensity = strcmp(csv.GetNextCell(), "") == 0 ? 1.0f : atn::atof(csv.GetCurrentCell());
        entry.mAmbientIntensity = strcmp(csv.GetNextCell(), "") == 0 ? 1.0f : atn::atof(csv.GetCurrentCell());
        entry.mFlags |= atoi(csv.GetNextCell()) != 0 ? Entry::FLAG_PLAYER_STOP : 0;
        mEntries[index] = entry;
        index++;
    }
    atn::FileFreeBuffer(data, false);
}

Table::Entry* Table::GetEntryById(int id) {
    for (int i = 0; i < GetEntryNum(); i++) {
        if (id == GetEntry(i)->mId) {
            return GetEntry(i);
        }
    }
    return 0;
}

int Table::GetIdByFilename(const char* filename) {
    for (int i = 0; i < GetEntryNum(); i++) {
        if (strstr(filename, GetEntry(i)->mName.c_str()) != 0) {
            return GetEntry(i)->mId;
        }
    }
    return -1;
}

// Removed by the linker. Reconstructed from the texts of std::string at 0x8073F8A7, which no other function here
// brings. The name and the parameter are in LastWorld_tools.rso, whose callers read mAutoLightFixType to
// mAmbientIntensity from the result or get 0. The body is not proven: it is the test of the function above, the texts
// ask for a std::string made from characters.
Table::Entry* Table::GetEntryByFilename(const std::string& filename) {
    for (int i = 0; i < GetEntryNum(); i++) {
        std::string name(GetEntry(i)->mName.c_str());
        if (filename.find(name) != std::string::npos) {
            return GetEntry(i);
        }
    }
    return 0;
}

}  // namespace Event
}  // namespace db
