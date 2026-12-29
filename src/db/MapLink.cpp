#include "db/MapLink.h"

#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Loader.h"
#include "atn/SimpleVector.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"

// The file name is descriptive.

namespace db {

// Line of maplink_jump.csv, sizeof 0x78. Constructor 0x80216440.
struct MapLinkJumpLine {
    MapLinkJumpLine() : mChapter(0), mFlag(0) { memset(mIndices, 0, sizeof(mIndices)); }

    int mChapter;        // +0x00, ascending
    int mFlag;           // +0x04
    short mIndices[56];  // +0x08, of sJumps for each place
};

// Line of maplink_disp.csv, sizeof 0x78. Constructor 0x802164A0.
struct MapLinkDispLine {
    MapLinkDispLine() : mChapter(0), mFlag(0) { memset(mIndices, 0, sizeof(mIndices)); }

    int mChapter;        // +0x00, ascending
    int mFlag;           // +0x04
    short mIndices[56];  // +0x08, of sDisps for each place
};

// Line of maplink_name_xx.u16, sizeof 0x88. Constructor 0x80216500.
struct MapLinkName {
    MapLinkName() : mId(0) { memset(mName, 0, sizeof(mName)); }

    int mId;            // +0x00
    wchar_t mName[64];  // +0x04
    int mFrameType;     // +0x84, column 「枠タイプID」, variable "type" of the layout
};

}  // namespace db

static const char* const sJumpFileName = "/boot/maplink_jump.csv";
static const char* const sDispFileName = "/boot/maplink_disp.csv";
static const char* const sNameFileName = "/boot/maplink_name_xx.u16";

static db::MapLinkJumpLine* sJumpLines;
static int sJumpLineNum;
static db::MapLinkDispLine* sDispLines;
static int sDispLineNum;
static db::MapLinkName* sNames;
static int sNameNum;

static atn::SimpleVector<int> sIds;
static atn::SimpleVector<db::MapLinkJump> sJumps;
static atn::SimpleVector<db::MapLinkDisp> sDisps;

// The last line whose chapter is not behind this one; of the lines of the same chapter the one with this flag,
// otherwise the first one.
template <typename T>
const T* FindMapLinkLine(int chapter, int flag, const T* lines, int num) {
    int index = -1;
    int count = 0;
    for (int i = 1; i < num; i++) {
        if (chapter < lines[i].mChapter) {
            index = i - 1;
            break;
        }
    }
    if (index < 0) {
        index = num - 1;
    }
    for (int i = index; i >= 0; i--) {
        if (lines[i].mChapter != lines[index].mChapter) {
            break;
        }
        count++;
    }
    index = index - (count - 1);
    if (index >= 0) {
        for (int i = 0; i < count; i++) {
            const T& line = lines[index + i];
            if (line.mFlag == flag) {
                index += i;
                break;
            }
        }
        return &lines[index];
    }
    return 0;
}

