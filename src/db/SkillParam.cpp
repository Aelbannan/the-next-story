#include "db/Skill.h"

#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "MemoryTag.h"
#include "atn/Csv.h"
#include "atn/File.h"

// Reads /boot/skill_param.csv (0x8021996C) and its texts (0x80219C30).
static const char* const sTextFileName = "/boot/skill_param_text_xx.u16";

namespace db {

static Skill* sSkills;
static int sSkillNum;
static char* sSkillBuffer;
static wchar_t* sSkillText;

}  // namespace db

void LoadSkillParam() {
    unsigned int size = 0;
    char* data = atn::FileReadBuffer("/boot/skill_param.csv", size, false);
    atn::Csv csv(data, size);
    int version = 0;
    if (strcmp(csv.GetNextCell(), "Version") == 0) {
        version = atoi(csv.GetNextCell());
    }
    csv.NextLine();

    db::sSkillNum = 0;
    int bufferSize = 0;
    int textSize = 0;
    while (csv.NextLine()) {
        if (strcmp(csv.GetNextCell(), "") != 0) {
            db::sSkillNum++;
        }
    }
    db::sSkills = new (MEMORY_TAG_1, "", "", 0) db::Skill[db::sSkillNum];
    db::sSkillBuffer = new (MEMORY_TAG_1, "", "", 0) char[bufferSize];

    csv.SetData(data, size);
    csv.NextLine();
    bufferSize = 0;
    textSize = 0;
    int index = 0;
    while (csv.NextLine()) {
        db::Skill& skill = db::sSkills[index];
        skill.mKind = db::SkillBase::KIND_SKILL;
        skill.ReadParam(csv, version, db::sSkillBuffer, db::sSkillText, bufferSize, textSize);
        skill.mMPCost = atoi(csv.GetNextCell());
        skill.mCastTime = atoi(csv.GetNextCell());
        if (strcmp(csv.GetNextCell(), "") == 0) {
            skill.mHitEffectType = -1;
        } else {
            skill.mHitEffectType = atoi(csv.GetCurrentCell() + 2);
        }
        skill.mWeakSkillId = atoi(csv.GetNextCell());
        skill.mEffectKind = atoi(csv.GetNextCell());
        skill.mEffect.mLinkSkillId = atoi(csv.GetNextCell());
        skill.mEffect.mEffectDelay = atoi(csv.GetNextCell());
        csv.GetNextCell();
        index++;
    }
    atn::FileFreeBuffer(data, false);
    LoadSkillParamText();
}

void LoadSkillParamText() {
    if (db::sSkills == 0) {
        return;
    }
    if (db::sSkillText != 0) {
        delete[] db::sSkillText;
        db::sSkillText = 0;
    }
    unsigned int size = 0;
    char* data = atn::FileReadBuffer(sTextFileName, size, false);
    atn::CsvU csv((wchar_t*)data, size / sizeof(wchar_t));
    csv.NextLine();
    int bufferSize = 0;
    int textSize = 0;
    while (csv.NextLine()) {
        if (wcscmp(csv.GetNextCell(), L"") != 0) {
            db::SkillBase::CountTextSize(csv, bufferSize, textSize);
        }
    }
    db::sSkillText = new (MEMORY_TAG_1, "", "", 0) wchar_t[textSize];

    csv.SetData((wchar_t*)data, size / sizeof(wchar_t));
    csv.NextLine();
    bufferSize = 0;
    textSize = 0;
    int index = 0;
    while (csv.NextLine()) {
        const wchar_t* cell = csv.GetNextCell();
        if (*cell != 0 && *cell != L'#') {
            db::sSkills[index].ReadText(csv, 0, db::sSkillBuffer, db::sSkillText, bufferSize, textSize);
            index++;
        }
    }
    atn::FileFreeBuffer(data, false);
}

namespace db {

const Skill* GetSkill(int id) {
    for (int i = 0; i < sSkillNum; i++) {
        if (id == sSkills[i].mId) {
            return &sSkills[i];
        }
    }
    return 0;
}

const Skill* GetSkillList() { return sSkills; }

int GetSkillNum() { return sSkillNum; }

Skill::Skill() {
    mMPCost = 0;
    mCastTime = 0;
    mHitEffectType = 1;
    mEffectKind = 0;
    mKind = KIND_SKILL;
    mType = TYPE_ATTACK;
    mEffect.mTargetType = SkillBase::Effect::TARGET_ENEMIES;
}

}  // namespace db
