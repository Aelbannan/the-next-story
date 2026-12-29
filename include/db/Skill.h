#pragma once
#ifndef DB_SKILL_H
#define DB_SKILL_H

// Type names are in LastWorld_tools.rso (db::Skill, db::SkillBase, db::SkillBase::Condition, ...).
// The names of the members are descriptive. Offsets and types come from the
// constructor 0x8021A4E0 and the parser 0x80219F84, which reads one column after the other.
namespace atn {
class Csv;
class CsvU;
}  // namespace atn

namespace db {

// Ids of the records of skill_param.csv that the code itself uses, not all of them. The names translate the titles
// 「スキル名」 and the remarks beside them.
enum {
    SKILL_ID_HEAL_ENEMY = 7,
    SKILL_ID_HEAL_ENEMY_SMALL = 10,
    SKILL_ID_DIFFUSE_HEAL = 12,
    SKILL_ID_HEAL_DOPPELGANGER = 13,
    SKILL_ID_HEAL_FRIEND_LONG = 16,
    SKILL_ID_HEAL_ENEMY_WEAK = 17,
    SKILL_ID_HEAL_FRIEND_TRIAL_3 = 18,
    SKILL_ID_DIFFUSE_RECOVER = 19,
    SKILL_ID_HEAL_FRIEND_TRIAL_4 = 20,
    SKILL_ID_FLARE_ENEMY = 101,
    SKILL_ID_ACID_PEEL = 116,
    SKILL_ID_DIFFUSE_FLARE = 130,
    SKILL_ID_DIFFUSE_PROMINENCE = 131,
    SKILL_ID_DIFFUSE_FREEZE = 133,
    SKILL_ID_DIFFUSE_BLIZZARD = 134,
    SKILL_ID_DIFFUSE_FLARE_WEAK = 136,
    SKILL_ID_DIFFUSE_FREEZE_WEAK = 137,
    SKILL_ID_DIFFUSE_HEAL_ENEMY = 138,
    SKILL_ID_DIFFUSE_PROMINENCE_WEAK = 143,
    SKILL_ID_DIFFUSE_BLIZZARD_WEAK = 144,
    SKILL_ID_DIFFUSE_HOLY = 150,
    SKILL_ID_DIFFUSE_SHINING = 151,
    SKILL_ID_DIFFUSE_PLANT = 153,
    SKILL_ID_DIFFUSE_FOREST = 154,
    SKILL_ID_DIFFUSE_HOLY_WEAK = 156,
    SKILL_ID_DIFFUSE_PLANT_WEAK = 157,
    SKILL_ID_DIFFUSE_SHINING_WEAK = 160,
    SKILL_ID_DIFFUSE_FOREST_WEAK = 161,
    SKILL_ID_TACKLE = 164,
    SKILL_ID_MELEE = 200,
    SKILL_ID_WALL_CLING_SLASH = 201,
    SKILL_ID_SLASH = 203,
    SKILL_ID_THRUST_MURUU = 204,
    SKILL_ID_VERTICAL_SLICE = 205,
    SKILL_ID_GUARD_COUNTER = 208,
    SKILL_ID_THRUST_SPIDER = 209,
    SKILL_ID_THRUST_KRAKEN = 213,
    SKILL_ID_FINISHING_SLASH = 226,
    SKILL_ID_FINISHING_LAUNCH = 227,
    SKILL_ID_GUARD_COUNTER_ENEMY = 229,
    SKILL_ID_PARALYSIS_ARROW_ENEMY = 305,
    SKILL_ID_ARROW = 307,
    SKILL_ID_SILVER_ARROW = 308,
    SKILL_ID_GARGOYLE_KILLER = 310,
    SKILL_ID_GARGOYLE_BOMB = 311,
    SKILL_ID_BURST_ARROW_ENEMY = 313,
    SKILL_ID_LIZARD_SCOUT_BOMB = 315,
    SKILL_ID_BURST_ARROW = 316,
    SKILL_ID_STICKY_ARROW_ENEMY = 322,
    SKILL_ID_CHARM_ARROW = 324,
    SKILL_ID_BURST_ARROW_2 = 326,
    SKILL_ID_PRANK_ARROW = 327,
    SKILL_ID_FIREWORK_ARROW_1 = 328,
    SKILL_ID_FIREWORK_ARROW_3 = 330,
    SKILL_ID_DESTRUCT_ARROW = 346,
    SKILL_ID_OVERDRIVE_EXPLOSION = 502,
    SKILL_ID_GATHERING_EXPLOSION_1 = 503,
    SKILL_ID_GATHERING_EXPLOSION_2 = 504,
    SKILL_ID_GATHERING_EXPLOSION_3 = 505,
    SKILL_ID_GATHERING_CHAIN_SHOT_1 = 506,
    SKILL_ID_GATHERING_CHAIN_SHOT_2 = 507,
    SKILL_ID_GATHERING_CHAIN_SHOT_3 = 508,
    SKILL_ID_RED_GATHERING_EXPLOSION_1 = 513,
    SKILL_ID_RED_GATHERING_EXPLOSION_2 = 514,
    SKILL_ID_RED_GATHERING_EXPLOSION_3 = 515,
    SKILL_ID_RED_GATHERING_CHAIN_SHOT_1 = 516,
    SKILL_ID_RED_GATHERING_CHAIN_SHOT_3 = 518,
    SKILL_ID_MP_LEADER_COMMAND = 625,
    SKILL_ID_SPIDER_NEEDLE = 1010,
    SKILL_ID_SPIDER_CLAW = 1011,
    SKILL_ID_SPIDER_CHARGE = 1013,
    SKILL_ID_PALM_CRAB_NEEDLE = 1015,
    SKILL_ID_PALM_CRAB_CHARGE = 1016,
    SKILL_ID_PALM_CRAB_REGENERATION = 1024,
    SKILL_ID_SMALL_GOLEM_SPEAR_THROW = 1030,
    SKILL_ID_SMALL_GOLEM_SWEEP = 1031,
    SKILL_ID_BIG_GOLEM_SPEAR_THROW = 1032,
    SKILL_ID_BIG_GOLEM_SWEEP = 1033,
    SKILL_ID_OGRE_ATTACK = 1040,
    SKILL_ID_OGRE_SWING = 1041,
    SKILL_ID_OGRE_SPIT = 1042,
    SKILL_ID_LESSER_SHADE_SHADES = 1104,
    SKILL_ID_LESSER_SHADE_SWING = 1105,
    SKILL_ID_MURUU_SLAM = 1204,
    SKILL_ID_MURUU_MOVE = 1205,
    SKILL_ID_VERTICAL_SLICE_ARENA_3 = 1216,
    SKILL_ID_DARK_SERVANT_VERTICAL_SLASH = 1250,
    SKILL_ID_DARK_SERVANT_HORIZONTAL_SLASH = 1251,
    SKILL_ID_DARK_SERVANT_ATTACK_ALL = 1252,
    SKILL_ID_DARK_SERVANT_BREATH = 1253,
    SKILL_ID_MAGIC_COFFIN_DRAIN = 1350,
    SKILL_ID_MAGIC_COFFIN_RUSH = 1351,
    SKILL_ID_MAGIC_COFFIN_SHADE_BEAM = 1352,
    SKILL_ID_COCOON_SWING = 1400,
    SKILL_ID_COCOON_SWORD = 1401,
    SKILL_ID_COCOON_TACKLE = 1402,
    SKILL_ID_COCOON_CALL_FRIENDS = 1404,
    SKILL_ID_COCOON_SWING_STRONG = 1410,
    SKILL_ID_COCOON_SWORD_STRONG = 1411,
    SKILL_ID_COCOON_TACKLE_STRONG = 1412,
    SKILL_ID_LAST_COCOON_MIND_NOISE = 1450,
    SKILL_ID_LAST_COCOON_NEEDLE = 1451,
    SKILL_ID_LAST_COCOON_NEEDLES = 1452,
    SKILL_ID_LAST_COCOON_QUADRUPED_ATTACK = 1460,
    SKILL_ID_LAST_COCOON_QUADRUPED_LANDING = 1461,
    SKILL_ID_LAST_COCOON_IMAGO_TACKLE = 1462,
    SKILL_ID_LAST_COCOON_IMAGO_SWORD = 1463,
    SKILL_ID_LAST_COCOON_IMAGO_SWING = 1464,
    SKILL_ID_LAST_COCOON_QUADRUPED_SWORD_THROW = 1466,
    SKILL_ID_THRUST_LAST_COCOON = 1468,
    SKILL_ID_GUILLOTINE_LAST_COCOON = 1469,
    SKILL_ID_MP_COCOON_TACKLE = 1470,
    SKILL_ID_MP_COCOON_SWING = 1471,
    SKILL_ID_MP_COCOON_RUSH = 1472,
    SKILL_ID_MP_COCOON_LANDING = 1473,
    SKILL_ID_MP_COCOON_RAGE = 1474,
    SKILL_ID_MP_COCOON_KILL_HELPERS = 1475,
    SKILL_ID_MP_COCOON_SWORD = 1477,
    SKILL_ID_ZANGURG_ATTACK = 1500,
    SKILL_ID_ZANGURG_FLARE_DG006 = 1502,
    SKILL_ID_ZESHA_JUMP_SLASH = 1506,
    SKILL_ID_ZESHA_SHOCK_WAVE = 1507,
    SKILL_ID_ZEFA_THUNDER = 1510,
    SKILL_ID_ZESHA_LIGHT_SWORD = 1511,
    SKILL_ID_ZESHA_MELEE = 1512,
    SKILL_ID_ZESHA_GROUND_BREAK = 1513,
    SKILL_ID_ZESHA_DAMAGE_CIRCLE = 1514,
    SKILL_ID_ZEFA_REFLECT_FIRE = 1517,
    SKILL_ID_ZEFA_REFLECT_ICE = 1518,
    SKILL_ID_ZEFA_REFLECT_FOREST = 1519,
    SKILL_ID_ZEFA_REFLECT_HOLY = 1520,
    SKILL_ID_LAST_ZANGURG_MELEE = 1550,
    SKILL_ID_LAST_ZANGURG_NEEDLE = 1551,
    SKILL_ID_LAST_ZANGURG_COMBO_1 = 1552,
    SKILL_ID_LAST_ZANGURG_COMBO_2 = 1553,
    SKILL_ID_LAST_ZANGURG_COMBO_3 = 1554,
    SKILL_ID_LAST_ZANGURG_SHIELD = 1555,
    SKILL_ID_LAST_ZANGURG_RUSH = 1557,
    SKILL_ID_LAST_ZANGURG_METEOR = 1558,
    SKILL_ID_LAST_ZANGURG_NEEDLE_2 = 1559,
    SKILL_ID_LAST_ZANGURG_GROUND = 1561,
    SKILL_ID_LAST_ZANGURG_SWORD_THUNDER = 1562,
    SKILL_ID_LAST_ZANGURG_SWORD_THROW = 1563,
    SKILL_ID_LAST_ZANGURG_COUNTER = 1564,
    SKILL_ID_LAST_ZANGURG_BURST = 1565,
    SKILL_ID_LAST_ZANGURG_SLAM = 1566,
    SKILL_ID_GURG_BEAST_RUSH = 1600,
    SKILL_ID_GHOUL_ATTACK = 1610,
    SKILL_ID_GHOUL_ALL_AROUND = 1611,
    SKILL_ID_GHOUL_SHOCK_WAVE = 1612,
    SKILL_ID_GHOUL_ROLL = 1613,
    SKILL_ID_GHOUL_BLOW_OFF = 1614,
    SKILL_ID_THRUST_GHOUL_HEAD = 1624,
    SKILL_ID_WAR_LION_ATTACK = 1650,
    SKILL_ID_WAR_LION_LANDING = 1651,
    SKILL_ID_WAR_LION_CHARGE = 1652,
    SKILL_ID_WAR_LION_PRESS = 1653,
    SKILL_ID_UNDERGROUND_QUEEN_JUMP = 1660,
    SKILL_ID_UNDERGROUND_QUEEN_ROAR = 1661,
    SKILL_ID_UNDERGROUND_QUEEN_RUSH = 1662,
    SKILL_ID_WHITE_LEOPARD_RUSH = 1670,
    SKILL_ID_WHITE_LEOPARD_CLAW_WEAK = 1671,
    SKILL_ID_WHITE_LEOPARD_CLAW_MIDDLE = 1672,
    SKILL_ID_WHITE_LEOPARD_CLAW_STRONG = 1673,
    SKILL_ID_DAMAGE_CIRCLE_TRIAL = 1684,
    SKILL_ID_NECROMANCER_POISON = 1693,
    SKILL_ID_SKELETON_THROW = 1695,
    SKILL_ID_ANCIENT_SUMMON = 1730,
    SKILL_ID_PIE = 1750,
    SKILL_ID_HEAL_DOPPELGANGER_2 = 1752,
    SKILL_ID_KRAKEN_FOOT_SWING = 1810,
    SKILL_ID_MP_KRAKEN_SHADES_SIGN = 1814,
    SKILL_ID_KRAKEN_THUNDER = 1815,
    SKILL_ID_DEFENSE_LASER = 1902,
    SKILL_ID_BIT_BEAM_REFLECTION = 1903,
    SKILL_ID_QUARK_EVENT_HEAL = 1920,
    SKILL_ID_QUARK_SONIC_WAVE = 1925,
    SKILL_ID_QUARK_DEATH_RAIN = 1933,
    SKILL_ID_QUARK_DEATH_RAIN_2 = 1935,
    SKILL_ID_CANNONBALL = 2000,
    SKILL_ID_CANNONBALL_UNDERGROUND_QUEEN = 2009,
    SKILL_ID_ELECTRIC_SHOCK = 2014,
    SKILL_ID_FLOATING_MINE = 2024,
    SKILL_ID_HEAL_CANNONBALL = 2028,
    SKILL_ID_SOUL_EXPLOSION = 2033,
    SKILL_ID_FLARE_CIRCLE_ENEMY = 3007,
    SKILL_ID_CORPSE_BOMB = 4002,
    SKILL_ID_COFFIN_EXPLOSION = 4004,
    SKILL_ID_ZESHA_COMBO = 4010,
    SKILL_ID_DIFFUSE_ACCELERATE = 5013,
    SKILL_ID_ACCELERATE = 6004,
    SKILL_ID_OVERDRIVE = 6005,
    SKILL_ID_LEVEL_BOOST = 6011,
    SKILL_ID_REVIVE = 6015,
    SKILL_ID_SONIC_BLADE = 6021,
    SKILL_ID_FLARE_BLADE = 6023,
    SKILL_ID_DEATH_SENTENCE = 6024,
    SKILL_ID_FULL_COUNTER = 6025,
    SKILL_ID_BERSERKER_SEIREN = 6031,
    SKILL_ID_BARBARIAN = 6032,
    SKILL_ID_SHADOW_STITCH = 6033,
    SKILL_ID_BIG_BANG = 6042,
    SKILL_ID_METEOR = 6043,
    SKILL_ID_ABSOLUTE_ZERO = 6044,
    SKILL_ID_GIGA_HOLY = 6045,
    SKILL_ID_SHINING_TENSION = 6046,
    SKILL_ID_ANCIENT_BARRIER = 6047,
    SKILL_ID_BIG_BANG_LOOK = 6049,
    SKILL_ID_WEAPON_INNER_EXPLOSION = 9001,
    SKILL_ID_WEAPON_THUNDER = 9002,
    SKILL_ID_WEAPON_GRANDA = 9003,
    SKILL_ID_WEAPON_BURST_ARROW = 9004,
    SKILL_ID_DEBUG_KILL = 10000,
    SKILL_ID_REVIVAL = 10001,
    SKILL_ID_REVIVAL_SKELETON = 10002,
    SKILL_ID_FLARE_SMALL = 20104,
    SKILL_ID_HOLY_CIRCLE = 20201,
    SKILL_ID_SHINING_CIRCLE = 20202,
    SKILL_ID_FLARE_CIRCLE = 20204,
    SKILL_ID_PROMINENCE_CIRCLE = 20205,
    SKILL_ID_FREEZE_CIRCLE = 20207,
    SKILL_ID_BLIZZARD_CIRCLE = 20208,
    SKILL_ID_PLANT_CIRCLE = 20210,
    SKILL_ID_FOREST_CIRCLE = 20211,
    SKILL_ID_HEAL = 20216,
    SKILL_ID_RECOVER = 20217,
    SKILL_ID_DIFFUSE_HOLY_CIRCLE = 20320,
    SKILL_ID_FULL_GUARD = 20411,
    SKILL_ID_BERSERKER = 20413,
    SKILL_ID_POWER_HIT = 20414,
    SKILL_ID_CURE_BOOST = 20415,
    SKILL_ID_POWER_CHAIN = 20416,
    SKILL_ID_ONLINE_INVINCIBLE = 20417,
    SKILL_ID_ONLINE_SHINING_CIRCLE = 20425,
    SKILL_ID_ONLINE_DIFFUSE_SHINING = 20426,
    SKILL_ID_ONLINE_DIFFUSE_SHINING_WEAK = 20427,
    SKILL_ID_ONLINE_ANCIENT_BARRIER = 20428,
    SKILL_ID_ONLINE_FOREST_CIRCLE = 20432,
    SKILL_ID_ONLINE_DIFFUSE_FOREST = 20433,
    SKILL_ID_ONLINE_DIFFUSE_FOREST_WEAK = 20434,
    SKILL_ID_ONLINE_CANNONBALL = 22000,
    SKILL_ID_HEAL_HELP = 30000,
    SKILL_ID_HEAL_CIRCLE_NAME = 30001,
    SKILL_ID_RECOVER_CIRCLE_NAME = 30002
};

namespace itm {

// Effect of an item that raises a value for good. The name of the type is in LastWorld_tools.rso, those of the values
// are the words behind the numbers in the column 「ドーピングタイプ」 of item_param.csv. The file does not use 8 and 9;
// GameUI::StartItemGet shows ID_DOPING_SKILL_HASTE and ID_DOPING_SKILL_GATHERING for them.
enum DOPING_TYPE {
    DOPING_TYPE_NONE = 0,
    DOPING_TYPE_PATK = 1,
    DOPING_TYPE_PDEF = 2,
    DOPING_TYPE_MATK = 3,
    DOPING_TYPE_MDEF = 4,
    DOPING_TYPE_SPD = 5,
    DOPING_TYPE_HP = 6,
    DOPING_TYPE_SKILL_HASTE = 8,
    DOPING_TYPE_SKILL_GATHERING = 9,
    DOPING_TYPE_ARROW_DAMAGE = 11
};

}  // namespace itm

// Common part of skill_param.csv and item_param.csv, sizeof 0xBC.
struct SkillBase {
    // Values of mKind. Names descriptive.
    enum {
        KIND_SKILL = 0,
        KIND_ITEM = 1,
        KIND_NONE = 2    // until one of them sets it
    };
    // Values of mLaunchKind. Names descriptive, from the paths of Bullet, HomingBullet, SkillEffect and ControlMagic;
    // the constructor sets 10.
    enum {
        LAUNCH_TARGET = 0,           // at the target
        LAUNCH_THROW = 1,            // flies in a curve
        LAUNCH_STRAIGHT = 2,
        LAUNCH_PLACE = 3,            // a circle on the ground
        LAUNCH_OWNER = 4,            // around the one who uses it
        LAUNCH_THROW_PLACE = 5,      // in a curve, then a circle where it falls
        LAUNCH_DIFFUSE = 6,          // a piece of a diffused magic
        LAUNCH_DIFFUSE_CIRCLES = 7,  // the skills 「拡散」, use up the circles
        LAUNCH_HOMING = 8,
        LAUNCH_PIERCE = 9            // is not stopped by a hit
    };
    // Indexes of mAttributes, CharaParamBase::mAttributes and mAttributeResists, also the numbers in AttackInfo,
    // PopupTask and Em101ElderZesya. The order is another one than that of CharaParam::ATTRIBUTE_; AddWeaponAttributes
    // turns one into the other. Names descriptive, after CharaParam::ATTRIBUTE_ and the layouts ui_damage_fire.d2a and
    // so on of PopupTask.
    enum {
        ELEMENT_FIRE = 0, ELEMENT_ICE = 1, ELEMENT_WIND = 2, ELEMENT_FOREST = 3, ELEMENT_HOLY = 4, ELEMENT_DARK = 5,
        ELEMENT_STAR = 6, ELEMENT_NUM = 7
    };
    struct Effect {  // sizeof 0x60, copied as a block at 0x80597880
        // Values of mTargetType. Names descriptive, from SkillEffect::IsTarget and BattleTask; 1 is tested together
        // with 2 and 3 together with 4, 5 is for all, the constructor sets 6.
        enum { TARGET_OWNER = 0, TARGET_FRIENDS = 2, TARGET_ENEMIES = 4 };
        int mDamage;                // +0x00
        int mDamageRand;            // +0x04
        int mMagicDamage;           // +0x08
        int mMagicDamageRand;       // +0x0C
        int mLifeOrLevelNum;        // +0x10, column 「レベルダメージ」, lives that it gives or levels that it takes
        float mAtkRate;             // +0x14
        float mMAtkRate;            // +0x18
        float mDefRate;             // +0x1C
        float mMDefRate;            // +0x20
        float mDamageRate;          // +0x24
        int mKnockBackPower;        // +0x28, column 「効果：ノックバック力」 of skill_param.csv
        float mRange;               // +0x2C, column 「効果：間合い補正（近距離射程）」 of skill_param.csv
        float mDistance;            // +0x30, column 「効果：遠距離射程」 of skill_param.csv
        int mBulletNum;             // +0x34, column 「効果：発射数」, added to CharaTask +0xFB4 for every shot
        float mBulletSpeed;         // +0x38, column 「効果：投射スピード」 of skill_param.csv
        float mAngle;               // +0x3C, column 「効果：角度」, converted from degrees by atn::math::DegreeToRadian
        float mWidth;               // +0x40, column 「効果：最大幅」 of skill_param.csv
        float mRadius;              // +0x44, column 「効果：半径」 of skill_param.csv
        int mDuration;              // +0x48, column 「効果：時間」, 100 by default
        int mEffectDelay;           // +0x4C, column 「効果：効果ディレイ」, only Skill has a column for it
        int mTargetType;            // +0x50, column 「効果：対象」, TARGET_, 6 by default
        int mInterval;              // +0x54, column 「効果：攻撃間隔」, frames chr::ControlShoot waits after the shot
        int mSubSkillId;            // +0x58, column 「効果：付随マップ継続スキル」 of skill_param.csv
        int mLinkSkillId;  // +0x5C, column 「リンクスキル」, skill that follows when it hits; only Skill has a column for it

