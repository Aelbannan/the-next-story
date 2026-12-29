#pragma once
#ifndef GLOBALFLAG_H
#define GLOBALFLAG_H

// Numbers of the flags in GameTask::mGlobalFlag that the code itself uses. The event scripts of the maps use many more
// of the 0x1000 flags.

// Names in 「」 are remarks of the developers beside the places that set the flag in the event scripts (*.sc of the maps)
// or column titles; our names translate them. All other names are descriptive: what the code that sets or tests the
// flag does with it.
enum {
    GLOBAL_FLAG_FAVORABILITY_POINTS = 1,           // ten points are one level
    GLOBAL_FLAG_FAVORABILITY_LEVEL = 2,            // -1 for less than -9 points
    GLOBAL_FLAG_ELZA_WALK_SPEED = 3,               // 「エルザの歩き速度」, 1 is slow, 0 normal
    GLOBAL_FLAG_MARK_EFFECT_OFF = 4,               // 「エルザ痣エフェクトＯＦＦ」
    GLOBAL_FLAG_GATHERING_OFF = 5,                 // 「HATE集中」 of 「HATE集中、風魔法を使用不可にする」, also switches off Cure
    GLOBAL_FLAG_WIND_OFF = 6,                      // 「風魔法」 of the same remark, also set with 「飛び出しぎり封印」
    GLOBAL_FLAG_GATHERING_FAR = 10,                // 「HATE集中範囲広げる」
    GLOBAL_FLAG_BATTLE_VOICE_OFF = 11,
    GLOBAL_FLAG_TIMER_ACTIVE = 13,
    GLOBAL_FLAG_TIMER_TIME = 14,
    GLOBAL_FLAG_LEAVE_DUNGEON = 27,                // set by the menus, the script of the map then changes the map
    GLOBAL_FLAG_WALL_CLING_AND_GIMMICKS_OFF = 31,  // 「壁に張り付かないようにする」, 「ギミック反応しない」
    GLOBAL_FLAG_BATTLE_BGM = 32,                   // the music of the battles starts by itself
    GLOBAL_FLAG_CROSSBOW_ANYWHERE = 37,            // 「どこでもボウガン」, 2: only with an arrow that can be used
    GLOBAL_FLAG_SHOOT_AREA = 38,                   // 「上下でダメージを受けないHATEも飛ばない」
    GLOBAL_FLAG_STRONG_WIND = 39,                  // the objects that swing take the second line of their file
    GLOBAL_FLAG_COUNTERS_OFF = 40,                 // nobody makes a guard counter
    GLOBAL_FLAG_LOW_HP_EFFECT = 43,
    GLOBAL_FLAG_TENSION = 44,                      // the tension rises
    GLOBAL_FLAG_MAP_LINK_OFF = 98,                 // 「MAP LINK選択不可能」
    GLOBAL_FLAG_MAP_LINK_STATE = 99,  // 「MAP LINK切り替え」, column 「フラグ値」 of maplink_jump.csv and maplink_disp.csv
    GLOBAL_FLAG_ARROW_SET = 100,                   // number for GetArrowSet
    GLOBAL_FLAG_WALL_SLASH_LOW = 101,              // against Quark: a wall slash goes no higher than 55, own camera
    GLOBAL_FLAG_NO_GAME_OVER = 102,                // the death of the player does not end the game
    GLOBAL_FLAG_ZANGURG_CLIFFHANG = 103,           // a hit against a steep wall: StartCliffhangZanGurg
    GLOBAL_FLAG_WALL_SLASH_FAR = 104,              // a wall slash reaches three times as far
    GLOBAL_FLAG_PLAYER_INFO_MODE = 105,            // which characters the user interface shows
    GLOBAL_FLAG_ROTATE_RING_SHOWN = 106,
    GLOBAL_FLAG_DEFAULT_ARROW = 109,               // item id
    GLOBAL_FLAG_MAGICIAN_NUM = 134,                // magicians in the party
    GLOBAL_FLAG_COMMAND_MODE_OFF = 136,            // switches off SKILL_GROWTH_COMMAND_MODE
    GLOBAL_FLAG_APPRAISAL = 138,                   // 1: the drops are never appraised, 2: always
    GLOBAL_FLAG_PUSHED_NUM = 171,                  // how often a character was pushed, for the scripts
    GLOBAL_FLAG_SHOW_GATHERING = 172,              // shows the sign to use Gathering until its button is pressed
    GLOBAL_FLAG_MAGIC_CIRCLE_NUM = 199,            // magic circles of the party, for the scripts
    GLOBAL_FLAG_ARENA_CLEAR_NUM = 200,
    GLOBAL_FLAG_SEEK_COLLISION_OFF = 206,          // 「ZSEEKのコリジョンチェックOFF」
    GLOBAL_FLAG_CROUCH_OFF = 208,                  // no hiding, no aiming
    GLOBAL_FLAG_WALL_CLING_OFF = 210,              // 「壁に張り付かないようにする」
    GLOBAL_FLAG_RETRY = 212,                       // slower guards after a game over
    // 「宝箱レア制御」 in the scripts of dg019: only the cheaper half of the random equipment
    GLOBAL_FLAG_CHEAP_TREASURE = 213,
    GLOBAL_FLAG_LOTTA_HATE = 214,
    GLOBAL_FLAG_SHOP_B = 215,                      // the second shop for upgrades is open
    GLOBAL_FLAG_PICK_ALONE = 216,                  // an enemy that is alone counts as picked
    GLOBAL_FLAG_WATER_REFLECTION = 217,            // which characters the water reflects
    GLOBAL_FLAG_ARROW_DAMAGE = 218,                // extra damage of the arrows, shown as "Arrow + n / 10"
    GLOBAL_FLAG_UPGRADE_DISCOUNT = 219,            // percent
    GLOBAL_FLAG_HEAD_BUMP_NUM = 248,               // how often Elza bumped his head, for the scripts
    GLOBAL_FLAG_FALL_OVER_NUM = 249,               // how often Elza fell over, for the scripts
    GLOBAL_FLAG_MARKET_STOPPED = 250,              // the prices of the market stay
    GLOBAL_FLAG_MARKET_PRICE = 251,                // first of up to 30, one for each item of the market: MarketEntry
    GLOBAL_FLAG_REVISIT_LEVEL = 281,               // added to the level of the enemies of a revisited dungeon
    GLOBAL_FLAG_RETRY_NUM = 282,                   // makes the enemies weaker
    GLOBAL_FLAG_SECOND_PLAYTHROUGH = 283,          // 1 after the game was finished once
    GLOBAL_FLAG_UPGRADE_TUTORIAL = 284,
    GLOBAL_FLAG_STORY_LOG = 285,                   // number of the text of the story in the save menu
    GLOBAL_FLAG_GATHERING_BURST_OFF = 286,         // switches off SKILL_GROWTH_GATHERING_BURST_1
    GLOBAL_FLAG_GUARD_COUNTER_OFF = 287,           // switches off SKILL_GROWTH_GUARD_COUNTER
    GLOBAL_FLAG_VERTICAL_SLICE_EASE = 288,         // 0 normal, 1 easy, 2 hard
    GLOBAL_FLAG_LOOK_WAIT_TYPE = 289,              // index in sWaitTimes
    GLOBAL_FLAG_DEMO = 290,                        // demo version
    GLOBAL_FLAG_FIXED_EXP = 291,                   // 「経験値固定」
    GLOBAL_FLAG_ELZA_AWAY = 292,                   // this one to MANAMIA_AWAY: the member is not in the menu
    GLOBAL_FLAG_KANAN_AWAY = 293,
    GLOBAL_FLAG_QUARK_AWAY = 294,
    GLOBAL_FLAG_SEIREN_AWAY = 295,
    GLOBAL_FLAG_YURIS_AWAY = 296,
    GLOBAL_FLAG_JACKAL_AWAY = 297,
    GLOBAL_FLAG_MANAMIA_AWAY = 298,
    GLOBAL_FLAG_GROUND_CHECK_OFF = 299,            // 「地形チェックOFF」
    GLOBAL_FLAG_MARKET_PAID = 350,                 // the same for the money that was paid
    GLOBAL_FLAG_MARKET_NUM = 470,                  // the same for the number that was bought
    GLOBAL_FLAG_SAVED_TIMER_END = 901,  // 901 to 904, 907, 911 to 913, 919 and 920 only hold values for the save data
    GLOBAL_FLAG_SAVED_TIMER_STATE = 902,
    GLOBAL_FLAG_SAVED_AREA_INDEX = 903,
    GLOBAL_FLAG_SAVED_AREA_BLEND = 904,
    GLOBAL_FLAG_FRIENDS_HOLD_BACK = 905,
    GLOBAL_FLAG_DOPPEL_GANGER_OUTSIDE = 906,       // the double (Em005) has left the mirror
    GLOBAL_FLAG_SAVED_LAYER_4 = 907,
    GLOBAL_FLAG_YURIS_BIG_BANG = 908,              // tension skill SKILL_ID_BIG_BANG
    GLOBAL_FLAG_KANAN_SUMMON = 909,                // tension skill SKILL_ID_ANCIENT_SUMMON
    GLOBAL_FLAG_KANAN_SUMMON_DONE = 910,
    GLOBAL_FLAG_SAVED_BGM_NO = 911,
    GLOBAL_FLAG_SAVED_BGM_VOLUME = 912,            // percent
    GLOBAL_FLAG_SAVE_TYPE = 913,                   // type of GameSaveData::InitNewGame
    GLOBAL_FLAG_VISITED_SUB_MAPS = 914,            // the sub ids of the last eight maps of the dungeon, four bits each
    GLOBAL_FLAG_SAVED_LOADING_SE_NO = 915,         // sound id, only for the save data like the ones above
    GLOBAL_FLAG_SHOP_OPEN = 916,
    GLOBAL_FLAG_ZANGURG_DEFEATED = 917,            // in the battle on the last map, before the sword is thrown
    GLOBAL_FLAG_ZANGURG_SWORD_TIME = 918,          // Elza may take the sword of Zangurg
    GLOBAL_FLAG_SAVED_CHASE_TARGET = 919,
    GLOBAL_FLAG_SAVED_CHASE_DIRECTION = 920,
    GLOBAL_FLAG_LAST_DUNGEON_4 = 921,              // set when dg040_04 starts, no battle results
    GLOBAL_FLAG_DG004_PROGRESS = 1000,             // 「進行制御用Gフラグ」
    GLOBAL_FLAG_DG010_PROGRESS = 1090,
    GLOBAL_FLAG_DG017_PROGRESS = 1210,             // 「進行管理はG1210」
    GLOBAL_FLAG_DG017_REVISIT_PROGRESS = 1218,
    GLOBAL_FLAG_ALWAYS_COUNTERED = 1352,           // 1: a guard counter against every hit on anybody but a player
    GLOBAL_FLAG_KANAN_JOINED = 1892,               // Kanan is in the menu before chapter 109000
    GLOBAL_FLAG_NO_LOOK_TARGETS = 2590,
    GLOBAL_FLAG_PLAY_MINUTES = 3280,
    GLOBAL_FLAG_FIREWORK_NUM = 3319
};

