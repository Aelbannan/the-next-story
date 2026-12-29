#pragma once
#ifndef DB_CHARAPARAM_H
#define DB_CHARAPARAM_H

#include "db/CharaParamBase.h"

#include <string.h>

class CharaTask;
namespace db {
struct Skill;
}

// Record of chara_param.csv, sizeof 0x13C. Constructor 0x8020A3EC, parser 0x80209960. The class
// name is in LastWorld_tools.rso (without the namespace), the names of the members are descriptive. The first
// 0xC0 bytes are the block that CharaStatus::CalcLevelParam copies into CharaStatusBase.
struct CharaParam : public CharaParamBase {
    // Values of mJob: "cX", "cF", "cM", "cH", "cA". Names from the tests IsJobFighter, IsJobMagic, IsJobHeal and
    // IsJobArcher of CharaStatus.
    enum {
        JOB_NONE = 0,     // counts as a fighter
        JOB_FIGHTER = 1,
        JOB_MAGIC = 2,
        JOB_HEAL = 3,
        JOB_ARCHER = 4
    };
    // Values of mAttribute in the order of sAttributeWords. The names are translations of the titles in
    // sp_conds_text_jp.u16, except for HOLY, which follows GameUI::mFrHolyB. db::wp::SP uses the same numbers;
    // db::SkillBase::mAttributes has another order, that of db::SkillBase::ELEMENT_.
    enum {
        ATTRIBUTE_NONE = 0,    // "aN"
        ATTRIBUTE_ICE = 1,     // "aI", 「氷属性」
        ATTRIBUTE_FIRE = 2,    // "aF", 「炎属性」
        ATTRIBUTE_WIND = 3,    // "aW", 「風属性」
        ATTRIBUTE_FOREST = 4,  // "aE", 「森属性」
        ATTRIBUTE_HOLY = 5,    // "aH", 「光属性」
        ATTRIBUTE_DARK = 6,    // "aD", 「闇属性」
        ATTRIBUTE_STAR = 7     // "aS", 「星属性」
    };
    // Values of mRace in the order of sRaceWords. The names are translations of the titles in sp_conds_text_jp.u16.
    enum {
        RACE_SPECIAL = 0,    // "SP", 「特殊」
        RACE_HUMAN = 1,      // "HM", 「ヒューマン」
        RACE_GURG = 2,       // "GG", 「グルグ」
        RACE_LIZARD = 3,     // "LZ", 「リザード」
        RACE_UNDEAD = 4,     // "UD", 「アンデッド」
        RACE_GIANT = 5,      // "GI", 「ジャイアント」
        RACE_BEAST = 6,      // "BS", 「ビースト」
        RACE_ARCANE = 7,     // "RN", 「魔導」
        RACE_MONSTROUS = 8,  // "MN", 「モンストラス」
        RACE_DEMON = 9       // "DM", 「デーモン」
    };
    // Values of mJobType. The names are descriptive, from the weapons and descriptions of the records with each value.
    enum {
        JOB_TYPE_SWORD = 0,         // also everything without a job
        JOB_TYPE_ARCHER = 1,        // has a crossbow
        JOB_TYPE_DOUBLE_SWORD = 2,
        JOB_TYPE_ATTACK_MAGIC = 3,
        JOB_TYPE_HEAL_MAGIC = 4
    };
    // 0x8020A3EC, inlined in CharaStatus::AddExp.
    CharaParam()
        : mNameCrc(0), mWeakPointMessageId(0), mGrowthCurveId(6), mExp(0), mTreasureId(0), mAttribute(0), mRace(0),
          mJob(JOB_NONE), mSex(0),
          mHateDistance(100.0f), mDistanceHateMax(100), mDistanceHateMin(0), mPatience(0), mMoveSpeed(1.0f),
          mChantSpeedRate(1.0f) {
        memset(mArmsCategories, 0, sizeof(mArmsCategories));
        memset(mArmsNumbers, 0, sizeof(mArmsNumbers));
        memset(mProtectorNumbers, 0, sizeof(mProtectorNumbers));
        for (int i = 0; i < 4; i++) {
            memset(&mSkillPacks[i], 0, sizeof(mSkillPacks[i]));
        }
    }