        float GetMAtkRate() const { return mMAtkRate; }  // inlined in CalcDamage
    };

    struct Condition {  // one column "a:b"
        // 0x80151168, weak: are all bits of mask set? The name and the int are in LastWorld_tools.rso.
        bool Check(int mask) const { return (mFlags & mask) == mask; }

        unsigned int mFlags;        // +0x00, one column "a:b" together with mTime
        int mTime;                  // +0x04
    };

    // The debug symbols of LastWorld_tools.rso have these two between Condition and Doping. The size of their records
    // says that each has a single member.
    struct StatusChange {
        int mRates[4];              // +0x00, one column, separated: attack, defense, HP and MP recovery
    };

    struct Hate {
        int mValue;                 // +0x00, column 「HATE：詠唱したときにあがる」 of skill_param.csv
    };

    struct Doping {
        int mKind;                  // +0x00, itm::DOPING_TYPE, only Item has a column for it
        float mValue;               // +0x04, only Item has a column for it
    };

    SkillBase();  // 0x8021A4E0

    // 0x80219F84, name descriptive: reads the common columns. buffer and text are the memory for the texts of all
    // records, the last two parameters count what is used of them.
    void ReadParam(atn::Csv& csv, int version, char* buffer, wchar_t* text, int& bufferSize, int& textSize);
    // 0x80219F1C, name descriptive: adds the space for the two texts of one record.
    static void CountTextSize(atn::CsvU& csv, int& bufferSize, int& textSize);
    // 0x8021A5F8, name descriptive: reads the two texts.
    void ReadText(atn::CsvU& csv, int version, char* buffer, wchar_t* text, int& bufferSize, int& textSize);

