#include "db/CharaParam.h"

#include <stdlib.h>
#include <string.h>
#include <std/basic_string.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Loader.h"
#include "atn/StringUtil.h"

// Reads /boot/ai_table.csv (0x80204958). The file name is descriptive.
static const char* const sFileName = "/boot/ai_table.csv";

static db::AITable* sAITables;
static unsigned int sAITableNum;

// Value of db::AITable::mCategory, inlined in LoadAITable. The name is descriptive.
int GetCategory(const char* name) {
    if (strncmp(name, "np", 2) == 0) {
        return 1;
    }
    if (strncmp(name, "em", 2) == 0) {
        return 2;
    }
    if (strncmp(name, "fr", 2) == 0) {
        return 3;
    }
    if (strncmp(name, "pc", 2) == 0) {
        return 3;
    }
    return strncmp(name, "gn", 2) != 0 ? -1 : 5;
}

// Value of db::AITable::mNumber: all digits without the "_". Inlined in LoadAITable. The name is descriptive.
int GetNumber(const char* name) {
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

void LoadAITable() {
    int size = 0;
    char* data = atn::Loader::sInstance->ReadFile(sFileName, &size, 0x20);
    atn::Csv csv(data, size);
    int num = 0;
    while (csv.NextLine()) {
        if (strcmp(csv.GetNextCell(), "") == 0 && strcmp(csv.GetNextCell(), "") != 0) {
            num++;
        }
    }
    sAITables = new (MEMORY_TAG_3, "", "", 0) db::AITable[num];
    sAITableNum = num;

    csv.SetData(data, size);
    int index = 0;
    while (csv.NextLine()) {
        if (strcmp(csv.GetNextCell(), "") != 0) {
            continue;
        }
        const char* name = csv.GetNextCell();
        if (strlen(name) < 3) {
            continue;
        }
        db::AITable& table = sAITables[index];
        table.mCategory = GetCategory(name);
        if (table.mCategory >= 0) {
            table.mNumber = GetNumber(name);
            strncpy(table.mName, csv.GetNextCell(), sizeof(table.mName));
            csv.GetNextCell();
            table.mNoticeBattleRange = atn::atof(csv.GetNextCell());
            table.mBattleModeRange = atn::atof(csv.GetNextCell());
            table.mBattleMoveRange = atn::atof(csv.GetNextCell());
            table.mBattleMoveRange1 = atn::atof(csv.GetNextCell());
            table.mBattleMoveRange2 = atn::atof(csv.GetNextCell());
            table.mBattleMoveWaitMean = atoi(csv.GetNextCell());
            table.mBattleMoveWaitWidth = atoi(csv.GetNextCell());
            table.mHideFrameMean = atoi(csv.GetNextCell());
            table.mHideFrameWidth = atoi(csv.GetNextCell());
            table.mSightRange = atn::atof(csv.GetNextCell());
            table.mSightAngle = atn::atof(csv.GetNextCell());
            table.mAimTime = atn::atof(csv.GetNextCell());
            table.mNearRange = atn::atof(csv.GetNextCell());
            table.mMiddleRange = atn::atof(csv.GetNextCell());
            table.mFarRange = atn::atof(csv.GetNextCell());
            for (int i = 0; i < 9; i++) {
                table.mParams[i] = atn::atof(csv.GetNextCell());
            }
            table.mJob = atoi(csv.GetNextCell());
            table.mTargetType = atoi(csv.GetNextCell());
        } else {
            strncpy(table.mName, name, sizeof(table.mName));
        }
        index++;
    }
    atn::Loader::sInstance->FreeFile(data);
}

const db::AITable* FindAITable(int category, int number) {
    if (category == 0) {
        category = 3;
    }
    for (unsigned int i = 0; i < sAITableNum; i++) {
        const db::AITable* table = &sAITables[i];
        if (table->mCategory == category && table->mNumber == number) {
            return table;
        }
    }
    return 0;
}