    unsigned int mNameCrc;           // +0xC0, atn::crc32 of column 1
    int mWeakPointMessageId;         // +0xC4, column 「weakpoint」, last column
    int mGrowthCurveId;              // +0xC8, column 「成長タイプ」, 6 by default
    int mExp;                        // +0xCC, column 「経験値」, never read
    int mTreasureId;                 // +0xD0, column 「ドロップアイテム」 of chara_param.csv
    signed char mArmsCategories[4];  // +0xD4, category of a weapon (0, 1 or 2), 3 if the column is empty
    int mArmsNumbers[4];             // +0xD8, number of that weapon
    SkillPack mSkillPacks[4];        // +0xE8, numbers of two skills (one column "a:b"), constructed at 0x8020A59C
    int mProtectorNumbers[5];        // +0x108, digits after two letters
    int mJobType;                    // +0x11C, column 「職業設定」, values see JOB_TYPE_SWORD
    signed char mAttribute;          // +0x120, column 「属性」, index of "aN", "aI", "aF", "aW", "aE", "aH", "aD", "aS"
    signed char mRace;  // +0x121, column 「種族」, index of "SP", "HM", "GG", "LZ", "UD", "GI", "BS", "RN", "MN", "DM"
    signed char mJob;                // +0x122, column 「クラス」, index of "cX", "cF", "cM", "cH", "cA"
    signed char mSex;                // +0x123, column 「性別」, index of "sN", "sM", "sW", "sR"
    float mHateDistance;             // +0x124, column 「ヘイト距離」, 100.0f by default, never read
    int mDistanceHateMax;            // +0x128, column 「距離ヘイト最大値」, 100 by default, never read
    int mDistanceHateMin;            // +0x12C, column 「距離ヘイト最小値」, never read
    int mPatience;                   // +0x130, column 「堪忍袋」, never read
    float mMoveSpeed;                // +0x134, column 「走り速度」, 1.0f by default
    float mChantSpeedRate;           // +0x138, column 「詠唱速度倍率」, 1.0f by default, never read
};

namespace db {

// Record of chara_id_table_xx.u16, sizeof 0x30. Parser 0x80208BE8. LastWorld_tools.rso has the class
// name with its namespace.
struct CharaIdTable {
    int mCharaId;               // +0x00, "xxNNN_NN": NNN * 100 + NN (GetCharaIdFromName)
    const wchar_t* mName;       // +0x04
    const wchar_t* mShortName;  // +0x08, replaced by mName unless the language is Japanese
    char* mDebugName;           // +0x0C
    char* mFileName;            // +0x10
    char* mParamName;           // +0x14, name for db::GetCharaParam (0x8020A888)
    char* mMotionName;          // +0x18
    char* mMotCmdName;          // +0x1C
    char* mExtName;             // +0x20
    int mSpecialType;           // +0x24, result of SpecialEnemyBase::FindTypeByName for the text of the column
    char* mVoiceName;           // +0x28
    int mFaceNo;                // +0x2C
};

}  // namespace db

// Record of player_param.csv, sizeof 0x88: what one player character has learned at one level.
// Constructor 0x80219018, parser 0x80218BD4. The table has 32 levels for each of 7 characters. The name is descriptive.
struct PlayerSkillParam {
    // Index in mSkills. Names from the legend in the head of player_param.csv: 0 「通常」, 1 「AI攻撃1スキル」, 2 「AI攻撃2スキル」,
    // 3 「AI回復スキル」, 4 「AIバッファスキル」, 5 「テンションMAX」.
    enum {
        SKILL_NORMAL = 0, SKILL_AI_ATTACK_1 = 1, SKILL_AI_ATTACK_2 = 2, SKILL_AI_RECOVER = 3, SKILL_AI_BUFFER = 4,
        SKILL_TENSION_MAX = 5, SKILL_NUM = 6
    };
    PlayerSkillParam() : mPlayerType(-1), mLevel(0) {
        memset(mLearned, 0, sizeof(mLearned));
        memset(mSkills, 0, sizeof(mSkills));
    }

    signed char mPlayerType;     // +0x00
    signed char mLevel;          // +0x01, the entry counts from this level on
    unsigned char mLearned[0x80];  // +0x02, 1 for every number of a SkillGrowth
    signed char mSkills[SKILL_NUM];  // +0x82, numbers of SkillGrowth
};

// Record of hate_param.csv, sizeof 0x6C. Parser 0x8020FDEC. The name is descriptive.
struct HateParam {
    HateParam();  // 0x8021021C