    signed char mKind;           // +0x00, KIND_
    // Values of mType (column of skill_param.csv), names descriptive from the uses; SkillBase starts with 12.
    enum {
        TYPE_ATTACK = 0,
        TYPE_MAGIC = 1,
        TYPE_RECOVER = 2,         // undoes conditions
        TYPE_SUPPORT = 3,
        TYPE_MAGIC_CIRCLE = 4,    // the same three with a circle on the ground (SkillEffect)
        TYPE_RECOVER_CIRCLE = 5,
        TYPE_SUPPORT_CIRCLE = 6
    };
    // Bits of mFlags (column 「特殊効果」 of skill_param.csv), names descriptive from the uses. The other bits are not clear.
    enum {
        FLAG_NO_DAMAGE = 0x1,               // while it works, hits do no damage to the character
        FLAG_NO_MAGIC_RATE = 0x2,           // mStatusChange.mRates[0] does not count for the magic attack
        FLAG_IGNORE_GUARD = 0x4,            // no guard and no reflection against it
        FLAG_DRAIN = 0x8,                   // the attacker gets half of the damage
        FLAG_POWERFUL = 0x20,               // mostly the strong skills: own count down, full linked skill, heals lives
        FLAG_NO_DIFFUSE = 0x40,             // the magic circle cannot be diffused
        FLAG_RANDOM_CONDITION = 0x80,       // one of the conditions, by chance
        FLAG_INSTANT_CONDITION = 0x100,     // condition without the resistance time
        FLAG_PERMANENT_CONDITION = 0x200,   // condition without an end
        FLAG_AVOID_HIDE = 0x400,            // misses a character that hides
        FLAG_HASTE = 0x2000,                // the character acts faster while it works
        FLAG_ALWAYS_HIT = 0x4000,           // hits in every action of the target
        FLAG_SLIP = 0x8000,                 // the bullet leaves a slippery floor
        FLAG_HIT_AT_END = 0x10000,          // the bullet also hits at the end of its way
        FLAG_HIT_NPC = 0x20000,             // also hits characters that nothing else hits
        FLAG_USE_TENSION = 0x40000,         // costs the tension, not MP
        FLAG_NO_DAMAGE_POPUP = 0x80000,     // no number at the target
        FLAG_AURA = 0x100000,               // the circle moves with its user and ends when the user is disabled
        FLAG_NO_CONDITION_POPUP = 0x200000, // no text for the condition
        FLAG_REFLECT_SHOTS = 0x400000,      // the magic circle throws shots back
        FLAG_TAKE_CIRCLES = 0x800000,       // takes over the magic circles of the enemies
        FLAG_AI_IGNORE = 0x1000000,         // the AI does not walk to the magic circle
        FLAG_DIFFUSION = 0x2000000,         // the skills 「拡散」 of skill_param.csv; SP_TYPE_DIFFUSIONX counts
        FLAG_COMBO = 0x4000000,             // hits always continue a combo, which lasts longer
        FLAG_EXPLOSION_HIT_EFFECT = 0x8000000,  // the explosion plays the effect of a hit
        FLAG_IGNORE_NO_DAMAGE = 0x10000000, // works against FLAG_NO_DAMAGE
        FLAG_GUARD_PUSH = 0x20000000,       // a guard is pushed back faster
        FLAG_STRONG_ATTRIBUTE = 0x40000000  // sets AttackInfo::FLAG_STRONG_ATTRIBUTE
    };