void LoadMapLink() {
    atn::Csv csv;
    int size;
    char* data;
    if (sJumpLines == 0) {
        data = atn::Loader::Order()->ReadFile(sJumpFileName, &size, 0x20);
        csv.SetData(data, size);
        for (int i = 0; i < 3; i++) {
            csv.NextLine();
        }
        csv.GetNextCell();
        csv.GetNextCell();
        const char* cell;
        do {
            cell = csv.GetNextCell();
            sIds.push_back(atoi(cell));
        } while (cell[0] != 0);
        while (csv.NextLine()) {
            char c = csv.GetNextCell()[0];
            if (c != ';' && c != '#' && c != 0) {
                sJumpLineNum++;
            }
        }
        sJumpLines = new (MEMORY_TAG_1, "", "", 0) db::MapLinkJumpLine[sJumpLineNum];

        csv.SetData(data, size);
        csv.NextLine();
        csv.NextLine();
        csv.NextLine();
        int index = 0;
        while (csv.NextLine()) {
            char c = csv.GetNextCell()[0];
            if (c != ';' && c != '#' && c != 0) {
                db::MapLinkJumpLine* line = &sJumpLines[index];
                line->mChapter = atoi(csv.GetCurrentCell());
                line->mFlag = atoi(csv.GetNextCell());
                for (int i = 0;; i++) {
                    const char* cell = csv.GetNextCell();
                    if (cell[0] == 0) {
                        break;
                    }
                    db::MapLinkJump jump;
                    int mapType;
                    int mapNo;
                    int subNo;
                    if (db::GetMapIdFromName(cell, mapType, mapNo, subNo)) {
                        jump.mMapType = mapType;
                        jump.mMapNo = mapNo;
                        jump.mSubNo = subNo;
                        const char* point = strchr(cell, ':');
                        if (point != 0) {
                            jump.mPoint = atoi(point + 1);
                        }
                        int no = -1;
                        for (unsigned int i = 0; i < sJumps.size(); i++) {
                            if (sJumps[i] == jump) {
                                no = i;
                                break;
                            }
                        }
                        if (no < 0) {
                            no = sJumps.size();
                            sJumps.push_back(jump);
                        }
                        line->mIndices[i] = no;
                    }
                }
                index++;
            }
        }
        atn::Loader::Order()->FreeFile(data);
    }
    if (sDispLines == 0) {
        data = atn::Loader::Order()->ReadFile(sDispFileName, &size, 0x20);
        csv.SetData(data, size);
        for (int i = 0; i < 3; i++) {
            csv.NextLine();
        }
        while (csv.NextLine()) {
            char c = csv.GetNextCell()[0];
            if (c != ';' && c != '#' && c != 0) {
                sDispLineNum++;
            }
        }
        sDispLines = new (MEMORY_TAG_1, "", "", 0) db::MapLinkDispLine[sDispLineNum];

        csv.SetData(data, size);
        csv.NextLine();
        csv.NextLine();
        csv.NextLine();
        int index = 0;
        while (csv.NextLine()) {
            char c = csv.GetNextCell()[0];
            if (c != ';' && c != '#' && c != 0) {
                db::MapLinkDispLine* line = &sDispLines[index];
                line->mChapter = atoi(csv.GetCurrentCell());
                line->mFlag = atoi(csv.GetNextCell());
                for (int i = 0;; i++) {
                    const char* cell = csv.GetNextCell();
                    if (cell[0] == 0) {
                        break;
                    }
                    db::MapLinkDisp disp;
                    disp.mState = atoi(cell);
                    disp.mIsBold = strstr(cell, "bold") != 0;
                    int no = -1;
                    for (unsigned int i = 0; i < sDisps.size(); i++) {
                        if (sDisps[i] == disp) {
                            no = i;
                            break;
                        }
                    }
                    if (no < 0) {
                        no = sDisps.size();
                        sDisps.push_back(disp);
                    }
                    line->mIndices[i] = no;
                }
                index++;
            }
        }
        atn::Loader::Order()->FreeFile(data);
    }
    if (sNames == 0) {
        atn::CsvU csv;
        data = atn::Loader::Order()->ReadFile(sNameFileName, &size, 0x20);
        csv.SetData((wchar_t*)data, size / sizeof(wchar_t));
        while (csv.NextLine()) {
            int c = csv.GetNextCell()[0];
            if (c != L';' && c != L'#' && c != 0) {
                sNameNum++;
            }
        }
        sNames = new (MEMORY_TAG_1, "", "", 0) db::MapLinkName[sNameNum];

        csv.SetData((wchar_t*)data, size / sizeof(wchar_t));
        int index = 0;
        while (csv.NextLine()) {
            const wchar_t* cell = csv.GetNextCell();
            int c = cell[0];
            if (c != L';' && c != L'#' && c != 0) {
                db::MapLinkName* name = &sNames[index];
                name->mId = atn::atoi(cell);
                wcscpy(name->mName, csv.GetNextCell());
                csv.GetNextCell();
                name->mFrameType = atn::atoi(csv.GetNextCell());
                index++;
            }
        }
        atn::Loader::Order()->FreeFile(data);
    }
}

const db::MapLinkJump* GetMapLinkJump(int id, int chapter, int flag) {
    int index = -1;
    for (int i = 0; i < (int)sIds.size(); i++) {
        if (id == sIds[i]) {
            index = i;
            break;
        }
    }
    if (index >= 0) {
        const db::MapLinkJumpLine* line = FindMapLinkLine(chapter, flag, sJumpLines, sJumpLineNum);
        if (line != 0) {
            return &sJumps[line->mIndices[index]];
        }
        return &sJumps[sJumpLines[0].mIndices[index]];
    }
    return 0;
}

const db::MapLinkDisp* GetMapLinkDisp(int id, int chapter, int flag) {
    int index = -1;
    for (int i = 0; i < (int)sIds.size(); i++) {
        if (id == sIds[i]) {
            index = i;
            break;
        }
    }
    if (index >= 0) {
        const db::MapLinkDispLine* line = FindMapLinkLine(chapter, flag, sDispLines, sDispLineNum);
        if (line != 0) {
            return &sDisps[line->mIndices[index]];
        }
        return &sDisps[sDispLines[0].mIndices[index]];
    }
    return 0;
}

const wchar_t* GetMapLinkName(int id) {
    for (int i = 0; i < sNameNum; i++) {
        if (id == sNames[i].mId) {
            return sNames[i].mName;
        }
    }
    return 0;
}

int GetMapLinkFrameType(int id) {
    for (int i = 0; i < sNameNum; i++) {
        if (id == sNames[i].mId) {
            return sNames[i].mFrameType;
        }
    }
    return 0;
}

int GetMapLinkId(int index) {
    if (index < 0 || (int)sIds.size() <= index) {
        return -1;
    }
    return sIds[index];
}

int GetMapLinkNum() { return sIds.size(); }