    int mNearCharaOffset;  // +0x00, column 「近いキャラオフセット」, never read
    int mTargetChangeDiff;  // +0x04, column 「ターゲット変更する時の最小の差(ヘイト値)」, never read
    int mHideDecrease;     // +0x08, column 「隠れ時の減少値(1flame毎)」, never read
    int mOutOfSightDecrease;  // +0x0C, column 「視界外の時の減少値(1flame毎)」, never read
    float mHiddenRateMin;  // +0x10, column 「隠れ＆視界外の時のヘイト比率最小値」, never read
    float mHiddenRateSpeed;  // +0x14, column 「隠れ＆視界外の時のヘイト比率変化スピード」, never read
    int mMode;             // +0x18, column 「モード」, never read
    int mBaseHateNear;     // +0x1C, column 「最小距離のゲタヘイト値」 of hate_param.csv
    int mBaseHateFar;      // +0x20, column 「最大距離のゲタヘイト値」, never read
    float mBaseHateDecrease;  // +0x24, column 「ゲタの減少値（1flame毎）」, never read
    int mHateNear;         // +0x28, column 「最小距離の変動ヘイト値」 of hate_param.csv
    int mHateFar;          // +0x2C, column 「最大距離の変動ヘイト値」 of hate_param.csv
    float mMinDistance;    // +0x30, column 「最小距離」, never read
    float mMaxDistance;    // +0x34, column 「最大距離」 of hate_param.csv
    float mDefRateFactor;  // +0x38, column 「物理防御率係数」, never read
    float mMDefRateFactor;  // +0x3C, column 「魔法防御率係数」, never read
    int mChargeFrameMin;   // +0x40, column 「チャージ最小フレーム」, never read
    int mChargeFrameMax;   // +0x44, column 「チャージ最大フレーム」, never read
    int mKeepFrame;        // +0x48, column 「維持フレーム」, AttractHateParam::mKeepTime
    int mDecayFrame;       // +0x4C, column 「減衰フレーム」, AttractHateParam::mDecayTime
    int mRecoveryFrame;    // +0x50, column 「回復フレーム」, never read
    float mAttackRecoveryRate;  // +0x54, column 「攻撃回復率」, never read
    float mOuterDistanceRate;  // +0x58, column 「外側の距離比率」, never read
    int mOuterAftereffectFrame;  // +0x5C, column 「外側の余波フレーム」, never read
    float mOffsetX;        // +0x60, column 「OffsetX」, never read
    float mOffsetY;        // +0x64, column 「OffsetY」, never read
    float mOffsetZ;        // +0x68, column 「OffsetZ」, never read
};

namespace db {

// Record of ai_table.csv, sizeof 0x90. Parser 0x80204958; Em315Coffin::Em315Coffin copies a whole one. The name is in
// LastWorld_tools.rso, assigned by its use, like CharaIdTable for chara_id_table.csv.
struct AITable {
    // Values of mJob, 0 if the column is empty. The names are descriptive, from the script names of the records with
    // each value: "sword_attack01", "archer_attack01", "magic_attack01", "magic_cure01" and "sword_leaderguard01".
    enum {
        JOB_SWORD = 1,
        JOB_ARCHER = 2,
        JOB_ATTACK_MAGIC = 3,
        JOB_CURE_MAGIC = 4,
        JOB_LEADER_GUARD = 6
    };

