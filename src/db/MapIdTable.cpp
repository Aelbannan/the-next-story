#include "db/MapTable.h"
#include "MapTask.h"

#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Font.h"
#include "atn/Loader.h"
#include "atn/StringUtil.h"
#include "db/CharaParam.h"

// Reads /boot/map_id_table_xx.u16, map_motion_table.csv, map_sub_id_table.csv (0x80216CD0) and
// map_chara_list.csv (0x802174F4). The file name is descriptive.
static const char* const sFileName = "/boot/map_id_table_xx.u16";
static const char* const sMotionFileName = "/boot/map_motion_table.csv";
static const char* const sCharaFileName = "/boot/map_chara_list.csv";
static const char* const sSubFileName = "/boot/map_sub_id_table.csv";

static db::MapIDTable* sMapIds;
static unsigned int sMapIdNum;
static int* sMapCharas;
static char* sMapIdText;

// Search by the file name, inlined in LoadMapIdTable and LoadMapCharaList. The name is descriptive.
static db::MapIDTable* FindMapId(const char* name) {
    db::MapIDTable* map = sMapIds;
    for (unsigned int i = 0; i < sMapIdNum; map++, i++) {
        if (strcmp(map->mFileName, name) == 0) {
            return map;
        }
    }
    return 0;
}

namespace db {

int GetMapIdFromName(const char* name, int& mapType, int& mapNo, int& subNo) {
    if (name == 0) {
        return 0;
    }
    char mapText[4] = {0};
    char subText[4] = {0};
    if (strncmp(name, "wd", 2) == 0) {
        mapType = MapTask::MAP_TYPE_WORLD;
        strncpy(mapText, name + 2, 3);
        strncpy(subText, name + 6, 2);
        mapNo = atn::atoi(mapText);
        subNo = atn::atoi(subText);
    } else if (strncmp(name, "tw", 2) == 0) {
        mapType = MapTask::MAP_TYPE_TOWN;
        strncpy(mapText, name + 2, 2);
        strncpy(subText, name + 5, 2);
        mapNo = atn::atoi(mapText);
        subNo = atn::atoi(subText);
    } else if (strncmp(name, "dg", 2) == 0) {
        mapType = MapTask::MAP_TYPE_DUNGEON;
        strncpy(mapText, name + 2, 3);
        strncpy(subText, name + 6, 2);
        mapNo = atn::atoi(mapText);
        subNo = atn::atoi(subText);
    } else if (strncmp(name, "mp", 2) == 0) {
        mapType = MapTask::MAP_TYPE_MP_COOP;
        strncpy(mapText, name + 2, 3);
        strncpy(subText, name + 6, 2);
        mapNo = atn::atoi(mapText);
        subNo = atn::atoi(subText);
    } else {
        mapType = MapTask::MAP_TYPE_DUNGEON;
        mapNo = 0;
        subNo = 0;
    }
    return 1;
}

}  // namespace db

