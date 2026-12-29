#pragma once
#ifndef DB_VOICETABLE_H
#define DB_VOICETABLE_H

#include "atn/ptr_string.h"

namespace db {

// Voices of one character (/boot/voice_table.csv, parser 0x8021F47C). sizeof 0x17C. A character keeps its
// record at +0x7C. LastWorld_tools.rso has the class name with its namespace.
struct VoiceTable {
    // Index in mVoices. The names are translations of the column titles of voice_table.csv, which are in the comments,
    // with a number for those that belong together. Such a group is one line in variants, see GetVoiceName.
    enum {
        VOICE_ATTACK_1 = 0,                // 「攻撃」
        VOICE_ATTACK_2 = 1,
        VOICE_STRONG_ATTACK_1 = 2,         // 「強攻撃」
        VOICE_STRONG_ATTACK_2 = 3,
        VOICE_STRONG_ATTACK_3 = 4,
        VOICE_STRONG_ATTACK_4 = 5,
        VOICE_DAMAGE_1 = 6,                // 「ダメージ」
        VOICE_DAMAGE_2 = 7,
        VOICE_DOWN_1 = 8,                  // 「ダウン」
        VOICE_DOWN_2 = 9,
        VOICE_DEATH_1 = 10,                // 「死亡」
        VOICE_DEATH_2 = 11,
        VOICE_STEP_1 = 12,                 // 「段差」
        VOICE_STEP_2 = 13,
        VOICE_CLIMB_OVER_LAND = 14,        // 「乗り越え着地」
        VOICE_LADDER_END = 15,             // 「はしご終了」
        VOICE_EARTHQUAKE_FALL = 16,        // 「地震で倒れる」
        VOICE_FALL_OVER = 17,              // 「転ぶ」
        VOICE_AFTER_FALL_OVER = 18,        // 「転んだ後」
        VOICE_OTTOTTO_1 = 19,              // 「おっとっと」
        VOICE_OTTOTTO_2 = 20,
        VOICE_CHANT_START_1 = 21,          // 「詠唱開始」
        VOICE_CHANT_START_2 = 22,
        VOICE_CHANT_START_3 = 23,
        VOICE_CHANT_START_4 = 24,
        VOICE_MAGIC_SHOT_1 = 25,           // 「魔法発射」
        VOICE_MAGIC_SHOT_2 = 26,
        VOICE_CHANT_INTERRUPTED = 27,      // 「詠唱中断」
        VOICE_ENEMY_DEFEATED_1 = 28,       // 「敵を倒した」
        VOICE_ENEMY_DEFEATED_2 = 29,
        VOICE_ENEMY_SUPPORT_MAGIC_1 = 30,  // 「敵の補助魔法発動」
        VOICE_ENEMY_SUPPORT_MAGIC_2 = 31,
        VOICE_STRONG_SKILL_1 = 32,         // 「強いスキル発動」
        VOICE_STRONG_SKILL_2 = 33,
        VOICE_STRONG_SKILL_3 = 34,
        VOICE_STRONG_SKILL_4 = 35,
        VOICE_TENSION_MAX_1 = 36,          // 「テンションMAXスキル」
        VOICE_TENSION_MAX_2 = 37,
        VOICE_GAME_OVER_1 = 38,            // 「ゲームオーバー」
        VOICE_GAME_OVER_2 = 39,
        VOICE_LEVEL_UP_1 = 40,             // 「レベルUP」
        VOICE_LEVEL_UP_2 = 41,
        VOICE_PAIN = 42,                   // 「苦しい」
        VOICE_NUM = 43
    };
    // Index in mMessageIds. The names are translations of the column titles of voice_table.csv. LOW, MIDDLE and HIGH
    // are 「好感度低」, 「好感度中」 and 「好感度高」, how much the character likes the player.
    enum {
        MESSAGE_PUSHED = 0,               // 「押される」
        MESSAGE_PUSHED_LOW = 1,
        MESSAGE_AFTER_PUSHED_LOW = 2,     // 「押された後」
        MESSAGE_PUSHED_MIDDLE = 3,
        MESSAGE_AFTER_PUSHED_MIDDLE = 4,
        MESSAGE_PUSHED_HIGH = 5,
        MESSAGE_AFTER_PUSHED_HIGH = 6,
        MESSAGE_FIREWORK_ARROW = 7,       // 「花火アロー」
        MESSAGE_NUM = 8
    };

    // 0x8021FD7C, name descriptive: file of a voice, 0 if none; chooses at random among variants
    const char* GetVoiceName(int voice) const;
    int GetMessageId(int index) const;  // 0x8021FFB0, name descriptive

    int mId;                                           // +0x000, number in the name of the character
    atn::ptr_string_base<char, 0> mVoices[VOICE_NUM];  // +0x004
    int mMessageIds[MESSAGE_NUM];                      // +0x15C
};

}  // namespace db

void LoadVoiceTable();  // 0x8021F47C, name descriptive: reads /boot/voice_table.csv
// 0x8021FC00, name descriptive: by the number in the name, 0 if there is none
const db::VoiceTable* GetVoiceTable(const char* name);

#endif  // DB_VOICETABLE_H