    int mCategory;             // +0x00, letters of column 1: 1 "np", 2 "em", 3 "fr" or "pc", 5 "gn"
    int mNumber;               // +0x04, digits of column 1
    char mName[0x20];          // +0x08
    float mNoticeBattleRange;  // +0x28, column 「バトル検知距離」 of ai_table.csv
    float mBattleModeRange;    // +0x2C, column 「バトルモード距離」 of ai_table.csv
    float mBattleMoveRange;    // +0x30, column 「間合い：剣」, word "BattleMoveRange" (Em315Coffin)
    float mBattleMoveRange1;   // +0x34, column 「間合い：ボウガン」, mBattleMoveRange for the weapon category 1
    float mBattleMoveRange2;   // +0x38, column 「間合い：魔法」, mBattleMoveRange for the weapon category 2
    int mBattleMoveWaitMean;   // +0x3C, column 「バトル移動：待機フレーム」 of ai_table.csv
    int mBattleMoveWaitWidth;  // +0x40, column 「バトル移動：待機フレームランダム」 of ai_table.csv
    int mHideFrameMean;        // +0x44, column 「隠れフレーム」 of ai_table.csv
    int mHideFrameWidth;       // +0x48, column 「隠れフレームランダム」 of ai_table.csv
    float mSightRange;         // +0x4C, column 「視界距離」 of ai_table.csv
    float mSightAngle;         // +0x50, column 「視界角度」 of ai_table.csv
    float mAimTime;            // +0x54, column 「狙う時間」, frames of CharaAIData::mActModeSub 1
    float mNearRange;          // +0x58, column 「近距離」, drawn as a circle around the character
    float mMiddleRange;        // +0x5C, column 「中距離」 of ai_table.csv
    float mFarRange;           // +0x60, column 「遠距離」 of ai_table.csv
    float mParams[9];          // +0x64, column 「パラメータ1」 and the columns 「2」 to 「9」 after it
    int mJob;                  // +0x88, column 「職業」, values see JOB_SWORD
    int mTargetType;           // +0x8C, column 「ターゲットタイプ」, 0 or 1
};

CharaParam* GetCharaParam(const char* name);               // 0x8020A81C, the first record if there is none

const CharaIdTable* GetCharaIdTableFromCharaId(int id);    // 0x8020924C, 0 if there is none
const CharaIdTable* GetCharaIdTableFromIndex(int index);   // 0x80209294
int GetCharaIdTableSize();                                 // 0x802092F8

int GetCharaIdFromPlayerType(int type);                    // 0x80219544
// Distance that a character moves with a motion, sizeof 0x8. The type name is descriptive.
struct MotionSpeed {
    unsigned int mNameCrc;  // +0x00
    float mSpeed;           // +0x04, column 「1フレームの移動距離」 of chara_motion_param.csv
};

// Hits of an attack motion, sizeof 0x58. The type name is descriptive.
struct MotionAttack {
    unsigned int mNameCrc;     // +0x00
    int mCount;                // +0x04, number of hits
    float mStart[4];           // +0x08, first frame of each hit
    float mEnd[4];             // +0x18, last frame of each hit
    int mHitEffectNos[4];      // +0x28
    int mDamageMotionNos[4];   // +0x38, motion number of db::GetMotionIdFromMotionName or -1
    int mKnockdownMotionNos[4];  // +0x48, column 「Knockdown1」 to 「Knockdown4」, motion number or -1
};

// Ids of characters that the code compares with. The names are the words of the fourth column of chara_id_table_xx.u16
// (ELZA, KANAN, ...) or translate its other titles.
enum {
    CHARA_ID_ELZA = 1,                           // ELZA
    CHARA_ID_ELZA_MARK = 2,                      // 「エルザ（痣あり）」
    CHARA_ID_ELZA_DARK_BLUE_MARK = 3,            // 「エルザ・色黒（青痣）」
    CHARA_ID_ELZA_DARK_WHITE_MARK = 4,           // 「エルザ・色黒（白痣）」
    CHARA_ID_KANAN = 100101,                     // KANAN
    CHARA_ID_AL = 100102,                        // AL, 「カナンＡ（ローブ）」
    CHARA_ID_KANAN_TORN_DRESS = 100103,          // 「カナン（ドレス破いた後）」
    CHARA_ID_KANAN_BALL_DRESS = 100105,          // 「カナン(舞踏会の青ドレス)」
    CHARA_ID_KANAN_WEDDING_DRESS = 100107,       // 「カナン(結婚式の白ドレス)」
    CHARA_ID_KANAN_WEDDING_DRESS_MINI = 100108,  // 「カナン(結婚式の白ドレス・ミニ)」
    CHARA_ID_KANAN_DG016 = 100110,               // 「カナン（dg016イベント用ハイポリモデル）」
    CHARA_ID_QUARK = 100201,                     // QUARK
    CHARA_ID_QUARK_SCABBARD = 100203,            // 「クォーク(腕のアザなし　サヤのみ)」
    CHARA_ID_SEIREN = 100301,                    // SEIREN
    CHARA_ID_YURIS = 100401,                     // YURIS
    CHARA_ID_MANAMIA = 100501,                   // MANAMIA
    CHARA_ID_JACKAL = 100601,                    // JACKAL
    CHARA_ID_TRISTA = 100701,                    // TRISTA
    CHARA_ID_TASHA = 100801,                     // TASHA
    CHARA_ID_JILL = 100901,                      // JILL
    CHARA_ID_ARGANAN = 101001,                   // ARGANAN
    CHARA_ID_LOTTA = 101101,                     // LOTTA
    CHARA_ID_LOTTA_DG019 = 101102,               // 「ロッタ（地下の抜け道用）」
    CHARA_ID_PARTY_FIRST = 199900,               // 「同行中の仲間１」 has 199901: the last two digits are the place in the party
    CHARA_ID_PARTY_LAST = 199999,
    CHARA_ID_BLACK_WIDOW = 200205,               // 「グルグ船・ブラックウィドウ」
    CHARA_ID_LIZARD_BLADE = 200404,              // 「リザードブレイド」
    CHARA_ID_ZESHA = 200561,                     // ZESHA
    CHARA_ID_ZEFA = 200562,                      // ZEFA
    CHARA_ID_KANAN_TORN_DRESS_2 = 200570,        // 「カナン（ドレス・破った後）」
    CHARA_ID_ZOLA = 201004,                      // ZOLA
    CHARA_ID_TASHA_2 = 201353,                   // TASHA
    CHARA_ID_UNDEAD_MAGE_SKULL = 201612,         // 「アンデッドメイジ(しゃれこうべドロップ)」
    CHARA_ID_FALSE_ELZA = 201708,                // 「偽エルザ（ドッペル変身）」
    CHARA_ID_FALSE_QUARK = 201709,               // 「偽クォーク（ドッペル変身）」
    CHARA_ID_FALSE_MANAMIA = 201722,             // 「偽マナミア（ドッペル変身）」
    CHARA_ID_FALSE_YURIS = 201723,               // 「偽ユーリス（ドッペル変身）」
    CHARA_ID_FALSE_FRIEND_FIRST = 201750,  // 「再訪用偽仲間1（ドッペル変身）」 has 201751: the last digit is the place in the party
    CHARA_ID_FALSE_FRIEND_LAST = 201759,
    CHARA_ID_RURI_KNIGHT = 203001,               // 「ルリ兵士:瑠璃城潜入」
    CHARA_ID_SUMMONED_GURG_GUARD = 203900,       // 「グルグガード(サモンドロップ)」
    CHARA_ID_YURIS_2 = 203922,                   // YURIS
    CHARA_ID_MANAMIA_2 = 203923,                 // MANAMIA
    CHARA_ID_JACKAL_2 = 203924,                  // JACKAL
    CHARA_ID_SUMMONED_GURG_HEALER = 203932,      // 「グルグヒーラー(サモン用)」
    CHARA_ID_ZANGURG = 300501,                   // ZANGURG
    CHARA_ID_GHOUL = 301001,                     // GHOUL, 「グール：盗賊団の蔵」
    CHARA_ID_DOPPELGANGER = 301701,              // DOPPEL GANGER
    CHARA_ID_KRAKEN = 302301,                    // KRAKEN
    CHARA_ID_JILL_LAST_FORM = 303706,            // 「ジル最終形態（剣を鞘から抜いた）」
    CHARA_ID_LAST_COCOON_QUADRUPED = 303903,     // 「繭の魔物（第三形態・四つ足）」
    CHARA_ID_MAD_KRAKEN = 304201,                // MAD KRAKEN
    CHARA_ID_TIMID_MAN = 600802,                 // 「気弱な男性」
    CHARA_ID_MP_ELZA = 700000,                   // the characters of the multiplayer mode begin here
    CHARA_ID_MP_QUARK = 700001,
    CHARA_ID_MP_SEIREN = 700002,
    CHARA_ID_MP_YURIS = 700003,
    CHARA_ID_MP_JACKAL = 700004,
    CHARA_ID_MP_MANAMIA = 700005,
    CHARA_ID_MP_KANAN = 700006,
    CHARA_ID_MP_TASHA = 700007,
    CHARA_ID_MP_TRISTA = 700008,
    CHARA_ID_MP_LIZARD_ELITE = 700013,
    CHARA_ID_MP_GURG_GUARD = 700014,
    CHARA_ID_MP_GURG_MAGE = 700015,
    CHARA_ID_MP_GURG_ELITE = 700016,
    CHARA_ID_MP_ZESHA = 700017,
    CHARA_ID_MP_ZEFA = 700018,
    CHARA_ID_MP_UNDEAD_W_SWORD = 700019,
    CHARA_ID_MP_UNDEAD_MAGE = 700020,
    CHARA_ID_MP_ZANGURG = 700022,
    CHARA_ID_MP_BERITH = 700023,                 // BERITH, 「神獣　ベリト」
    CHARA_ID_MP_END = 700026,
    CHARA_ID_MP_KRAKEN = 700104
};

// Types of the players. CanEquipWeapon tests the bits that LoadArmsParam sets for the texts "elza", "yuris", "kanan",
// "quark", "seiren", "manamia" and "jackal"; the names from 7 on are descriptive, after the character ids of
// GetCharaIdFromPlayerType.
enum {
    PLAYER_TYPE_ELZA = 0, PLAYER_TYPE_KANAN = 1, PLAYER_TYPE_QUARK = 2, PLAYER_TYPE_SEIREN = 3, PLAYER_TYPE_YURIS = 4,
    PLAYER_TYPE_MANAMIA = 5, PLAYER_TYPE_JACKAL = 6, PLAYER_TYPE_TRISTA = 7, PLAYER_TYPE_TASHA = 8, PLAYER_TYPE_AL = 9,
    PLAYER_TYPE_KANAN_TORN_DRESS = 10, PLAYER_TYPE_LOTTA = 11, PLAYER_TYPE_KANAN_BALL_DRESS = 12,
    PLAYER_TYPE_QUARK_SCABBARD = 13, PLAYER_TYPE_LOTTA_DG019 = 14
};

int GetPlayerTypeFromCharaId(int id);                      // 0x80219558, -1 if it is no player character

}  // namespace db

