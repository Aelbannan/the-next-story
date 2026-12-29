#include "db/VoiceLength.h"

#include <stdlib.h>

#include "MemoryTag.h"
#include "atn/Crc.h"
#include "atn/Csv.h"
#include "atn/File.h"
#include "atn/Loader.h"
#include "atn/StringUtil.h"
#include "std/basic_string.h"

// Reads the lengths of the voices. The file name is descriptive.

static const char* const sFileName = "/boot/voice_length_table_xx.csv";

// sizeof 8, the name is descriptive.
struct VoiceLength {
    unsigned int mNameCrc;  // +0x00
    int mLength;            // +0x04
};

static VoiceLength* sTable;
static int sTableNum;

// The name is descriptive.
static inline const VoiceLength* FindVoiceLength(const char* name) {
    if (name == 0 || name[0] == '\0') {
        return 0;
    }
    unsigned int crc = atn::crc32(name);
    for (int i = 0; i < sTableNum; i++) {
        if (crc == sTable[i].mNameCrc) {
            return &sTable[i];
        }
    }
    return 0;
}

void LoadVoiceLength() {
    atn::Csv csv;
    if (sTable != 0) {
        return;
    }
    std::string path = sFileName;
    path = atn::GetSubLanguagePath(path);
    int size;
    char* data = atn::Loader::sInstance->ReadFile(path.c_str(), &size, 0x20);
    csv.SetData(data, size);
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && cell[0] != '#') {
            sTableNum++;
        }
    }
    sTable = new (MEMORY_TAG_12, "", "", 0) VoiceLength[sTableNum];

    csv.SetData(data, size);
    int index = 0;
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && cell[0] != '#') {
            VoiceLength* length = &sTable[index];
            length->mNameCrc = atn::crc32(csv.GetCurrentCell());
            csv.GetNextCell();
            csv.GetNextCell();
            length->mLength = atoi(csv.GetNextCell());
            index++;
        }
    }
    atn::Loader::sInstance->FreeFile(data);
}

int db::GetVoiceLength(const char* name) {
    const VoiceLength* length = FindVoiceLength(name);
    return length != 0 ? length->mLength : -1;
}
