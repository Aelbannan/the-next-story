#pragma once
#ifndef DB_STRATEGYAITABLE_H
#define DB_STRATEGYAITABLE_H

// Record of /boot/strategy_ai_table.csv, sizeof 0x20: a db::AITable::mNumber for every kind of character (0x801546F4).
// The name is descriptive.
struct StrategyAi {
    // Index in mAiNumbers, translations of the column titles of strategy_ai_table.csv.
    enum {
        AI_KIND_SWORD = 0,              // 「剣士」
        AI_KIND_ARCHER_SWORD = 1,       // 「アーチャー剣士」
        AI_KIND_ATTACK_MAGIC = 2,       // 「攻撃魔法」
        AI_KIND_HEAL_MAGIC = 3,         // 「回復魔法」
        AI_KIND_SUPPORT_MAGIC = 4,      // 「補助魔法」
        AI_KIND_ATTACK_HEAL_MAGIC = 5,  // 「攻撃＆回復魔法」
        AI_KIND_NUM = 6
    };
    int mNo;            // +0x00, column 2, compared with GameTask::mStrategyAiNo
    int mType;          // +0x04, column 「作戦タイプ」, 0 "ATTACK", 1 "GUARD", 2 all others
    int mAiNumbers[AI_KIND_NUM];  // +0x08, index is CharaTask::GetAiKind
};

void LoadStrategyAiTable();                       // 0x8021CCC4, name descriptive: reads the file
const StrategyAi* FindStrategyAi(int no, int type);  // 0x8021CF08, name descriptive: 0 if there is none

#endif  // DB_STRATEGYAITABLE_H