// Copies at most 0x100 characters to buffer + position, stores the address and returns the next position.
// 0x802089C4, name descriptive
int ReadTextCell(const wchar_t** text, const wchar_t* cell, wchar_t* buffer, int position);
// 0x80204958, name descriptive: reads /boot/ai_table.csv
void LoadAITable();
// 0x80209300, name descriptive: reads /boot/chara_motion_param.csv
void LoadCharaMotionParam();
const db::MotionAttack* FindMotionAttack(const char* motionName);  // 0x802097C4, name descriptive: 0 if there is none
const db::MotionSpeed* FindMotionSpeed(const char* motionName);  // 0x802096A8, name descriptive: 0 if there is none
// 0x80208748, name descriptive: kind of an id name: 1 "np", "an", 2 "em", 3 "fr", 0 "pc", 5 others
int GetCharaTypeFromName(const char* name);
// 0x802088A4, name descriptive: converts to Shift-JIS, returns the length
int ConvertToSjis(char* dest, const wchar_t* text, int size);
// 0x80208A3C, name descriptive: like 0x802089C4
int ReadSjisCell(char** text, const wchar_t* cell, char* buffer, int position);
// 0x80208B70, name descriptive: the same without converting
int ReadTextCell(const char** text, const char* cell, char* buffer, int position);
void LoadCharaIdTable();  // 0x80208BE0, name descriptive: reads /boot/chara_id_table_xx.u16
void LoadCharaIdTable(const char* fileName);  // 0x80208BE8, name descriptive
int GetCharaIdFromName(const char* name);  // 0x80209120, name descriptive: id of "xxNNN_NN": NNN * 100 + NN
int GetCharaIdFromName(const wchar_t* name);  // 0x80209184, name descriptive
// 0x802092C0, name descriptive: path of the character file
bool GetCharaFilePath(char* path, const char* name);
// 0x802091E8, name descriptive: 0 if there is none
const db::CharaIdTable* GetCharaIdTableFromPlayerType(int playerType);
// 0x80209960, name descriptive: reads /boot/chara_param.csv
void LoadCharaParam();
CharaParam* GetCharaParamFromPlayerType(int playerType);         // 0x8020A888, name descriptive: 0 if there is none
// 0x80210220, name descriptive: the first record if there is none
const HateParam* GetHateParam(int number);
const db::AITable* FindAITable(int category, int number);        // 0x80204E04, name descriptive: 0 if there is none
// 0x80219160, name descriptive: 0 if there is none
const PlayerSkillParam* GetPlayerSkillParam(int playerType, int level);
// 0x80219074, name descriptive: the same for the type and level of the character
const PlayerSkillParam* GetPlayerSkillParam(const CharaTask* chara);
// 0x8021921C, name descriptive: id of PlayerSkillParam::mSkills at its level, or 0
int GetPlayerSkillId(const CharaTask* chara, int index);
// 0x80218BD4, name descriptive: reads /boot/player_param.csv
void LoadPlayerParam();
// 0x8020FDEC, name descriptive: reads /boot/hate_param.csv
void LoadHateParam();
// 0x80219344, name descriptive: of PlayerSkillParam::mSkills at its level, or 0
const db::Skill* GetCharaSkill(const CharaTask* chara, int index);

#endif  // DB_CHARAPARAM_H
