#include "db/VoiceTable.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "MemoryTag.h"
#include "atn/Crc.h"
#include "atn/Csv.h"
#include "atn/Loader.h"
#include "atn/SimpleVector.h"
#include "std/basic_string.h"
#include "std/map.h"

// Reads /boot/voice_table.csv. The file name is descriptive.

static const char* const sFileName = "/boot/voice_table.csv";

static db::VoiceTable* sVoiceTables;
static int sVoiceTableNum;
static char* sVoiceBuffer;

// Number in the name of a character: all digits without the "_". Inlined in LoadVoiceTable and GetVoiceTable,
// the name is descriptive.
static inline int GetNumber(const char* name) {
    if (name == 0 || strlen(name) <= 2) {
        return -1;
    }
    std::string text(name + 2);
    while (true) {
        std::string::size_type position = text.find("_");
        if (position == std::string::npos) {
            break;
        }
        text.erase(position, 1);
    }
    return atoi(text.c_str());
}

void LoadVoiceTable() {
    int offset;
    char* text;
    char* voice;
    int textSize = 0;
    atn::Csv csv;
    if (sVoiceTables != 0) {
        return;
    }
    int size;
    char* data = atn::Loader::sInstance->ReadFile(sFileName, &size, 0x20);
    atn::SimpleVector<unsigned int> crcs;
    std::map<unsigned int, char*> texts;
    csv.SetData(data, size);
    while (csv.NextLine()) {
        char* cell = csv.GetNextCell();
        if (cell[0] != ';' && cell[0] != '#' && strcmp(cell, "") == 0) {
            if (strcmp(csv.GetNextCell(), "") != 0) {
                for (int i = 0; i < db::VoiceTable::VOICE_NUM; i++) {
                    text = csv.GetNextCell();
                    bool found = false;
                    for (unsigned int j = 0; j < crcs.size(); j++) {
                        if (crcs[j] == atn::crc32(text)) {
                            found = true;
                            break;
                        }
                    }
                    if (!found) {
                        textSize += strlen(text) + 1;
                    }
                }
                sVoiceTableNum++;
            }
        }
    }

    sVoiceTables = new (MEMORY_TAG_1, "", "", 0) db::VoiceTable[sVoiceTableNum];
    sVoiceBuffer = new (MEMORY_TAG_1, "", "", 0) char[textSize];

    offset = 0;
    csv.SetData(data, size);
    int index = 0;
    while (csv.NextLine()) {
        char* cell = csv.GetNextCell();
        if (cell[0] == ';' || cell[0] == '#' || strcmp(cell, "") != 0) {
            continue;
        }
        char* name = csv.GetNextCell();
        if (strcmp(name, "") == 0) {
            continue;
        }
        db::VoiceTable* table = &sVoiceTables[index];
        table->mId = GetNumber(name);
        csv.GetNextCell();
        for (int i = 0; i < db::VoiceTable::VOICE_NUM; i++) {
            voice = csv.GetNextCell();
            unsigned int crc = atn::crc32(voice);
            std::map<unsigned int, char*>::iterator it = texts.find(crc);
            if (it == texts.end()) {
                sprintf(&sVoiceBuffer[offset], "%s\0", voice);
                table->mVoices[i].mText = &sVoiceBuffer[offset];
                it = texts.insert(std::pair<const unsigned int, char*>(crc, &sVoiceBuffer[offset])).first;
                offset += strlen(voice) + 1;
            } else {
                table->mVoices[i].mText = it->second;
            }
        }
        for (int i = 0; i < db::VoiceTable::MESSAGE_NUM; i++) {
            table->mMessageIds[i] = atoi(csv.GetNextCell());
        }
        index++;
    }
    atn::Loader::sInstance->FreeFile(data);
}

const db::VoiceTable* GetVoiceTable(const char* name) {
    int number = GetNumber(name);
    for (int i = 0; i < sVoiceTableNum; i++) {
        if (number == sVoiceTables[i].mId) {
            return &sVoiceTables[i];
        }
    }
    return 0;
}

// Voices that follow each other are variants of one line.
const char* db::VoiceTable::GetVoiceName(int voice) const {
    if (voice < 0 || VOICE_NUM <= voice) {
        return 0;
    }
    switch (voice) {
    case VOICE_ATTACK_1:
    case VOICE_ATTACK_2:
        voice = rand() % 2;
        break;
    case VOICE_STRONG_ATTACK_1:
    case VOICE_STRONG_ATTACK_2:
    case VOICE_STRONG_ATTACK_3:
    case VOICE_STRONG_ATTACK_4:
        voice = rand() % 4 + VOICE_STRONG_ATTACK_1;
        break;
    case VOICE_DAMAGE_1:
    case VOICE_DAMAGE_2:
        voice = rand() % 2 + VOICE_DAMAGE_1;
        break;
    case VOICE_DOWN_1:
    case VOICE_DOWN_2:
        voice = rand() % 2 + VOICE_DOWN_1;
        break;
    case VOICE_DEATH_1:
    case VOICE_DEATH_2:
        voice = rand() % 2 + VOICE_DEATH_1;
        break;
    case VOICE_STEP_1:
    case VOICE_STEP_2:
        voice = rand() % 2 + VOICE_STEP_1;
        break;
    case VOICE_OTTOTTO_1:
    case VOICE_OTTOTTO_2:
        voice = rand() % 2 + VOICE_OTTOTTO_1;
        break;
    case VOICE_CHANT_START_1:
    case VOICE_CHANT_START_2:
    case VOICE_CHANT_START_3:
    case VOICE_CHANT_START_4:
        voice = rand() % 4 + VOICE_CHANT_START_1;
        break;
    case VOICE_MAGIC_SHOT_1:
    case VOICE_MAGIC_SHOT_2:
        voice = rand() % 2 + VOICE_MAGIC_SHOT_1;
        break;
    case VOICE_ENEMY_DEFEATED_1:
    case VOICE_ENEMY_DEFEATED_2:
        voice = rand() % 2 + VOICE_ENEMY_DEFEATED_1;
        break;
    case VOICE_ENEMY_SUPPORT_MAGIC_1:
    case VOICE_ENEMY_SUPPORT_MAGIC_2:
        voice = rand() % 2 + VOICE_ENEMY_SUPPORT_MAGIC_1;
        break;
    case VOICE_STRONG_SKILL_1:
    case VOICE_STRONG_SKILL_2:
    case VOICE_STRONG_SKILL_3:
    case VOICE_STRONG_SKILL_4:
        voice = rand() % 4 + VOICE_STRONG_SKILL_1;
        break;
    case VOICE_GAME_OVER_1:
    case VOICE_GAME_OVER_2:
        voice = rand() % 2 + VOICE_GAME_OVER_1;
        break;
    case VOICE_LEVEL_UP_1:
    case VOICE_LEVEL_UP_2:
        voice = rand() % 2 + VOICE_LEVEL_UP_1;
        break;
    }
    if (strlen(mVoices[voice].c_str()) == 0) {
        return 0;
    }
    return mVoices[voice].c_str();
}

int db::VoiceTable::GetMessageId(int index) const {
    if (index < 0 || MESSAGE_NUM <= index) {
        return 0;
    }
    return mMessageIds[index];
}