void LoadMapIdTable() {
    int size = 0;
    char* data;
    int textSize = 0;
    data = atn::Loader::sInstance->ReadFile(sFileName, &size, 0x20);
    atn::CsvU csv((wchar_t*)data, size / sizeof(wchar_t));
    char text[0x40];
    while (csv.NextLine()) {
        if (wcscmp(csv.GetNextCell(), L"") != 0) {
            continue;
        }
        atn::Font::Order()->ConvertSjis(text, csv.GetNextCell(), 0x20);
        if (strcmp(text, "") == 0) {
            continue;
        }
        textSize += strlen(text) + 2;
        csv.GetNextCell();
        csv.GetNextCell();
        csv.GetNextCell();
        csv.GetNextCell();
        csv.GetNextCell();
        atn::Font::Order()->ConvertSjis(text, csv.GetNextCell(), 0x20);
        textSize += strlen(text) + 2;
        atn::Font::Order()->ConvertSjis(text, csv.GetNextCell(), 0x20);
        textSize += strlen(text) + 2;
        csv.GetNextCell();
        atn::Font::Order()->ConvertSjis(text, csv.GetNextCell(), 0x20);
        textSize += strlen(text) + 2;
        atn::Font::Order()->ConvertSjis(text, csv.GetNextCell(), 0x20);
        textSize += strlen(text) + 2;
        atn::Font::Order()->ConvertSjis(text, csv.GetNextCell(), 0x40);
        textSize += strlen(text) + 2;
        sMapIdNum++;
    }
    sMapIds = new (MEMORY_TAG_1, "", "", 0) db::MapIDTable[sMapIdNum];
    sMapIdText = new (MEMORY_TAG_3, "", "", 0) char[textSize];

    int position = 0;
    csv.SetData((wchar_t*)data, size / sizeof(wchar_t));
    int index = 0;
    while (csv.NextLine()) {
        if (wcscmp(csv.GetNextCell(), L"") != 0) {
            continue;
        }
        atn::Font::Order()->ConvertSjis(text, csv.GetNextCell(), 0x20);
        if (strcmp(text, "") == 0) {
            continue;
        }
        db::MapIDTable& map = sMapIds[index];
        position = ReadTextCell(&map.mFileName, text, sMapIdText, position);
        db::GetMapIdFromName(map.mFileName, map.mMapType, map.mMapNo, map.mSubNo);
        wcsncpy(map.mName, csv.GetNextCell(), 0x20);
        csv.GetNextCell();
        map.mChapter = atn::atoi(csv.GetNextCell());
        map.mMemberMax = atn::atoi(csv.GetNextCell());
        map.mReflectScale = atn::atoi(csv.GetNextCell());
        position = ReadSjisCell(&map.mCameraFile, csv.GetNextCell(), sMapIdText, position);
        position = ReadSjisCell(&map.mAmbientCameraFile, csv.GetNextCell(), sMapIdText, position);
        map.mAmbientCameraRate = atn::atof(csv.GetNextCell());
        position = ReadSjisCell(&map.mSoundBank, csv.GetNextCell(), sMapIdText, position);
        position = ReadSjisCell(&map.mEfpName, csv.GetNextCell(), sMapIdText, position);
        position = ReadSjisCell(&map.mTextureName, csv.GetNextCell(), sMapIdText, position);
        for (int i = 0; i < 16; i++) {
            map.mAttrIds[i] = atn::atoi(csv.GetNextCell());
        }
        map.mCharaIds = 0;
        map.mLevelAdd = 0;
        index++;
    }
    atn::Loader::sInstance->FreeFile(data);

    {
        data = atn::Loader::sInstance->ReadFile(sSubFileName, &size, 0x20);
        atn::Csv subCsv(data, size);
        while (subCsv.NextLine()) {
            if (strcmp(subCsv.GetNextCell(), "") != 0) {
                continue;
            }
            char name[0x20];
            strncpy(name, subCsv.GetNextCell(), sizeof(name));
            subCsv.GetNextCell();
            db::MapIDTable* map = FindMapId(name);
            if (map != 0) {
                map->mLevelAdd = atn::atoi(subCsv.GetNextCell());
                map->mRevisitLevelRate = atn::atof(subCsv.GetNextCell());
                map->mRevisitLevelAdd = atn::atoi(subCsv.GetNextCell());
                map->mRevisitShownLevel = atn::atoi(subCsv.GetNextCell());
            }
        }
        atn::Loader::sInstance->FreeFile(data);
    }

    {
        data = atn::Loader::sInstance->ReadFile(sMotionFileName, &size, 0x20);
        atn::Csv motionCsv(data, size);
        while (motionCsv.NextLine()) {
            const char* name = motionCsv.GetNextCell();
            if (strcmp(name, "") == 0) {
                continue;
            }
            int mapType;
            int mapNo;
            int subNo;
            db::GetMapIdFromName(name, mapType, mapNo, subNo);
            db::MapIDTable* map = db::GetMapIdTableFromId(mapType, mapNo, subNo);
            if (map != 0) {
                motionCsv.GetNextCell();
                for (int i = 0; i < 32; i++) {
                    if (motionCsv.GetNextCell()[0] == '1') {
                        map->mMotionTable.mFlags |= 1 << i;
                    }
                }
            }
        }
        atn::Loader::sInstance->FreeFile(data);
    }
    LoadMapCharaList();
}

void LoadMapCharaList() {
    int size = 0;
    char* data = atn::Loader::sInstance->ReadFile(sCharaFileName, &size, 0x20);
    atn::Csv csv(data, size);
    int num = 0;
    while (csv.NextLine()) {
        csv.GetNextCell();
        const char* cell = csv.GetNextCell();
        while ((int)strlen(cell) != 0) {
            num++;
            cell = csv.GetNextCell();
        }
        num++;
    }
    sMapCharas = new (MEMORY_TAG_1, "", "", 0) int[num];

    csv.SetData(data, size);
    int index = 0;
    while (csv.NextLine()) {
        db::MapIDTable* map = FindMapId(csv.GetNextCell());
        if (map == 0) {
            return;  // BUG: the file is not freed
        }
        map->mCharaIds = &sMapCharas[index];
        int count = 0;
        const char* cell = csv.GetNextCell();
        while ((int)strlen(cell) != 0) {
            map->mCharaIds[count++] = atoi(cell);
            cell = csv.GetNextCell();
        }
        map->mCharaIds[count++] = -1;
        index += count;
    }
    atn::Loader::sInstance->FreeFile(data);
}

namespace db {

MapIDTable* GetMapIdTableFromId(int mapType, int mapNo, int subNo) {
    if (mapType == MapTask::MAP_TYPE_MP_PVP) {
        mapType = MapTask::MAP_TYPE_MP_COOP;
    }
    for (unsigned int i = 0; i < sMapIdNum; i++) {
        MapIDTable* map = &sMapIds[i];
        if (map->mMapType == mapType && map->mMapNo == mapNo && map->mSubNo == subNo) {
            return map;
        }
    }
    return 0;
}

}  // namespace db