// Numbers of tutorials for StartTutorial, db::GetTutorialInfo and also the global flags that they set. The names
// translate the titles of tutorial_table_xx.u16, whose first column 「グローバルフラグ」 is this number. "unused" is the remark
// of the table.
enum {
    TUTORIAL_AUTO_SAVE = 142,              // 「オートセーブしました」
    TUTORIAL_SEEK_MODE = 143,              // 「注目モードとSEEKアイコン」
    TUTORIAL_WIZARD_SLAYER = 145,          // 「ウィザードキラー」
    TUTORIAL_SAVE_POINT = 146,             // 「セーブできます」
    TUTORIAL_GATHERING_AND_CURE = 147,     // 「ギャザリングとキュア」
    TUTORIAL_CANNONBALL = 148,             // 「砲弾の使い方」
    TUTORIAL_HEAL_CIRCLE = 156,            // 「ヒールサークルについて」
    TUTORIAL_SLASH = 157,                  // 「スラッシュ」
    TUTORIAL_APPRAISAL = 161,              // 「武器の鑑定」
    TUTORIAL_SUMMON_CIRCLE = 162,          // 「サモンサークル」
    TUTORIAL_TAC_VIEW = 163,               // 「TAC VIEW」, unused
    TUTORIAL_WIND = 164,                   // 「ウインド」
    TUTORIAL_ACCELERATE = 167,             // 「アクセラレート」
    TUTORIAL_SEEK_MODE_CONTROLS = 169,     // 「注目モードの操作」
    TUTORIAL_SURROUND = 180,               // 「サラウンド状態」
    TUTORIAL_GATHERING_DOWN = 181,         // 「ギャザリング：ダウン」
    TUTORIAL_DOWN_AND_KO = 182,            // 「ダウンとK.O.」
    TUTORIAL_SLOT_ITEM = 186,              // 「スロットアイテム」
    TUTORIAL_TARGET = 187,                 // 「[TARGET]」, unused
    TUTORIAL_RETURN = 188,                 // 「[RETURN]」, unused
    TUTORIAL_GUARD_COUNTER = 190,          // 「ガード斬り」
    TUTORIAL_DEATH_SENTENCE = 192,         // 「クォーク【死の宣告】」, unused like the next five
    TUTORIAL_METEOR = 193,                 // 「ユーリス【メテオ】」
    TUTORIAL_REVIVE = 194,                 // 「マナミア【リバイブ】」
    TUTORIAL_SHADOW_STITCH = 195,          // 「セイレン【影縫い】」
    TUTORIAL_ABSOLUTE_ZERO = 196,          // 「ジャッカル【絶対０度】」
    TUTORIAL_ANCIENT_BARRIER = 197,        // 「カナン【古の障壁】」
    TUTORIAL_AUTO_EQUIP = 198,             // 「オート装備について」
    TUTORIAL_MERCHANT = 220,               // 「流浪の行商人」
    TUTORIAL_MAGIC_GUARD = 221,            // 「魔法ガード」
    TUTORIAL_MAGIC_REFLECT = 222,          // 「魔法反射」, unused
    TUTORIAL_DIFFUSE_BARRIER = 224,        // 「拡散効果　バリア」
    TUTORIAL_VERTICAL_SLICE = 225,         // 「垂直斬り」
    TUTORIAL_PERFECT_COUNTER = 226,        // 「パーフェクトカウンター」, unused
    TUTORIAL_FRIEND_TENSION_SKILL = 227,   // 「味方のテンション技/魔法」
    TUTORIAL_REMOVE_PARTS = 231,           // 「防具のパーツを外す」
    TUTORIAL_DYE = 232,                    // 「防具の染色」
    TUTORIAL_LEADER_COMMAND = 233,         // 「敵リーダーの指揮効果」
    TUTORIAL_HIDE = 234,                   // 「障害物とHIDE」
    TUTORIAL_ALONE_BONUS = 235,            // 「ALONEボーナス」
    TUTORIAL_MAP_TRAVEL = 236,             // 「"マップいどう"について」
    TUTORIAL_VAULT_DIRECTION = 237,        // 「飛び越える方向に(方向キー)を倒して」, unused
    TUTORIAL_VAULT_GUARD = 238,            // 「ガードしながら飛び越えることもできます」, unused
    TUTORIAL_VAULT_GO_ON = 239,            // 「そのまま障害物に進んでください」, unused
    TUTORIAL_DAZE_CANNONBALL = 244,        // 「くらくら砲弾」
    TUTORIAL_DIFFUSE_SLIP = 245,           // 「拡散効果　スリップ」
    TUTORIAL_GURG_FIELD = 247,             // 「グルグフィールド」
    TUTORIAL_YURIS_PROMINENCE = 300,       // 「ユーリス［プロミネンス］」, unused like the next five
    TUTORIAL_MANAMIA_RECOVER = 301,        // 「マナミア［リカバー］」
    TUTORIAL_MANAMIA_FOREST = 302,         // 「マナミア［フォレスト］」
    TUTORIAL_JACKAL_BLIZZARD = 303,        // 「ジャッカル［ブリザード］」
    TUTORIAL_KANAN_SHINING = 304,          // 「カナン［シャイニング］」
    TUTORIAL_KANAN_RECOVER = 305,          // 「カナン［リカバー］」
    TUTORIAL_VAULT_FRIEND = 306,           // 「ガード：味方の乗り越え」
    TUTORIAL_GATHERING_CHANT_SPEED = 309,  // 「ギャザリング：詠唱速度」
    TUTORIAL_GATHERING_ATTACK_HEAL = 310,  // 「ギャザリング：攻撃回復」
    TUTORIAL_BARRIER_EFFECT = 316,         // 「バリアの特殊効果」
    TUTORIAL_TENSION = 319,                // 「テンション(TP)の上がり方」
    TUTORIAL_NO_SAVE_IN_BATTLE = 325,      // 「戦闘中はセーブできません」
    TUTORIAL_AGILITY = 326,                // 「素早さについて」
    TUTORIAL_INVISIBLE_DYE = 327,          // 「「透明」に染色するには……」
    TUTORIAL_EQUIPMENT = 328,              // 「武器と防具の装備」
    TUTORIAL_GATHERING_BURST = 334,        // 「ギャザリングバースト」
    TUTORIAL_CURSED_WEAPON = 337,          // 「呪われた武器」
    TUTORIAL_COMMAND_MODE = 338,           // 「コマンドモード」
    TUTORIAL_MANUAL_MODE = 341,            // 「マニュアルモード」
    TUTORIAL_SUB_WEAPON = 345,             // 「サブ武器の装備」
    TUTORIAL_WEAK_ELEMENT = 346,           // 「弱点属性 "ELEMENT HIT"」
    TUTORIAL_RESISTED_ELEMENT = 347,       // 「耐性属性 "BAD ELEMENT"」
    TUTORIAL_ARMOR_UPGRADE_SKILL = 431,    // 「防具の強化でスキル発動」
    TUTORIAL_ONLINE_RAID_RULE = 432,       // 「オンライン討伐ルール」
    TUTORIAL_CLEAR_DATA = 435,             // 「クリアデータのセーブ」
    TUTORIAL_STAR_ELEMENT = 436,           // 「星属性について」
    TUTORIAL_AUTO_REVIVAL = 439,           // 「ダウンからの自動復活」
    TUTORIAL_OUTSIDER_PARTICLE = 440,      // 「異邦の粒」
    TUTORIAL_SECOND_PLAYTHROUGH = 441,     // 「2周目」
    TUTORIAL_MAP_TRAVEL_ICONS = 442,       // 「"マップいどう"のアイコン」
    TUTORIAL_BLUE_SUMMON_CIRCLE = 445,     // 「青のサモンサークル」
    TUTORIAL_REVISIT = 448,                // 「再挑戦時のダンジョン」
    TUTORIAL_ATTACK_CIRCLE = 450           // 「攻撃魔法サークルについて」
};

#endif  // GLOBALFLAG_H