    signed char mType;           // +0x01, column 「カテゴリ」, column 5; see the tests below
    signed char mLaunchKind;     // +0x02, column 「軌道」, LAUNCH_
    signed char mSuccessRate;    // +0x03, column 「成功率」, always 100 in an Item (0x80210ACC)
    int mId;                     // +0x04, column 1; the key of db::GetSkill and db::GetItem
    const wchar_t* mName;        // +0x08, first column of the text file; menus show it as the name
    const wchar_t* mHelp;        // +0x0C, second column; shown in the help line (CosEditProtector::ExecEquipSelect)
    int mUsePlace;               // +0x10, column 「使用可能場所」, never read
    Effect mEffect;              // +0x14
    float mAttributes[7];        // +0x74, column 「属性：値（炎：氷：風：水）」, one column, separated
    Condition mCondition;        // +0x90, column 「状態異常：フラグ」 of skill_param.csv
    StatusChange mStatusChange;  // +0x98
    Hate mHate;                  // +0xA8
    int mFlags;                  // +0xAC, column 「特殊効果」, bit flags, FLAG_
    int mEffectId;               // +0xB0, column 「EffSeパックID」 of skill_param.csv
    Doping mDoping;              // +0xB4
};

// Record of skill_param.csv, sizeof 0xD0.
struct Skill : public SkillBase {
    Skill();  // 0x80219EC4

