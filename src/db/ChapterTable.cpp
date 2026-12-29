#include "db/MapTable.h"
#include "MapTask.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Loader.h"

// Reads /boot/chapter_list.csv (0x80208144). The file name is descriptive.
static const char* const sFileName = "/boot/chapter_list.csv";

static db::ChapterTable* sChapters;
static int sChapterNum;

// Splits a map name: "dgNNN_NN" of a dungeon or "twNN" of a town.
void ParseMapName(const char* name, int* mapType, int* mapNo, int* subNo) {
    if (name == 0 || strlen(name) < 2 || mapType == 0 || mapNo == 0 || subNo == 0) {
        return;
    }
    *mapType = 7;
    *mapNo = 0;
    *subNo = 0;
    if (strncmp(name, "dg", 2) == 0) {
        *mapType = MapTask::MAP_TYPE_DUNGEON;
        *mapNo = atoi(name + 2);
        *subNo = atoi(name + 6);
    } else if (strncmp(name, "tw", 2) == 0) {
        *mapType = MapTask::MAP_TYPE_TOWN;
        *mapNo = atoi(name + 2);
    }
}

void LoadChapterTable() {
    if (sChapters != 0) {
        return;
    }
    int size;
    char* data = atn::Loader::sInstance->ReadFile(sFileName, &size, 0x20);
    atn::Csv csv(data, size);
    for (int i = 0; i < 7; i++) {
        csv.NextLine();
    }
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && cell[0] != '#' && strcmp(cell, "") == 0 && strcmp(csv.GetNextCell(), "") != 0) {
            csv.GetNextCell();
            csv.GetNextCell();
            csv.GetNextCell();
            if (atoi(csv.GetNextCell()) > 0) {
                sChapterNum++;
            }
        }
    } while (csv.NextLine());

    sChapterNum++;
    sChapters = new (MEMORY_TAG_1, "", "", 0) db::ChapterTable[sChapterNum];
    db::ChapterTable& debug = sChapters[0];
    debug.mAct = 0;
    debug.mChapter = 0;
    debug.mMapType = MapTask::MAP_TYPE_WORLD;
    debug.mMapNo = 0;
    debug.mSubNo = 0;
    sprintf(debug.mName, "debug");
    debug.mLevel = 0x14;
    debug.mAddLevel = 0x10;

    csv.SetData(data, size);
    for (int i = 0; i < 7; i++) {
        csv.NextLine();
    }
    int index = 1;
    do {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && cell[0] != '#' && strcmp(cell, "") == 0 && strcmp(csv.GetNextCell(), "") != 0) {
            db::ChapterTable table;
            table.mAct = atoi(csv.GetCurrentCell());
            table.mChapter = atoi(csv.GetNextCell());
            ParseMapName(csv.GetNextCell(), &table.mMapType, &table.mMapNo, &table.mSubNo);
            strncpy(table.mName, csv.GetNextCell(), sizeof(table.mName));
            table.mLevel = atoi(csv.GetNextCell());
            table.mAddLevel = atoi(csv.GetNextCell());
            if (table.mLevel > 0) {
                sChapters[index] = table;
                index++;
            }
        }
    } while (csv.NextLine());
    atn::Loader::sInstance->FreeFile(data);

    for (int i = 1; i < sChapterNum; i++) {
        db::ChapterTable& table = sChapters[i];
        if (i > 1) {
            table.mPrev = &sChapters[i - 1];
        }
        if (i < sChapterNum - 1) {
            table.mNext = &sChapters[i + 1];
        }
    }
}

namespace db {

const ChapterTable* GetChapterTable(int mapType, int mapNo) {
    for (int i = 0; i < sChapterNum; i++) {
        const ChapterTable& table = sChapters[i];
        if (table.mMapType == mapType && table.mMapNo == mapNo) {
            return &sChapters[i];
        }
    }
    return sChapters;
}

const db::ChapterTable* GetChapterTableInSubId(int mapType, int mapNo, int subNo) {
    for (int i = 0; i < sChapterNum; i++) {
        const db::ChapterTable& table = sChapters[i];
        if (table.mMapType == mapType && table.mMapNo == mapNo && table.mSubNo == subNo) {
            return &sChapters[i];
        }
    }
    return sChapters;
}

const db::ChapterTable* GetChapterTableByChapter(int chapter) {
    const db::ChapterTable* last = &sChapters[sChapterNum - 1];
    int firstChapter = sChapters->mChapter;
    int lastChapter = last->mChapter;
    if (chapter <= firstChapter) {
        return sChapters;
    }
    if (lastChapter <= chapter) {
        return last;
    }
    for (int i = 1; i < sChapterNum; i++) {
        if (sChapters[i].mChapter > chapter) {
            return &sChapters[i - 1];
        }
    }
    return sChapters;
}

const db::ChapterTable* GetChapterTableByIndex(int index) {
    if (index < 0 || sChapterNum <= index) {
        return 0;
    }
    return &sChapters[index];
}

int GetChapterTableSize() { return sChapterNum; }

}  // namespace db
