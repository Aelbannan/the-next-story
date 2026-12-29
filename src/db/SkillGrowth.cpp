#include "db/Growth.h"

#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/Loader.h"
#include "atn/StringUtil.h"

// Reads /boot/skill_growth.csv and its texts (0x8021AAB8). The file name is descriptive.
static const char* const sFileName = "/boot/skill_growth.csv";
static const char* const sTextFileName = "/boot/skill_growth_text_xx.u16";

namespace db {

static SkillGrowth* sSkillGrowths;
static int sSkillGrowthNum;
static wchar_t* sSkillGrowthText;

}  // namespace db

// In the loops over the texts the tests for ';' and '#' are inferred: '\0' alone decides, so they leave no
// instructions. But the compiler then joins the tests of the first character and does not optimise the loop around
// them, as in the game. The loops over the numbers above have the same test.
void LoadSkillGrowth() {
    atn::Csv csv;
    atn::CsvU textCsv;
    if (db::sSkillGrowths != 0) {
        return;
    }
    int size;
    char* data = atn::Loader::sInstance->ReadFile(sFileName, &size, 0x20);
    csv.SetData(data, size);
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && cell[0] != '#' && strcmp(cell, "") == 0) {
            db::sSkillGrowthNum++;
        }
    }
    db::sSkillGrowths = new (MEMORY_TAG_12, "", "", 0) db::SkillGrowth[db::sSkillGrowthNum];

    csv.SetData(data, size);
    int index = 0;
    while (csv.NextLine()) {
        const char* cell = csv.GetNextCell();
        if (cell[0] != ';' && cell[0] != '#' && strcmp(cell, "") == 0) {
            db::SkillGrowth& growth = db::sSkillGrowths[index];
            growth.mId = atoi(csv.GetNextCell());
            csv.GetNextCell();
            growth.mSkillId = atoi(csv.GetNextCell());
            index++;
        }
    }
    atn::Loader::sInstance->FreeFile(data);

    data = atn::Loader::sInstance->ReadFile(sTextFileName, &size, 0x20);
    int textSize = 0;
    textCsv.SetData((wchar_t*)data, size / sizeof(wchar_t));
    while (textCsv.NextLine()) {
        const wchar_t* cell = textCsv.GetNextCell();
        if (cell[0] != L';' && cell[0] != L'#' && cell[0] == L'\0') {
            textCsv.GetNextCell();
            textSize += wcslen(textCsv.GetNextCell()) + 1;
            textSize += wcslen(textCsv.GetNextCell()) + 1;
        }
    }
    db::sSkillGrowthText = new (MEMORY_TAG_12, "", "", 0) wchar_t[textSize];

    index = 0;
    int position = 0;
    textCsv.SetData((wchar_t*)data, size / sizeof(wchar_t));
    while (textCsv.NextLine()) {
        const wchar_t* cell = textCsv.GetNextCell();
        if (cell[0] != L';' && cell[0] != L'#' && cell[0] == L'\0') {
            textCsv.GetNextCell();
            db::SkillGrowth& growth = db::sSkillGrowths[index];
            cell = textCsv.GetNextCell();
            atn::swprintf(db::sSkillGrowthText + position, L"%s", cell);
            growth.mName.mText = db::sSkillGrowthText + position;
            position += wcslen(cell) + 1;
            cell = textCsv.GetNextCell();
            atn::swprintf(db::sSkillGrowthText + position, L"%s", cell);
            growth.mHelp.mText = db::sSkillGrowthText + position;
            position += wcslen(cell) + 1;
            index++;
        }
    }
    atn::Loader::sInstance->FreeFile(data);
}

namespace db {

const SkillGrowth* GetSkillGrowth(int id) {
    for (int i = 0; i < sSkillGrowthNum; i++) {
        if (id == sSkillGrowths[i].mId) {
            return &sSkillGrowths[i];
        }
    }
    return 0;
}

}  // namespace db

int GetSkillIdFromGrowthId(int growthId) {
    const db::SkillGrowth* growth = db::GetSkillGrowth(growthId);
    if (growth != 0) {
        return growth->mSkillId;
    }
    return 0;
}

const db::Skill* GetSkillFromGrowthId(int growthId) {
    int skillId = GetSkillIdFromGrowthId(growthId);
    if (skillId > 0) {
        return db::GetSkill(skillId);
    }
    return 0;
}
