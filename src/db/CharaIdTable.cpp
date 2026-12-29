#include "db/CharaParam.h"

#include <std/basic_string.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "MemoryTag.h"
#include "SpecialEnemyBase.h"
#include "atn/Csv.h"
#include "atn/File.h"
#include "atn/Font.h"
#include "atn/StringUtil.h"

// Reads /boot/chara_id_table_xx.u16 (0x80208BE8). The file name is descriptive.
static const char* const sFileName = "/boot/chara_id_table_xx.u16";

static db::CharaIdTable* sCharaIds;
static int sCharaIdNum;
static wchar_t* sTextBuffer;
static char* sNameBuffer;

// Kind of an id name, 0 for a player character.
int GetCharaTypeFromName(const char* name) {
    if (strncmp(name, "np", 2) == 0 || strncmp(name, "an", 2) == 0) {
        return 1;
    }
    if (strncmp(name, "em", 2) == 0) {
        return 2;
    }
    if (strncmp(name, "fr", 2) == 0) {
        return 3;
    }
    return strncmp(name, "pc", 2) != 0 ? 5 : 0;
}

// 0x80208814, name descriptive: is used without the font and converts nothing.
std::string ConvertWithoutFont(const std::wstring& text) { return std::string(""); }

// Converts a cell to Shift-JIS and returns the length.
int ConvertToSjis(char* dest, const wchar_t* text, int size) {
    if (atn::Font::instance_ != 0) {
        return atn::Font::instance_->ConvertSjis(dest, text, size);
    }
    std::string sjis = ConvertWithoutFont(text);
    strcpy(dest, sjis.c_str());
    return strlen(dest);
}

int ReadTextCell(const wchar_t** text, const wchar_t* cell, wchar_t* buffer, int position) {
    *text = buffer + position;
    wcsncpy(buffer + position, cell, 0x100);
    int length = wcslen(*text) + 1;
    if (length % 2 == 1) {
        length++;
    }
    return position + length;
}

// The same for a Shift-JIS text of a wide cell.
int ReadSjisCell(char** text, const wchar_t* cell, char* buffer, int position) {
    *text = buffer + position;
    ConvertToSjis(*text, cell, 0x100);
    int length = strlen(*text) + 1;
    if (length % 2 == 1) {
        length++;
    }
    return position + length;
}

int ReadTextCell(const char** text, const char* cell, char* buffer, int position) {
    char* dest = buffer + position;
    *text = dest;
    strcpy(dest, cell);
    int length = strlen(*text) + 1;
    if (length % 2 == 1) {
        length++;
    }
    return position + length;
}

void LoadCharaIdTable() { LoadCharaIdTable(sFileName); }