    int mMPCost;         // +0xBC, column 「消費MP」 of skill_param.csv
    int mCastTime;       // +0xC0, column 「詠唱時間」 of skill_param.csv
    int mHitEffectType;  // +0xC4, column 「ヒットエフェクト」, 1 by default, -1 if the column is empty
    int mWeakSkillId;    // +0xC8, column 「弱スキルID」, the constructor leaves it out
    int mEffectKind;     // +0xCC, column 「効果種別」, never read
};

const Skill* GetSkillList();     // 0x80219EB4
int GetSkillNum();               // 0x80219EBC
const Skill* GetSkill(int id);   // 0x80219E6C, 0 if there is none

}  // namespace db

void LoadSkillParam();                        // 0x8021996C, name descriptive: reads skill_param.csv and its texts
void LoadSkillParamText();                    // 0x80219C30, name descriptive: reads the texts alone
// Tests of SkillBase::mType, false for a null pointer.
// 0x8021A684, name descriptive: attack skill, or attack magic without an area
int IsDirectAttack(const db::SkillBase* skill);
int IsAttackSkill(const db::SkillBase* skill);  // 0x8021A77C, name descriptive: 0
namespace db {
// 0x8021A7A0: 1 to 6. The name is in LastWorld_tools.rso; there SkillDebug starts a skill with StartMagic if it is true
// and else with StartCharge or Attack, so it stands for all kinds of magic.
int IsMagicSkill(const db::SkillBase* skill);
}  // namespace db
int IsAttackMagic(const db::SkillBase* skill);  // 0x8021A888, name descriptive: 1 or 4
int IsHealMagic(const db::SkillBase* skill);  // 0x8021A8D0, name descriptive: 2 or 5
int IsSupportMagic(const db::SkillBase* skill);  // 0x8021A918, name descriptive: 3 or 6
int IsMagicCircle(const db::SkillBase* skill);  // 0x8021A960, name descriptive: 4
int IsRecoverCircle(const db::SkillBase* skill);  // 0x8021A984, name descriptive: 5
int IsSupportCircle(const db::SkillBase* skill);  // 0x8021A9A8, name descriptive: 6
int IsAreaMagic(const db::SkillBase* skill);  // 0x8021A9CC, name descriptive: 4 to 6
// 0x8021AA48, name descriptive: 2 or 5 with FLAG_POWERFUL. It also works on a character that is paused or
// that ignores hits.
int IsForcedHealMagic(const db::SkillBase* skill);

#endif  // DB_SKILL_H
