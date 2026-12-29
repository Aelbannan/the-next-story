#pragma once
#ifndef DB_GROWTH_H
#define DB_GROWTH_H

#include "atn/Csv.h"
#include "atn/ParseByteCode.h"
#include "atn/ptr_string.h"
#include "db/Skill.h"

namespace db {

class GrowthParseGlobal;

// Numbers of the records of skill_growth.csv, the skills that a character learns: CharaGrowth::mLearned,
// PlayerSkillParam. The names translate the titles 「スキル名」.
enum {
    SKILL_GROWTH_REVIVE = 1,              // 「リバイブ」
    SKILL_GROWTH_GUARD_COUNTER = 2,       // 「ガード斬り」 of Elza
    SKILL_GROWTH_GUARD_COUNTER_2 = 3,     // 「ガード斬り」 of the others
    SKILL_GROWTH_STEAL = 4,               // 「くすねる(未)」, unused
    SKILL_GROWTH_UTSUSEMI = 5,            // 「うつせみ(未)」, unused
    SKILL_GROWTH_MAGIC_GUARD = 7,         // 「魔法ガード(未)」, unused
    SKILL_GROWTH_MAGIC_GUARD_2 = 8,       // 「魔法ガード(未)」, unused
    SKILL_GROWTH_COMMAND_MODE = 9,        // 「コマンドモード」
    SKILL_GROWTH_GATHERING = 10,          // 「ギャザリング」
    SKILL_GROWTH_CURE = 13,               // 「キュア」
    SKILL_GROWTH_SLASH = 14,              // 「スラッシュ」
    SKILL_GROWTH_WIND = 15,               // 「ウィンド」
    SKILL_GROWTH_VERTICAL_SLICE = 16,     // 「垂直斬り」
    SKILL_GROWTH_FLARE = 18,              // 「フレア」
    SKILL_GROWTH_PROMINENCE = 19,         // 「プロミネンス」
    SKILL_GROWTH_FREEZE = 22,             // 「フリーズ」
    SKILL_GROWTH_BLIZZARD = 23,           // 「ブリザード」
    SKILL_GROWTH_HEAL = 25,               // 「ヒール」
    SKILL_GROWTH_RECOVER = 26,            // 「リカバー」
    SKILL_GROWTH_ACCELERATE = 28,         // 「アクセラレイト」
    SKILL_GROWTH_FULL_COUNTER = 34,       // 「フルカウンター」
    SKILL_GROWTH_DEATH_SENTENCE = 36,     // 「死の宣告」
    SKILL_GROWTH_ABSOLUTE_ZERO = 39,      // 「絶対０度」
    SKILL_GROWTH_METEOR = 41,             // 「メテオ」
    SKILL_GROWTH_BERSERKER = 44,          // 「バーサーカー」
    SKILL_GROWTH_MAGIC_REFLECT = 46,      // 「魔法反射(未)」, unused
    SKILL_GROWTH_MAGIC_REFLECT_2 = 47,    // 「魔法反射(未)」, unused
    SKILL_GROWTH_HOLY = 49,               // 「ホーリー」
    SKILL_GROWTH_SHINING = 50,            // 「シャイニング」
    SKILL_GROWTH_SHADOW_STITCH = 53,      // 「影縫い」
    SKILL_GROWTH_FULL_GUARD = 54,         // 「フルガード」
    SKILL_GROWTH_PLANT = 56,              // 「プラント」
    SKILL_GROWTH_FOREST = 57,             // 「フォレスト」
    SKILL_GROWTH_REVERSE = 59,            // 「リバース」
    SKILL_GROWTH_ANCIENT_BARRIER = 60,    // 「古の障壁」
    SKILL_GROWTH_GATHERING_BURST_1 = 61,  // 「ギャザリングバースト Lv1」
    SKILL_GROWTH_GATHERING_BURST_2 = 62,  // 「ギャザリングバースト Lv2」
    SKILL_GROWTH_GATHERING_BURST_3 = 63   // 「ギャザリングバースト Lv3」
};

// One formula of growth_curve.csv, sizeof 0xC. The type name is in the typeinfo of its vtable 0x80783078.
struct GrowthParse {
    GrowthParse() : mLevel(0.0f) {}
    virtual ~GrowthParse();  // 0x8020FC8C

    void Read(atn::Csv& csv, GrowthParseGlobal& tree);  // reads the formula from the next cell
    // Inlined in CharaStatus::CalcLevelParam and GameTask::SetMemberLevels, the name is descriptive.
    float Calculate(float level) {
        mLevel = level;
        return mFormula.Calculate();
    }

    atn::ParseByteCode mFormula;  // +0x04
    float mLevel;                // +0x08, value of "Level" in the formula
};

// Record of growth_curve.csv, sizeof 0x4C. Constructor 0x8020FD30, destructor 0x8020FBC4, parser
// 0x8020F84C. The type name is in LastWorld_tools.rso, the names of the members are descriptive.
struct GrowthCurve {
    GrowthCurve();
    ~GrowthCurve();

    int mId;              // +0x00
    GrowthParse mAtk;     // +0x04, column 「物理攻撃力」, column 3
    GrowthParse mMAtk;    // +0x10, column 「魔法攻撃力」, column 4
    GrowthParse mDef;     // +0x1C, column 「物理防御力」, column 5
    GrowthParse mMDef;    // +0x28, column 「魔法防御力」, column 6
    GrowthParse mAgi;     // +0x34, column 「すばやさ」, column 7
    GrowthParse mMaxHP;   // +0x40, column 「HP」, column 2
};

// Record of skill_growth.csv and its texts, sizeof 0x18. Constructor 0x8021AEF0, parser
// 0x8021AAB8. The type name is in LastWorld_tools.rso.
struct SkillGrowth {
    int mId;                              // +0x00
    int mSkillId;                         // +0x04, column 「対応するスキルID」, for db::GetSkill (0x8021AFF4)
    atn::ptr_string_base<wchar_t, 0> mName;  // +0x08, first column of the text file
    atn::ptr_string_base<wchar_t, 0> mHelp;  // +0x10, second column of the text file
};

void LoadGrowthCurve();                                              // 0x8020F84C, /boot/growth_curve.csv
GrowthCurve* GetGrowthCurve(int id);                                 // 0x8020FCE8, 0 if there is none
const SkillGrowth* GetSkillGrowth(int id);                           // 0x8021AF50, 0 if there is none
const Skill* GetPlayerSkill(int playerType, int level, int index);   // 0x8021946C, 0 if there is none

}  // namespace db

// 0x8021AAB8, name descriptive: reads /boot/skill_growth.csv and skill_growth_text_xx.u16
void LoadSkillGrowth();
// 0x8021AF98, name descriptive: id of the skill of a SkillGrowth, 0 if there is none
int GetSkillIdFromGrowthId(int growthId);
// 0x8021AFF4, name descriptive: the skill of a SkillGrowth, 0 if there is none
const db::Skill* GetSkillFromGrowthId(int growthId);

#endif  // DB_GROWTH_H