void LoadCharaIdTable(const char* fileName) {
    unsigned int size = 0;
    char* data = atn::FileReadBuffer(fileName, size, false);
    atn::CsvU csv((wchar_t*)data, size / sizeof(wchar_t));
    int num = 0;
    int textSize = 0;
    int nameSize = 0;
    char buffer[0x100];
    while (csv.NextLine()) {
        if (wcscmp(csv.GetNextCell(), L"") != 0) {
            continue;
        }
        char name[0x20];
        ConvertToSjis(name, csv.GetNextCell(), sizeof(name));
        if (strcmp(name, "") == 0) {
            continue;
        }
        num++;
        textSize += wcslen(csv.GetNextCell()) + 2;
        textSize += wcslen(csv.GetNextCell()) + 2;
        ConvertToSjis(buffer, csv.GetNextCell(), sizeof(buffer));
        nameSize += strlen(buffer) + 2;
        ConvertToSjis(buffer, csv.GetNextCell(), sizeof(buffer));
        nameSize += strlen(buffer) + 2;
        ConvertToSjis(buffer, csv.GetNextCell(), sizeof(buffer));
        nameSize += strlen(buffer) + 2;
        ConvertToSjis(buffer, csv.GetNextCell(), sizeof(buffer));
        nameSize += strlen(buffer) + 2;
        ConvertToSjis(buffer, csv.GetNextCell(), sizeof(buffer));
        nameSize += strlen(buffer) + 2;
        ConvertToSjis(buffer, csv.GetNextCell(), sizeof(buffer));
        nameSize += strlen(buffer) + 2;
        ConvertToSjis(buffer, csv.GetNextCell(), sizeof(buffer));
        ConvertToSjis(buffer, csv.GetNextCell(), sizeof(buffer));
        nameSize += strlen(buffer) + 2;
    }
    sCharaIds = new (MEMORY_TAG_3, "", "", 0) db::CharaIdTable[num];
    sCharaIdNum = num;
    csv.SetData((wchar_t*)data, size / sizeof(wchar_t));
    sTextBuffer = new (MEMORY_TAG_3, "", "", 0) wchar_t[textSize];
    sNameBuffer = new (MEMORY_TAG_3, "", "", 0) char[nameSize];

    textSize = 0;
    nameSize = 0;
    int index = 0;
    while (csv.NextLine()) {
        if (wcscmp(csv.GetNextCell(), L"") != 0) {
            continue;
        }
        const wchar_t* id = csv.GetNextCell();
        if (id[0] == 0) {
            continue;
        }
        db::CharaIdTable& table = sCharaIds[index];
        table.mCharaId = GetCharaIdFromName(id);
        textSize = ReadTextCell(&table.mName, csv.GetNextCell(), sTextBuffer, textSize);
        textSize = ReadTextCell(&table.mShortName, csv.GetNextCell(), sTextBuffer, textSize);
        if (atn::GetLangType() != 0) {
            table.mShortName = table.mName;
        }
        nameSize = ReadSjisCell(&table.mDebugName, csv.GetNextCell(), sNameBuffer, nameSize);
        nameSize = ReadSjisCell(&table.mFileName, csv.GetNextCell(), sNameBuffer, nameSize);
        nameSize = ReadSjisCell(&table.mParamName, csv.GetNextCell(), sNameBuffer, nameSize);
        nameSize = ReadSjisCell(&table.mMotionName, csv.GetNextCell(), sNameBuffer, nameSize);
        nameSize = ReadSjisCell(&table.mMotCmdName, csv.GetNextCell(), sNameBuffer, nameSize);
        nameSize = ReadSjisCell(&table.mExtName, csv.GetNextCell(), sNameBuffer, nameSize);
        ConvertToSjis(buffer, csv.GetNextCell(), 0x40);
        table.mSpecialType = SpecialEnemyBase::FindTypeByName(buffer);
        nameSize = ReadSjisCell(&table.mVoiceName, csv.GetNextCell(), sNameBuffer, nameSize);
        table.mFaceNo = atn::atoi(csv.GetNextCell());
        index++;
    }
    atn::FileFreeBuffer(data, false);
}

int GetCharaIdFromName(const char* name) {
    int id = 0;
    if (name != 0 && strlen(name) > 7) {
        id = atn::atoi(name + 2) * 100;
        id += atn::atoi(name + 7);
    }
    return id;
}

int GetCharaIdFromName(const wchar_t* name) {
    int id = 0;
    if (name != 0 && wcslen(name) > 7) {
        id = atn::atoi(name + 2) * 100;
        id += atn::atoi(name + 7);
    }
    return id;
}

const db::CharaIdTable* GetCharaIdTableFromPlayerType(int playerType) {
    return db::GetCharaIdTableFromCharaId(db::GetCharaIdFromPlayerType(playerType));
}

namespace db {

const CharaIdTable* GetCharaIdTableFromCharaId(int id) {
    for (unsigned int i = 0; i < sCharaIdNum; i++) {
        if (id == sCharaIds[i].mCharaId) {
            return &sCharaIds[i];
        }
    }
    return 0;
}

const db::CharaIdTable* GetCharaIdTableFromIndex(int index) {
    if (index < 0 || index >= sCharaIdNum) {
        return 0;
    }
    return &sCharaIds[index];
}

}  // namespace db

bool GetCharaFilePath(char* path, const char* name) {
    sprintf(path, "/data/character/%s.chr", name);
    return true;
}

namespace db {

int GetCharaIdTableSize() { return sCharaIdNum; }

}  // namespace db
