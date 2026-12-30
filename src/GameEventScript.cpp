// In front of GameEventScript.h: order of the class names at 0x8074F5F8.
#include "GameScene.h"
#include <boost/lexical_cast.hpp>

#include "CoopPlayers.h"
#include "GameEventScript.h"

#include <macros.h>
#include <revolution/OS.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "AIManager.h"
#include "ApplySkill.h"
#include "ArenaTask.h"
#include "AttackInfo.h"
#include "BattleResult.h"
#include "BattleTask.h"
#include "CharaManager.h"
#include "ChaseManager.h"
#include "ChaserNpc.h"
#include "Config.h"
#include "CrowdManager.h"
#include "EnemyManager.h"
#include "EnvSeManager.h"
#include "BattleEffSe.h"
#include "Event/Manager.h"
#include "Event/Sequence.h"
#include "FriendManager.h"
#include "GameBgm.h"
#include "GameMessage.h"
#include "GameMessageWindow.h"
#include "GameTask.h"
#include "GameTextMessageWindow.h"
#include "GameTimer.h"
#include "GameUI.h"
#include "GameVoice.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "Inventory.h"
#include "MapManager.h"
#include "MapPartsLocatorSet.h"
#include "MapTask.h"
#include "MenuSaveTask.h"
#include "MiniMapTask.h"
#include "NpcManager.h"
#include "PlayerManager.h"
#include "EquipItemData.h"
#include "Sequence.h"
#include "SetConfig.h"
#include "ShopBase.h"
#include "SkillEffectManager.h"
#include "SongManager.h"
#include "TacView.h"
#include "TeamAIManager.h"
#include "TownTask.h"
#include "atn/ColliUtil.h"
#include "atn/Color.h"
#include "atn/Crc.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/ErrorMessage.h"
#include "atn/File.h"
#include "atn/Loader.h"
#include "atn/MatrixUtil.h"
#include "atn/Pad.h"
#include "atn/RenderConfig.h"
#include "atn/IRenderLayer.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/SoundManager.h"
#include "db/CharaParam.h"
#include "db/EventTable.h"
#include "db/Growth.h"
#include "db/Item.h"
#include "db/MapTable.h"
#include "db/Skill.h"
#include "db/TreasureTable.h"
#include "gmk/ScriptParam.h"
#include "tns/endian.hpp"

namespace {

// Operators of ChangeFlag and TestFlag, index in sOperatorNames.
enum {
    OPERATOR_SET = 0,
    OPERATOR_ADD = 1,
    OPERATOR_SUBTRACT = 2,
    OPERATOR_MULTIPLY = 3,
    OPERATOR_DIVIDE = 4,
    OPERATOR_EQUAL = 5,
    OPERATOR_NOT_EQUAL = 6,
    OPERATOR_LESS = 7,
    OPERATOR_LESS_EQUAL = 8,
    OPERATOR_GREATER = 9,
    OPERATOR_GREATER_EQUAL = 10
};

// Types of a character in the arguments, see GetChara. Names descriptive.
enum { CHARA_PLAYER = 0, CHARA_NPC = 1, CHARA_ENEMY = 2, CHARA_FRIEND = 3 };

// Where a script goes on after a choice or a condition. Names descriptive.
enum { JUMP_NEXT = 0, JUMP_END = 1, JUMP_LABEL = 2 };

// Values of mInfo of COMMAND_GET_CHARA_INFO and SET_CHARA_INFO. Names descriptive, from the members that they read
// and write.
enum {
    CHARA_INFO_HP_RATE = 0, CHARA_INFO_MOVE_SPEED = 1, CHARA_INFO_NO_GRAVITY = 2, CHARA_INFO_BATTLE_MODE = 3,
    CHARA_INFO_AREA_ID = 4, CHARA_INFO_ACTION_FLAG = 5, CHARA_INFO_HAS_ARMS = 6, CHARA_INFO_PICK_STATE = 7,
    CHARA_INFO_PLAYER_DISTANCE = 8, CHARA_INFO_UNTARGETABLE = 9, CHARA_INFO_LIFE = 10, CHARA_INFO_LEVEL = 11,
    CHARA_INFO_LEVEL_OFFSET = 12, CHARA_INFO_PICK_SHOWN_STATE = 13, CHARA_INFO_TEAM = 14, CHARA_INFO_JOB = 15,
    CHARA_INFO_PICK_FLAG = 16, CHARA_INFO_PATH_ENABLED = 17, CHARA_INFO_ATTRACT_HATE = 18
};

// Values of mInfo of COMMAND_GET_CHASE_INFO and SET_CHASE_INFO. Names descriptive, from the members that they read
// and write.
enum {
    CHASE_INFO_RUNNING = 0, CHASE_INFO_STATE = 1, CHASE_INFO_TARGET = 2, CHASE_INFO_PLAYER = 3, CHASE_INFO_DELAY = 4,
    CHASE_INFO_SEARCH_DISTANCE = 5, CHASE_INFO_CHASE_DISTANCE = 6, CHASE_INFO_ANGLE = 7, CHASE_INFO_NPC_MOVE = 8,
    CHASE_INFO_NPC_PLAYER_HIT = 9, CHASE_INFO_NPC_RUNNER_HIT = 10, CHASE_INFO_DIRECTION_DRAW = 11
};

// Values of mInfo of COMMAND_GET_SONG_CONTROL and of mType of COMMAND_SET_SONG_CONTROL. Names descriptive, from what
// they read and write.
enum {
    SONG_INFO_STATE = 0, SONG_INFO_SONG_NO = 1, SONG_INFO_POSITION = 2, SONG_INFO_DISTANCE = 3,
    SONG_INFO_MIN_VOLUME = 4, SONG_INFO_MAX_VOLUME = 5, SONG_INFO_REDUCE_ENV_SE = 6
};

// Bits of mFlags of COMMAND_START_ELEVATOR and END_ELEVATOR. Names descriptive, from what the commands do.
enum {
    ELEVATOR_NO_MOVE = 1,              // the player does not walk to the point
    ELEVATOR_NO_FADE = 2,
    ELEVATOR_NO_CAMERA_MOVE = 4,
    ELEVATOR_NO_SOUND = 0x10,
    ELEVATOR_NO_CAMERA_MOVE_2 = 0x20,  // the code for another move of the camera is never reached
    ELEVATOR_NO_CAMERA_WAIT = 0x40,
    ELEVATOR_LOCK_PLAYER = 0x80
};

// What started a page, index in sTriggerNames.
enum { TRIGGER_NPC = 1, TRIGGER_ENEMY = 2, TRIGGER_FRIEND = 3, TRIGGER_EVENT_SPHERE = 4, TRIGGER_EVENT_BOX = 5 };

// The number of a page is its number in the file plus this times the number of the file.
enum { PAGE_ID_FILE = 10000 };

// Page of a character that the camera points at, sizeof 0x08.
struct LookPage {
    LookPage() : mPage(0), mChara(0) {}
    LookPage(const gs::EventScript* page, CharaTask* chara) : mPage(page->mId), mChara(chara) {}

    int mPage;          // +0x00
    CharaTask* mChara;  // +0x04
};

// The value between 0 and 1.
#define CLAMP_RATE(a) MIN(MAX(a, 0.0f), 1.0f)

// Arguments of the commands. The structure names are the numbers of the commands; the member names are descriptive.
struct Com000 : gs::Command {  // 変数セット
    int mType;  // +0x08
    int mIndex;  // +0x0C
    int mValueType;  // +0x10
    int mValue;  // +0x14
    int mOperator;  // +0x18
};
struct Com001 : gs::Command {  // ウェイト
    // Values of mType. Names descriptive, from what the command does.
    enum {
        WAIT_TIME = 0,
        WAIT_POINT_MOVE = 1,  // until the player has arrived
        WAIT_TOWN_QUERY = 2   // until the tasks of the town are ready
    };
    int mType;  // +0x08
    int mTime;  // +0x0C
};
struct Com002 : gs::Command {  // フェード
    // Values of mType. Names descriptive, from what the command does.
    enum {
        FADE_OUT = 0,
        FADE_IN = 1,
        FADE_OUT_DEPTH_1 = 2,  // depth -1 instead of -9
        FADE_IN_DEPTH_1 = 3    // depth -1 instead of -9
    };
    int mType;  // +0x08
    int mColor;  // +0x0C
    int mTime;  // +0x10
};
struct Com003 : gs::Command {  // ワープ
    int mPointId;  // +0x08
    int mCharaType;  // +0x0C
    int mCharaId;  // +0x10
};
struct Com004 : gs::Command {  // マップチェンジ
    int mMapType;  // +0x08
    int mMapId;  // +0x0C
    int mMapSubId;  // +0x10
    int mPointId;  // +0x14
    int mUnk18;  // +0x18, goes to GameTask::NextSceneInfo::mUnk24, which is never read
};
struct Com007 : gs::Command {  // メッセージ
    // Bits of mFlags. Names descriptive, from what the command does.
    enum {
        FLAG_NO_LOCK = 1  // the player can go on
    };
    int mMessageId;  // +0x08
    unsigned int mFlags;  // +0x0C
    int mTime;  // +0x10
};
struct Com008 : gs::Command {  // 選択肢
    int mMessageId;  // +0x08
    int mJumpTypes[4];  // +0x0C
    int mLabels[4];  // +0x1C
    int mTime;  // +0x2C
};
struct Com009 : gs::Command {  // ラベル
    int mLabel;  // +0x08
};
struct Com010 : gs::Command {  // ラベルジャンプ
    int mLabel;  // +0x08
};
struct Com011 : gs::Command {  // 条件分岐
    int mType;  // +0x08
    int mIndex;  // +0x0C
    int mValueType;  // +0x10
    int mValue;  // +0x14
    int mOperator;  // +0x18
    int mTrueType;  // +0x1C
    int mTrueLabel;  // +0x20
    int mFalseType;  // +0x24
    int mFalseLabel;  // +0x28
};
struct Com015 : gs::Command {  // 分岐ゲート
    int mMessageId;  // +0x08
    int mJumpType0;  // +0x0C
    int mLabel0;  // +0x10
    int mJumpType1;  // +0x14
    int mLabel1;  // +0x18
};
struct Com016 : gs::Command {  // ポイント移動
    // Values of mType. Names descriptive, from what the command does.
    enum { POINT_MOVE = 0, POINT_HIDE = 1, POINT_WARP = 2 };
    int mType;  // +0x08
    int mPointId;  // +0x0C
    int mCharaType;  // +0x10
    int mCharaId;  // +0x14
    int mJumpAtEnd;  // +0x18, goes to mLabel when the movement has ended
    int mLabel;  // +0x1C
};
struct Com017 : gs::Command {  // AI変更
    int mCharaType;  // +0x08
    int mCharaId;  // +0x0C
    int mUnk10;  // +0x10, never used
    int mAiNo;   // +0x14
};
struct Com018 : gs::Command {  // チャプター変更
    int mChapterNo;  // +0x08
};
struct Com019 : gs::Command {  // キャラ情報取得
    int mCharaType;  // +0x08
    int mCharaId;  // +0x0C
    int mInfo;  // +0x10
    int mFlagType;  // +0x14
    int mFlagIndex;  // +0x18
};
struct Com020 : gs::Command {  // バトル設定
    int mEnable;  // +0x08
    int mLength;  // +0x0C
};
struct Com021 : gs::Command {  // ギミック制御
    // Bits of mFlags. Names descriptive, from what the command does.
    enum {
        FLAG_FORCE = 1  // SetGimmickState instead of ScriptTrigger
    };
    int mGimmickId;  // +0x08
    int mNo;  // +0x0C
    int mState;  // +0x10
    unsigned int mFlags;  // +0x14
};
struct Com023 : gs::Command {  // ギミック情報取得
    int mGimmickId;  // +0x08
    int mNo;  // +0x0C
    int mInfo;  // +0x10
    int mFlagType;  // +0x14
    int mFlagIndex;  // +0x18
};
struct Com025 : gs::Command {  // キャラ情報設定
    int mCharaType;  // +0x08
    int mCharaId;  // +0x0C
    int mInfo;  // +0x10
    int mValueType;  // +0x14
    int mValue;  // +0x18
};
struct Com026 : gs::Command {  // ギミック狙う
    int mCharaType;  // +0x08
    int mCharaId;  // +0x0C
    int mGimmickId;  // +0x10
    int mNo;  // +0x14
};
struct Com027 : gs::Command {  // キャラクター狙う
    int mCharaType;  // +0x08
    int mCharaId;  // +0x0C
    int mTargetType;  // +0x10
    int mTargetId;  // +0x14
};
struct Com035 : gs::Command {  // チーム情報取得
    int mSide;  // +0x08
    int mTeamId;  // +0x0C
    int mInfo;  // +0x10
    int mFlagType;  // +0x14
    int mFlagIndex;  // +0x18
};
struct Com036 : gs::Command {  // チーム情報設定
    int mSide;  // +0x08
    int mTeamId;  // +0x0C
    int mInfo;  // +0x10
    int mValueType;  // +0x14
    int mValue;  // +0x18
};
struct Com037 : gs::Command {  // イベント起動/停止
    // Bits of mFlags. Names descriptive, from what the command does.
    enum { FLAG_PREPARE = 2, FLAG_STOP = 0x40000000 };
    int mEventId;  // +0x08
    int mPointId;  // +0x0C
    unsigned int mFlags;  // +0x10
    int mUnk14;  // +0x14, never used
    int mNotifyFlag;  // +0x18, argument of Event::Manager::Play
};
struct Com038 : gs::Command {  // BGM変更
    int mNumber;  // +0x08
    float mVolume;  // +0x0C
    int mFrame;  // +0x10
};
struct Com039 : gs::Command {  // モーション設定
    // Bits of mFlags. Names descriptive, from what the command does.
    enum {
        FLAG_WAIT = 1  // until the motion is over
    };
    int mCharaType;  // +0x08
    int mCharaId;  // +0x0C
    int mUnk10;  // +0x10, never used
    char mMotionName[0x20];  // +0x14
    int mFlags;  // +0x34
};
struct Com041 : gs::Command {  // キャラコントロール
    // Values of mType. Names descriptive, from what the command does.
    enum {
        CONTROL_TURN_BY = 0, CONTROL_TURN_TO = 1, CONTROL_MOVE_TO_CHARA = 2, CONTROL_FACE_CHARA = 3,
        CONTROL_MOVE_TO_SET_POINT = 4, CONTROL_MOVE_TO_WARP_POINT = 5, CONTROL_FACE_WARP_POINT = 6,
        CONTROL_FACE_ATTENTION_POINT = 7
    };
    // Bits of mFlags. Names descriptive, from what the command does.
    enum { FLAG_NO_WAIT = 1, FLAG_WARP = 2, FLAG_PASS_WALLS = 4 };
    int mCharaType;  // +0x08
    int mCharaId;  // +0x0C
    int mType;  // +0x10
    float mRotationY;  // +0x14
    int mTargetType;  // +0x18
    int mTargetId;  // +0x1C
    float mDistance;  // +0x20
    unsigned int mFlags;  // +0x24
    int mPointId;  // +0x28
};
struct Com042 : gs::Command {  // モーションセット設定
    int mCharaType;  // +0x08
    int mCharaId;  // +0x0C
    int mMotion;  // +0x10
};
struct Com043 : gs::Command {  // 地面揺れる
    int mKind;  // +0x08
};
struct Com044 : gs::Command {  // バトル状態
    int mBattleState;  // +0x08
};
struct Com045 : gs::Command {  // 地形インタラクション
    // Bits of mFlags, also the flags of ControlCliffhang. Names descriptive, from what the command does.
    enum { FLAG_END = 1, FLAG_FROM_SECOND = 0x20 };
    int mType;  // +0x08
    int mId;  // +0x0C
    unsigned int mFlags;  // +0x10
    float mAngle;  // +0x14, rotation about y at a cliff
};
struct Com046 : gs::Command {  // バードビュー
    int mType;  // +0x08
    int mPointId;  // +0x0C
};
struct Com047 : gs::Command {  // カメラ変更
    int mCameraId;  // +0x08
    int mFade;  // +0x0C
};
struct Com049 : gs::Command {  // キャラ行動取得
    // Values of mInfo. Names descriptive, from what the command does.
    enum {
        ACTION_HIDE = 0, ACTION_HIDE_AT_SIDE = 1, ACTION_KNOCKDOWN = 2, ACTION_FALL_DEAD = 3, ACTION_ATTACK = 4,
        ACTION_DAMAGE = 5, ACTION_MAGIC = 6, ACTION_CROUCH = 7, ACTION_SHOOT = 8, ACTION_PUSHED_DOWN = 9,
        ACTION_SLIP = 10, ACTION_BUMP_HEAD = 11, ACTION_SITTING = 12
    };
    int mCharaType;  // +0x08
    int mCharaId;  // +0x0C
    int mInfo;  // +0x10
    int mFlagType;  // +0x14
    int mFlagIndex;  // +0x18
};
struct Com050 : gs::Command {  // アイテム制御
    // Bits of mFlags. Names descriptive, from what the command does.
    enum { FLAG_REMOVE = 1 };
    int mItemId;  // +0x08
    int mValueType;  // +0x0C
    int mValue;  // +0x10
    unsigned int mFlags;  // +0x14
};
struct Com051 : gs::Command {  // 仲間の作戦
    int mUnk08;  // +0x08, never used
    int mUnk0C;  // +0x0C, never used
    int mUnk10;  // +0x10, never used
    int mType;   // +0x14, StrategyAi::mType
    float mLength;  // +0x18
    int mNo;  // +0x1C, StrategyAi::mNo
};
struct Com052 : gs::Command {  // アイテム情報取得
    int mItemId;  // +0x08
    int mInfo;  // +0x0C
    int mFlagType;  // +0x10
    int mFlagIndex;  // +0x14
};
struct Com053 : gs::Command {  // カメラ揺れる
    int mFrame;  // +0x08
    float mShakeX;  // +0x0C
    float mShakeY;  // +0x10
};
struct Com054 : gs::Command {  // オプションパーツ
    int mCharaType;  // +0x08
    int mCharaId;  // +0x0C
    char mName[0x20];  // +0x10
    int mHide;  // +0x30, name descriptive: 0 shows the part
};
struct Com055 : gs::Command {  // SE再生/停止
    // Bits of mFlags. Names descriptive, from what the command does.
    enum { FLAG_STOP = 1 };
    char mName[0x20];  // +0x08
    float mVolume;  // +0x28
    unsigned int mFlags;  // +0x2C
};
struct Com056 : gs::Command {  // チーム仲間を呼ぶ
    int mSide;  // +0x08
    int mTeamId;  // +0x0C
};
struct Com057 : gs::Command {  // スキル発動
    // Values of mType. Names descriptive, from what the command does.
    enum {
        SKILL_APPLY = 0,
        SKILL_EXPLODE = 1,
        SKILL_EFFECT = 2    // shows only the effects
    };
    int mUnk08;  // +0x08, never used
    int mUnk0C;  // +0x0C, never used
    int mSide;   // +0x10
    int mTeamId;  // +0x14
    int mSkillId;  // +0x18
    int mType;  // +0x1C
};
struct Com058 : gs::Command {  // 戦闘不能
    // Values of mType. Names descriptive, from what the command does.
    enum {
        KNOCK_OUT_DEACTIVATE = 0,
        KNOCK_OUT_LIE = 1,         // lies on the ground at once
        KNOCK_OUT_FALL = 2
    };
    int mCharaType;  // +0x08
    int mCharaId;  // +0x0C
    int mType;  // +0x10
};
struct Com059 : gs::Command {  // バトル勢力設定
    int mSide0;  // +0x08
    int mTeamId0;  // +0x0C
    int mSide1;  // +0x10
    int mTeamId1;  // +0x14
    int mSide2;  // +0x18
    int mTeamId2;  // +0x1C
};
struct Com060 : gs::Command {  // 操作キャラ変更
    int mCharaType;  // +0x08
    int mCharaId;  // +0x0C
    int mSwapScriptId;  // +0x10
};
struct Com061 : gs::Command {  // チームついていく
    int mSide;  // +0x08
    int mTeamId;  // +0x0C
    int mTargetType;  // +0x10
    int mTargetId;  // +0x14
    int mUnk18;  // +0x18, never used
    float mDistance;  // +0x1C
    int mStop;  // +0x20
};
struct Com062 : gs::Command {  // 字幕
    // Bits of mFlags. Names descriptive, from what the command does.
    enum { FLAG_NO_WAIT = 1, FLAG_CLOSE = 2, FLAG_SET_END_FLAG = 4 };
    int mIsEndFlagGlobal;  // +0x08
    int mEndFlagNo;        // +0x0C
    int mMessageId;  // +0x10
    unsigned int mFlags;  // +0x14
    int mTime;  // +0x18
    int mLastMessageId;  // +0x1C
};
struct Com063 : gs::Command {  // ログ表示
    int mUnk08;  // +0x08, never used
    int mMessageId;  // +0x0C
};
struct Com064 : gs::Command {  // チェイス情報取得
    int mInfo;  // +0x08
    int mFlagType;  // +0x0C
    int mFlagIndex;  // +0x10
};
struct Com065 : gs::Command {  // チェイス情報設定
    int mInfo;  // +0x08
    int mValue;  // +0x0C
    int mValueType;  // +0x10
};
struct Com066 : gs::Command {  // 描画設定
    // Values of mType. Names from the layers that they switch.
    enum { DRAW_REFLECT = 0, DRAW_SHADOW = 1 };
    int mType;  // +0x08
    int mValue;  // +0x0C
};
struct Com067 : gs::Command {  // パッド制御
    int mEnable;  // +0x08
};
struct Com068 : gs::Command {  // IF開始
    int mType;  // +0x08
    int mIndex;  // +0x0C
    int mValueType;  // +0x10
    int mValue;  // +0x14
    int mOperator;  // +0x18
};
struct Com070 : gs::Command {  // カメラ制御
    int mUpdateCamera;  // +0x08
};
struct Com071 : gs::Command {  // イベント情報取得
    // Values of mInfo. Names descriptive, from what the command does.
    enum { INFO_PREPARED = 0, INFO_PLAYING = 1 };
    int mEventId;  // +0x08
    int mInfo;  // +0x0C
    int mFlagType;  // +0x10
    int mFlagIndex;  // +0x14
};
struct Com072 : gs::Command {  // アリーナ情報取得
    // Values of mInfo. Names descriptive, from the members of ArenaTask.
    enum {
        INFO_IS_MATCH = 0, INFO_RULE = 1, INFO_ENEMY_DEATHS = 3, INFO_ALLY_DEATHS = 4, INFO_RESULT = 5
    };
    int mInfo;  // +0x08
    int mFlagType;  // +0x0C
    int mFlagIndex;  // +0x10
};
struct Com073 : gs::Command {  // アリーナ情報設定
    // Values of mInfo. Names descriptive, from the members of ArenaTask.
    enum {
        INFO_MATCH = 0, INFO_RULE = 1, INFO_ENEMY_DEATHS = 3, INFO_ALLY_DEATHS = 4, INFO_RESULT = 5,
        INFO_KILL_SE = 6, INFO_ENABLE_MESSAGE = 7, INFO_CLEAR_MESSAGES_0 = 8, INFO_ADD_MESSAGES_0 = 9,
        INFO_CLEAR_MESSAGES_1 = 10, INFO_ADD_MESSAGES_1 = 11, INFO_CLEAR_MESSAGES_2 = 12,
        INFO_ADD_MESSAGES_2 = 13, INFO_CLEAR_MESSAGES_3 = 14, INFO_ADD_MESSAGES_3 = 15
    };
    int mInfo;  // +0x08
    int mValueType0;  // +0x0C
    int mValue0;  // +0x10
    int mValueType1;  // +0x14
    int mValue1;  // +0x18
};
struct Com074 : gs::Command {  // 群集設定
    int mUnk08;  // +0x08, never used
    int mUnk0C;  // +0x0C, never used
    int mEnable;  // +0x10
};
struct Com075 : gs::Command {  // レーダー設定
    // Values of mType. Names descriptive, from what the command does.
    enum { RADAR_ADD = 0, RADAR_REMOVE = 1 };
    int mType;  // +0x08
    int mCharaType;  // +0x0C
    int mCharaId;  // +0x10
};
struct Com076 : gs::Command {  // マップパーツ設定
    // Values of mType. Names descriptive, from what the command changes.
    enum { PARTS_VISIBLE = 0, PARTS_REFLECT = 1 };
    int mType;  // +0x08
    int mValueType;  // +0x0C
    int mValue;  // +0x10
    char mName[0x20];  // +0x14
};
struct Com077 : gs::Command {  // 宝箱アイテム入手
    // Bits of mFlags. Names descriptive, from what the command does.
    enum {
        FLAG_BATTLE_RESULT = 1  // only with the result of the battle
    };
    int mTreasureId;  // +0x08
    unsigned int mFlags;  // +0x0C
};
struct Com078 : gs::Command {  // タイマー設定
    // Values of mType. Names descriptive, from what the command does.
    enum {
        TIMER_COUNT_DOWN = 0, TIMER_COUNT_UP = 1, TIMER_PAUSE = 2, TIMER_STOP = 3, TIMER_ADD = 4, TIMER_SUBTRACT = 5
    };
    int mType;  // +0x08
    int mValueType;  // +0x0C
    int mValue;  // +0x10
};
struct Com079 : gs::Command {  // キャラギミック操作
    int mCharaType;  // +0x08
    int mCharaId;  // +0x0C
    int mGimmickId;  // +0x10
    int mNo;  // +0x14
};
struct Com081 : gs::Command {  // キャラ状態異常取得
    int mCharaType;  // +0x08
    int mCharaId;  // +0x0C
    int mCondition;  // +0x10
    int mFlagType;  // +0x14
    int mFlagIndex;  // +0x18
};
struct Com082 : gs::Command {  // カメラ注目
    // Bits of mFlags. Names descriptive, from what the command does.
    enum { FLAG_STOP = 1, FLAG_IMMEDIATE = 2 };
    // Values of mTargetType. Names descriptive, from what the command does.
    enum { TARGET_POINT = 0, TARGET_NPC = 1, TARGET_ENEMY = 2, TARGET_FRIEND = 3 };
    int mTargetId;  // +0x08
    unsigned int mFlags;  // +0x0C
    int mAngle;  // +0x10
    int mTargetType;  // +0x14
};
struct Com083 : gs::Command {  // キャラペアアクション
    int mType;  // +0x08
    int mCharaType;  // +0x0C
    int mCharaId;  // +0x10
    int mTargetType;  // +0x14
    int mTargetId;  // +0x18
    int mValueType;  // +0x1C
    int mValue;  // +0x20
};
struct Com084 : gs::Command {  // カメラリセット
    int mIsImmediate;  // +0x08
};
struct Com085 : gs::Command {  // 海泳ぎ
    int mEnable;  // +0x08
};
struct Com086 : gs::Command {  // ショップ
    // Bits of mFlags. Names descriptive, from what the command does.
    enum { FLAG_OPEN_PICTURES = 2, FLAG_CLOSE_PICTURES = 4 };
    int mShopType;  // +0x08
    int mShopNo;    // +0x0C
    int mFlags;     // +0x10
    int mTown;      // +0x14
};
struct Com087 : gs::Command {  // 歌制御取得
    int mInfo;  // +0x08
    int mFlagType;  // +0x0C
    int mFlagIndex;  // +0x10
};
struct Com088 : gs::Command {  // 歌制御設定
    int mType;  // +0x08
    int mValueType;  // +0x0C
    int mValue;  // +0x10
};
struct Com089 : gs::Command {  // インベントリ情報取得
    int mInfo;  // +0x08
    int mFlagType;  // +0x0C
    int mFlagIndex;  // +0x10
};
struct Com090 : gs::Command {  // インベントリ情報設定
    int mType;  // +0x08
    int mValueType;  // +0x0C
    int mValue;  // +0x10
};
struct Com092 : gs::Command {  // 扉アクション
    // Values of mTrigger. Names descriptive, from what the command does.
    enum { TRIGGER_OPEN = 0, TRIGGER_HALF_OPEN = 1, TRIGGER_NONE = 2 };
    // Bits of mFlags. Names descriptive, from what the command does.
    enum {
        FLAG_MOVE = 1,          // the character goes to the door first
        FLAG_WAIT = 2,          // until the door has moved
        FLAG_LOCK = 4,          // only with FLAG_WAIT: the player is locked
        FLAG_TURN = 8,          // it only turns to the door
        FLAG_WARP_POINT = 0x10  // it goes to mPointId instead
    };
    int mType;  // +0x08
    int mTrigger;  // +0x0C
    int mCharaType;  // +0x10
    int mCharaId;  // +0x14
    int mGimmickId;  // +0x18
    int mNo;  // +0x1C
    unsigned int mFlags;  // +0x20
    int mPointId;  // +0x24
};
struct Com094 : gs::Command {  // エレベーター開始
    int mDoorType;  // +0x08
    int mSide;  // +0x0C
    unsigned int mFlags;  // +0x10
    int mPointId;  // +0x14
};
struct Com095 : gs::Command {  // エレベーター終了
    int mDoorType;  // +0x08
    int mSide;  // +0x0C
    unsigned int mFlags;  // +0x10
};
struct Com096 : gs::Command {  // マップチェンジ準備
    // Bits of mFlags. Names descriptive, from what the command does.
    enum {
        FLAG_NO_MOVE = 1,
        FLAG_NO_FADE = 2,
        FLAG_SLOW_WALK = 4,
        FLAG_KEEP_CAMERA = 8  // the camera goes on
    };
    int mUnk08;  // +0x08, never used
    int mUnk0C;  // +0x0C, never used
    int mUnk10;  // +0x10, never used
    unsigned int mFlags;  // +0x14
    int mPointId;  // +0x18
};
struct Com097 : gs::Command {  // 宝箱アクション
    // Values of mTrigger. Names descriptive, from what the command does.
    enum { TRIGGER_OPEN = 0, TRIGGER_CLOSE = 1, TRIGGER_NONE = 2 };
    // Bits of mFlags. Names descriptive, from what the command does.
    enum {
        FLAG_GIVE_ITEM = 1,      // that of mTreasureId
        FLAG_MOVE = 2,           // the character goes to the box first
        FLAG_TURN = 4,           // it only turns to the box
        FLAG_LOCK = 8,
        FLAG_BOX_OF_PAGE = 0x10  // the box belongs to the event box that started the page
    };
    int mType;  // +0x08
    int mTrigger;  // +0x0C
    int mCharaType;  // +0x10
    int mCharaId;  // +0x14
    int mGimmickId;  // +0x18
    int mNo;  // +0x1C
    unsigned int mFlags;  // +0x20
    int mTreasureId;  // +0x24
};
struct Com098 : gs::Command {  // モデルコンストレイン
    int mCharaType;  // +0x08
    int mCharaId;  // +0x0C
    char mNodeName[0x20];  // +0x10
    int mModelId;  // +0x30
    int mRelease;  // +0x34
    atn::Vector3 mRotation;  // +0x38
};
struct Com099 : gs::Command {  // キャラクター読み込み
    int mCharaType;  // +0x08
    int mCharaId;  // +0x0C
};
struct Com100 : gs::Command {  // キャラクター解放
    int mCharaType;  // +0x08
    int mCharaId;  // +0x0C
};
struct Com101 : gs::Command {  // マップリンク開く
    int mPageParam;  // +0x08, second argument of OpenFieldMenu
};
struct Com102 : gs::Command {  // 経験値
    int mCharaId;  // +0x08
};
struct Com103 : gs::Command {  // マップエリア設定
    int mArea;  // +0x08
    float mAlpha;  // +0x0C
    int mFrame;  // +0x10
};
struct Com104 : gs::Command {  // マップ名表示
    // Bit of mFlags. The name is descriptive.
    enum { FLAG_HIDE = 1 };
    int mPlaceName;  // +0x08
    unsigned int mFlags;  // +0x0C
};
struct Com105 : gs::Command {  // チャプターIF開始
    int mFirst;  // +0x08
    int mLast;  // +0x0C
};
struct Com106 : gs::Command {  // PICK情報設定
    int mType;  // +0x08
    int mValueType;  // +0x0C
    int mValue;  // +0x10
};
struct Com107 : gs::Command {  // 2D表示
    // Values of mType. Names descriptive, from the functions of GameUI that they call and GameUI::NOTICE_.
    enum {
        SHOW_STRONG_ENEMY = 0, SHOW_MUSIC_NAME = 1, SHOW_INCOMING_ENEMY = 2, SHOW_ARENA_CLEAR = 3,
        SHOW_FRIENDS_RESET = 4
    };
    int mType;  // +0x08
};
struct Com108 : gs::Command {  // キャラクター選択
    int mPlaceId;       // +0x08
    int mIsGlobalFlag;  // +0x0C
    int mFlagNo;        // +0x10
};
struct Com109 : gs::Command {  // セーブ画面開く
    int mUnk08;  // +0x08, never used
    int mFlagType;  // +0x0C
    int mFlagIndex;  // +0x10
    int mSaveType;  // +0x14, value of GLOBAL_FLAG_SAVE_TYPE: > 0 a black screen behind the menu
};
}  // namespace

// Unused table, the compiler dropped it. Known only from the two texts at 0x8074E440 in front of all others: they are
// the ones that later tables use again. Entries with other texts would leave no trace, so the list may be incomplete.
static const char* const sUnusedNames[] = {"NONE", "ショップ"};

// Names of the commands.
static const char* const sCommandNames[] = {
    "変数セット",
    "ウェイト",
    "フェード",
    "ワープ",
    "マップチェンジ",
    "ゲームオーバー",
    "コメント",
    "メッセージ",
    "選択肢",
    "ラベル",
    "ラベルジャンプ",
    "条件分岐",
    "スクリプト終了",
    "視点操作開始",
    "視点操作終了",
    "分岐ゲート",
    "ポイント移動",
    "AI変更",
    "チャプター変更",
    "キャラ情報取得",
    "バトル設定",
    "ギミック制御",
    "バトルエリア設定",
    "ギミック情報取得",
    "ポイント再配置",
    "キャラ情報設定",
    "ギミック狙う",
    "キャラクター狙う",
    "チーム移動",
    "チーム隠れる",
    "チーム合流",
    "チーム行動初期化",
    "チーム完了処理",
    "チームギミック狙う",
    "チームキャラ狙う",
    "チーム情報取得",
    "チーム情報設定",
    "イベント起動/停止",
    "BGM変更",
    "モーション設定",
    "ゲームクリア",
    "キャラコントロール",
    "モーションセット設定",
    "地面揺れる",
    "バトル状態",
    "地形インタラクション",
    "バードビュー",
    "カメラ変更",
    "チェックポイント",
    "キャラ行動取得",
    "アイテム制御",
    "仲間の作戦",
    "アイテム情報取得",
    "カメラ揺れる",
    "オプションパーツ",
    "SE再生/停止",
    "チーム仲間を呼ぶ",
    "スキル発動",
    "戦闘不能",
    "バトル勢力設定",
    "操作キャラ変更",
    "チームついていく",
    "字幕",
    "ログ表示",
    "チェイス情報取得",
    "チェイス情報設定",
    "描画設定",
    "パッド制御",
    "IF開始",
    "IF終了",
    "カメラ制御",
    "イベント情報取得",
    "アリーナ情報取得",
    "アリーナ情報設定",
    "群集設定",
    "レーダー設定",
    "マップパーツ設定",
    "宝箱アイテム入手",
    "タイマー設定",
    "キャラギミック操作",
    "装備品制御",
    "キャラ状態異常取得",
    "カメラ注目",
    "キャラペアアクション",
    "カメラリセット",
    "海泳ぎ",
    "ショップ",
    "歌制御取得",
    "歌制御設定",
    "インベントリ情報取得",
    "インベントリ情報設定",
    "リプレイ",
    "扉アクション",
    "タイトルに戻る",
    "エレベーター開始",
    "エレベーター終了",
    "マップチェンジ準備",
    "宝箱アクション",
    "モデルコンストレイン",
    "キャラクター読み込み",
    "キャラクター解放",
    "マップリンク開く",
    "経験値",
    "マップエリア設定",
    "マップ名表示",
    "チャプターIF開始",
    "PICK情報設定",
    "2D表示",
    "キャラクター選択",
    "セーブ画面開く",
    "街に戻る",
};
static const char* const sFlagTypeNames[] = {"L", "G"};
static const char* const sValueTypeNames[] = {"", "L", "G", "Rand"};
static const char* const sOperatorNames[] = {"=", "+=", "-=", "*=", "/=", "==", "!=", "<", "<=", ">", ">="};

// Size of each command with its arguments.
static const int sCommandSizes[] = {
    28, 16, 20, 20, 28, 8, 136, 24, 56, 140, 12, 44,
    8, 40, 8, 28, 32, 24, 12, 32, 16, 24, 24, 32,
    8, 32, 32, 28, 40, 40, 32, 24, 44, 36, 36, 36,
    36, 36, 36, 60, 24, 44, 36, 24, 28, 32, 28, 28,
    24, 40, 40, 44, 40, 36, 68, 60, 40, 44, 36, 48,
    32, 48, 44, 40, 32, 32, 32, 28, 44, 24, 36, 36,
    44, 44, 40, 40, 68, 32, 36, 44, 40, 40, 32, 40,
    32, 32, 40, 44, 44, 36, 36, 28, 52, 36, 48, 44,
    48, 52, 80, 32, 32, 40, 40, 40, 40, 44, 44, 40,
    40, 40, 32,
};
// Frames until the script gives up waiting.
static const int sWaitTimes[] = {90, 30};
static const char* const sSeNames[] = {
    "SE_UICOM_001", "SE_UICOM_004", "SE_UICOM_005", "SE_UICOM_006", "SE_UICOM_008",
    "SE_UICOM_011", "SE_UI001_019", "SE_UI001_020", "SE_UICOM_045",
};
static const char* const sTriggerNames[] = {"NONE", "NPC", "ENEMY", "FRIEND", "EVENTSPHERE", "EVENTBOX"};
// Two sounds for each kind of door.
static const char* const sDoorOpenSeNames[][2] = {
    {"SE_CGCS1_013_1", "SE_CGCS1_013_2"}, {"SE_CGGR1_012_1", "SE_CGGR1_012_2"}, {"SE_CGCS1_013_1", "SE_CGCS1_013_2"},
    {"SE_CGCS1_013_1", "SE_CGCS1_013_2"}, {"SE_CGCS1_013_1", "SE_CGCS1_013_2"},
};
static const char* const sDoorCloseSeNames[][2] = {
    {"SE_CGCS1_014_1", "SE_CGCS1_014_2"}, {"SE_CGGR1_013_1", "SE_CGGR1_013_2"}, {"SE_CGCS1_014_1", "SE_CGCS1_014_2"},
    {"SE_CGCS1_014_1", "SE_CGCS1_014_2"}, {"SE_CGCS1_014_1", "SE_CGCS1_014_2"},
};

// Functions that execute the commands.
static const GameEventScript::ExecFunc sExecFuncs[] = {
    &GameEventScript::ExecComSetVariable,
    &GameEventScript::ExecComWait,
    &GameEventScript::ExecComFade,
    &GameEventScript::ExecComWarp,
    &GameEventScript::ExecComChangeMap,
    &GameEventScript::ExecComGameOver,
    &GameEventScript::ExecComComment,
    &GameEventScript::ExecComMessage,
    &GameEventScript::ExecComChoice,
    &GameEventScript::ExecComLabel,
    &GameEventScript::ExecComJumpToLabel,
    &GameEventScript::ExecComBranch,
    &GameEventScript::ExecComEndScript,
    &GameEventScript::ExecComStartViewControl,
    &GameEventScript::ExecComEndViewControl,
    &GameEventScript::ExecComBranchGate,
    &GameEventScript::ExecComMoveToPoint,
    &GameEventScript::ExecComChangeAI,
    &GameEventScript::ExecComChangeChapter,
    &GameEventScript::ExecComGetCharaInfo,
    &GameEventScript::ExecComSetBattle,
    &GameEventScript::ExecComControlGimmick,
    &GameEventScript::ExecComSetBattleArea,
    &GameEventScript::ExecComGetGimmickInfo,
    &GameEventScript::ExecComReplacePoint,
    &GameEventScript::ExecComSetCharaInfo,
    &GameEventScript::ExecComAimGimmick,
    &GameEventScript::ExecComAimChara,
    &GameEventScript::ExecComMoveTeam,
    &GameEventScript::ExecComHideTeam,
    &GameEventScript::ExecComJoinTeam,
    &GameEventScript::ExecComInitTeamAction,
    &GameEventScript::ExecComCompleteTeam,
    &GameEventScript::ExecComAimGimmickTeam,
    &GameEventScript::ExecComAimCharaTeam,
    &GameEventScript::ExecComGetTeamInfo,
    &GameEventScript::ExecComSetTeamInfo,
    &GameEventScript::ExecComStartStopEvent,
    &GameEventScript::ExecComChangeBgm,
    &GameEventScript::ExecComSetMotion,
    &GameEventScript::ExecComGameClear,
    &GameEventScript::ExecComControlChara,
    &GameEventScript::ExecComSetMotionSet,
    &GameEventScript::ExecComShakeGround,
    &GameEventScript::ExecComSetBattleState,
    &GameEventScript::ExecComTerrainInteraction,
    &GameEventScript::ExecComBirdView,
    &GameEventScript::ExecComChangeCamera,
    &GameEventScript::ExecComCheckPoint,
    &GameEventScript::ExecComGetCharaAction,
    &GameEventScript::ExecComControlItem,
    &GameEventScript::ExecComFriendTactics,
    &GameEventScript::ExecComGetItemInfo,
    &GameEventScript::ExecComShakeCamera,
    &GameEventScript::ExecComOptionParts,
    &GameEventScript::ExecComPlayStopSe,
    &GameEventScript::ExecComCallTeam,
    &GameEventScript::ExecComInvokeSkill,
    &GameEventScript::ExecComKnockOut,
    &GameEventScript::ExecComSetBattleForce,
    &GameEventScript::ExecComChangePlayer,
    &GameEventScript::ExecComFollowTeam,
    &GameEventScript::ExecComSubtitle,
    &GameEventScript::ExecComShowLog,
    &GameEventScript::ExecComGetChaseInfo,
    &GameEventScript::ExecComSetChaseInfo,
    &GameEventScript::ExecComSetDrawing,
    &GameEventScript::ExecComControlPad,
    &GameEventScript::ExecComStartIf,
    &GameEventScript::ExecComEndIf,
    &GameEventScript::ExecComControlCamera,
    &GameEventScript::ExecComGetEventInfo,
    &GameEventScript::ExecComGetArenaInfo,
    &GameEventScript::ExecComSetArenaInfo,
    &GameEventScript::ExecComSetCrowd,
    &GameEventScript::ExecComSetRadar,
    &GameEventScript::ExecComSetMapParts,
    &GameEventScript::ExecComGetTreasureItem,
    &GameEventScript::ExecComSetTimer,
    &GameEventScript::ExecComOperateGimmick,
    &GameEventScript::ExecComControlEquipment,
    &GameEventScript::ExecComGetCharaCondition,
    &GameEventScript::ExecComLookAtTarget,
    &GameEventScript::ExecComPairAction,
    &GameEventScript::ExecComResetCamera,
    &GameEventScript::ExecComSwimInSea,
    &GameEventScript::ExecComShop,
    &GameEventScript::ExecComGetSongControl,
    &GameEventScript::ExecComSetSongControl,
    &GameEventScript::ExecComGetInventoryInfo,
    &GameEventScript::ExecComSetInventoryInfo,
    &GameEventScript::ExecComReplay,
    &GameEventScript::ExecComDoorAction,
    &GameEventScript::ExecComReturnToTitle,
    &GameEventScript::ExecComStartElevator,
    &GameEventScript::ExecComEndElevator,
    &GameEventScript::ExecComPrepareMapChange,
    &GameEventScript::ExecComTreasureAction,
    &GameEventScript::ExecComConstrainModel,
    &GameEventScript::ExecComLoadChara,
    &GameEventScript::ExecComReleaseChara,
    &GameEventScript::ExecComOpenMapLink,
    &GameEventScript::ExecComExp,
    &GameEventScript::ExecComSetMapArea,
    &GameEventScript::ExecComShowMapName,
    &GameEventScript::ExecComStartChapterIf,
    &GameEventScript::ExecComSetPickInfo,
    &GameEventScript::ExecComShow2D,
    &GameEventScript::ExecComSelectChara,
    &GameEventScript::ExecComOpenSave,
    &GameEventScript::ExecComReturnToTown,
};

atn::SoundHandle PlayEventSe(const char* name, float volume);  // 0x803935AC, name descriptive
atn::SoundHandle PlayEventSe(int sound, float volume);  // 0x803935FC, name descriptive

// Both return the square of the old length. Always inlined, the names are descriptive; the game has the two tests.
static inline float NormalizeSafe(atn::Vector3& v) {
    float squareLength = v.GetSquareLength();
    if (!(atn::Abs(squareLength) < FLT_EPSILON)) {
        v.Normalize();
    }
    return squareLength;
}
static inline float NormalizeIfNotZero(atn::Vector3& v) {
    float squareLength = v.GetSquareLength();
    if (squareLength > 0.0f) {
        v.Normalize();
    }
    return squareLength;
}

// The sphere that starts the pages of the areas. During a ControlWallSlash it is on the ground below.
static inline atn::Sphere GetEventSphere(const PlayerTask* player) {
    atn::Sphere sphere;
    sphere = player->mColliSphere;
    switch (player->GetCtrlMode()) {
    case CharaTask::CONTROL_MODE_PROGRAM:
        if (player->GetCtrlModeSub() == CharaTask::CTRL_SUB_WALL_SLASH) {
            atn::ColliResult entry;
            if (atn::ColliList::GetInstance()->FindSegmentHit(&entry, sphere.mCenter,
                                                              sphere.mCenter + atn::Vector3(0.0f, -100.0f, 0.0f),
                                                              atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                sphere.mCenter = entry.mPosition + atn::Vector3(0.0f, sphere.mRadius, 0.0f);
            }
        }
        break;
    }
    return sphere;
}

// Can the player use the key of the action.
static inline bool CanAct(const PlayerTask* player) {
    switch (player->GetCtrlMode()) {
    case CharaTask::CONTROL_MODE_NONE:
    case CharaTask::CONTROL_MODE_PLAYER:
    case CharaTask::CONTROL_MODE_MOTION:
    case CharaTask::CONTROL_MODE_AUGUR:
        if (!player->GetHide() && !player->GetCrouch() && player->mHideEndWait <= 0 && !player->HasCannonball()) {
            return true;
        }
        break;
    case CharaTask::CONTROL_MODE_PROGRAM:
        switch (player->GetCtrlModeSub()) {
        case 0x3C:
        case CharaTask::CTRL_SUB_SITTING:
            return true;
        }
        break;
    }
    return false;
}

// Test of the page that the camera starts.
static inline bool CanLook(const GameCamera* camera) {
    if (camera->GetMode() == GameCamera::MODE_SHOOT || camera->GetMode() == GameCamera::MODE_CONTROL ||
        camera->GetMode() == GameCamera::MODE_CROUCH) {
        if (GameTask::Order() == 0 || GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_NO_LOOK_TARGETS) <= 0) {
            return true;
        }
    }
    return false;
}

// With Config::mUseLookKey the key must be pressed, without it the view must have been the same for some time.
static inline int IsLookKey(int checkTime) {
    if (Config::instance_->mUseLookKey != 0) {
        return Config::instance_->GetKeyInput().On(CharaPadData::ACTION_LOOK);
    }
    GameTask* game = GameTask::instance_;
    if (game->GetCamera().IsModeChanged() || (checkTime != 0 && game->GetCamera().mModeFrame < 15)) {
        return 0;
    }
    return 1;
}

// First character of a manager. The friends are the players behind the first one.
static inline NpcTask* GetTop(NpcManager* manager) { return manager->GetCharaTop(); }
static inline EnemyTask* GetTop(EnemyManager* manager) { return manager->GetCharaTop(); }
static inline PlayerTask* GetTop(FriendManager* manager) { return manager->GetFriendTop(); }

// Class of the characters of a manager; the name is descriptive.
template <typename Manager>
struct CharaOf {};
template <>
struct CharaOf<NpcManager> {
    typedef NpcTask Type;
};
template <>
struct CharaOf<EnemyManager> {
    typedef EnemyTask Type;
};
template <>
struct CharaOf<FriendManager> {
    typedef PlayerTask Type;
};

// Always inlined, the name is descriptive. Inferred: the locals of the first two, only the registers show them.
static inline NpcTask* FindCharaById(NpcManager* manager, int id) {
    NpcTask* chara = manager->FindByScriptId(id);
    return chara;
}
static inline EnemyTask* FindCharaById(EnemyManager* manager, int id) {
    EnemyTask* chara = manager->FindByScriptId(id);
    return chara;
}
static inline PlayerTask* FindCharaById(FriendManager* manager, int id) {
    return PlayerManager::instance_->FindByScriptId(id);
}


// The names of the inline functions are descriptive.
static inline void Warp(CharaTask* chara, const gs::WarpPoint* point) {
    if (chara->GetHide()) {
        chara->EndHide();
    }
    if (chara->GetModelEfpPlaying()) {
        chara->StopModelEfp(0);
        chara->PlayModelEfp();
    }
    chara->SetPosition(point->mPosition);
    chara->SetRotation(atn::Vector3(0.0f, point->mRotationY, 0.0f));
    bool wasActive = chara->mColliCapsule.GetFlags() & atn::ColliBase::FLAG_ACTIVE;
    chara->Update();
    if (wasActive) {
        chara->mColliCapsule.SetFlags(atn::ColliBase::FLAG_ACTIVE);
    } else {
        chara->mColliCapsule.ClearFlags(atn::ColliBase::FLAG_ACTIVE);
    }
}

static inline void SetArmsVisible(CharaTask* chara, int visible) {
    if (visible != 0) {
        chara->ChangeArms(0, 0, 0);
    } else {
        if (chara->GetGuard()) {
            chara->SetGuard(0);
        }
        if (chara->GetHide()) {
            chara->EndHide();
        }
        chara->RemoveArms(0);
    }
}

// The point that the camera looks at: the neck, else about the same height from the head or the body.
static inline atn::Vector3 GetAttentionPosition(const CharaTask* chara) {
    const atn::ModelBase* model = chara->GetModel();
    const atn::Matrix3x4* neck = model->GetNodeMatrix("neck");
    if (neck != 0) {
        return atn::GetTranslation(*neck);
    }
    const atn::Matrix3x4* head = model->GetNodeMatrix("head");
    if (head != 0) {
        return atn::GetTranslation(*head) - atn::Vector3(0.0f, -1.0f, 0.0f);
    }
    const atn::Matrix3x4* body = model->GetNodeMatrix("spine1");
    if (body != 0) {
        return atn::GetTranslation(*body) + atn::Vector3(0.0f, 2.0f, 0.0f);
    }
    return chara->GetCapsuleCenter();
}

const gs::Command* GameEventScript::FindLabel(gs::EventScript* page, int label) const {
    const gs::Command* command = page->GetCommands();
    for (unsigned int i = 0; i < page->mCommandCount; i++) {
        if (command->mId == gs::Command::COMMAND_LABEL && !command->IsSkipped() &&
            static_cast<const Com009*>(command)->mLabel == label) {
            return command;
        }
        command = GetNextCommand(command);
    }
    return 0;
}

// Closes the window, unless the next command is a message as well.
void GameEventScript::CloseMessage(const gs::Command* next) {
    if (!IsMessage(next)) {
        GameUI::instance_->mMessageWindow->Close(0);
        PlayerManager::instance_->GetCharaTop()->SetControlMode(CharaTask::CONTROL_MODE_PLAYER);
    }
}

int GameEventScript::IsKeyPressed() const {
    if (IsKeyDisabled()) {
        return 0;
    }
    return Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_DECIDE);
}

CharaTask* GameEventScript::FindCharaOfType(int type, int id) const {
    CharaTask* chara = 0;
    switch (type) {
    case 0:
        chara = GetLeader();
        break;
    case TRIGGER_NPC:
        chara = NpcManager::instance_->FindByScriptId(id);
        if (TownTask::instance_ != 0 && chara != 0 && chara->IsPausedTask()) {
            chara = 0;
        }
        break;
    case TRIGGER_ENEMY:
        chara = EnemyManager::instance_->FindByScriptId(id);
        break;
    case TRIGGER_FRIEND:
        chara = PlayerManager::instance_->FindByScriptId(id);
        break;
    }
    return chara;
}

template <typename T>
bool GameEventScript::HasPage(const T& place) {
    for (unsigned int i = 0; i < place.mPages.size(); i++) {
        gs::EventScript* page = FindPage(place.mPages[i]);
        if (page != 0) {
            int chapterNo = GameTask::instance_->GetChapterNo();
            if (page->IsForChapter(chapterNo)) {
                return true;
            }
        }
    }
    return false;
}
// The pages of a character also need their conditions for global flags, if a flag of the character asks for it.
template <>
bool GameEventScript::HasPage(const gs::NpcSetPoint& point) {
    int onlyChapter = (point.mFlags & gs::NpcSetPoint::FLAG_ALL_CONDITIONS) != gs::NpcSetPoint::FLAG_ALL_CONDITIONS;
    for (unsigned int i = 0; i < point.mPages.size(); i++) {
        gs::EventScript* page = FindPage(point.mPages[i]);
        if (page != 0) {
            if ((onlyChapter && IsForChapter(page)) || (!onlyChapter && IsPageTrue(page, 1))) {
                return true;
            }
        }
    }
    return false;
}

// 0x803935AC
atn::SoundHandle PlayEventSe(const char* name, float volume) {
    if (atn::SoundManager::instance_ != 0) {
        atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_SYSTEM;
    }
    atn::SoundHandle sound = atn::SE::Play(name, volume, 0, -1);
    if (atn::SoundManager::instance_ != 0) {
        atn::SoundManager::instance_->mNextCategory = atn::SoundManager::CATEGORY_NORMAL;
    }
    return sound;
}

// 0x803935FC
atn::SoundHandle PlayEventSe(int sound, float volume) {
    return PlayEventSe(sSeNames[sound], volume);
}

// 0x80393610
GameEventScript* GameEventScript::SetTask(GameScene* scene, const char* name, int mapType, int mapSubId) {
    if (scene != 0) {
        return new (MEMORY_TAG_3, "", "", 0) GameEventScript(scene, name, mapType, mapSubId);
    }
    return 0;
}

// 0x803936A4
GameEventScript::GameEventScript(GameScene* scene, const char* name, int mapType, int mapSubId)
    : atn::Task(scene),
      mPageCount(0),
      mScene(scene),
      mIsRunning(0),
      mTriggerType(0),
      mId(0),
      mPage(0),
      mIsAIChanged(0),
      mLookPageId(-1),
      mLookFrames(0),
      mIsScriptIdSwapped(0),
      mKeyDisableFrames(0),
      mAttentionChara(0),
      mEventId(0),
      mUnkEC(0),
      mFlagChanged(0),
      mKeyPageInfo(0),
      mLookedPageId(0),
      mRecordLog(0),
      mLastRunning(0) {
    memset(mFileData, 0, sizeof(mFileData));
    mFiles[0].LoadRequest(name);
    if (mapType == MapTask::MAP_TYPE_TOWN && Config::instance_->mLoadTownSubScript != 0) {
        std::string path = "/game_scene/tw_subquest.sc";
        if (atn::FileExist(path.c_str()) && mapSubId != 3) {
            mFiles[1].LoadRequest(path.c_str());
        }
        path = "/game_scene/tw_hintnpc.sc";
        if (atn::FileExist(path.c_str())) {
            mFiles[2].LoadRequest(path.c_str());
        }
    } else {
        for (int i = 1; i < 3; i++) {
            std::string path = atn::FileGetNameWithoutExtension(name);
            path += "_sub";
            path += boost::lexical_cast<std::string>(i);
            path += ".sc";
            if (atn::FileExist(path.c_str())) {
                mFiles[i].LoadRequest(path.c_str());
            }
        }
    }
    memset(mMapPartsInfos, 0, sizeof(mMapPartsInfos));
}

// Inlined in the destructor (0x80394320) and removed by the linker. Name in LastWorld_tools.rso, assigned by its use:
// the event debug menu there passes the opposite of mRecordLog.
void GameEventScript::SetRecordLog(int record) {
    if (mRecordLog != record) {
        mRecordLog = record;
        if (atn::ErrorMessage::instance_ != 0) {
            if (mRecordLog != 0) {
                atn::ErrorMessage::instance_->AddMessage("EventScript Log START");
                CreateLogStates();
            } else {
                atn::ErrorMessage::instance_->AddMessage("EventScript Log END");
            }
        }
    }
}

// 0x80394320
GameEventScript::~GameEventScript() {
    SetRecordLog(0);
}

// Where the text of a command is, from the start of the command; {0, 0} for the ones that have only numbers.
struct CommandText {
    unsigned int mStart;
    unsigned int mEnd;
};

static CommandText GetCommandText(unsigned int id) {
    CommandText text = {0, 0};
    switch (id) {
        case gs::Command::COMMAND_COMMENT:
            text.mStart = sizeof(gs::Command);
            text.mEnd = sCommandSizes[id];
            break;
        case gs::Command::COMMAND_LABEL:
            text.mStart = sizeof(Com009);
            text.mEnd = sCommandSizes[id];
            break;
        case gs::Command::COMMAND_SET_MOTION:
            text.mStart = offsetof(Com039, mMotionName);
            text.mEnd = text.mStart + sizeof(Com039::mMotionName);
            break;
        case gs::Command::COMMAND_OPTION_PARTS:
            text.mStart = offsetof(Com054, mName);
            text.mEnd = text.mStart + sizeof(Com054::mName);
            break;
        case gs::Command::COMMAND_PLAY_STOP_SE:
            text.mStart = offsetof(Com055, mName);
            text.mEnd = text.mStart + sizeof(Com055::mName);
            break;
        case gs::Command::COMMAND_SET_MAP_PARTS:
            text.mStart = offsetof(Com076, mName);
            text.mEnd = text.mStart + sizeof(Com076::mName);
            break;
        case gs::Command::COMMAND_CONSTRAIN_MODEL:
            text.mStart = offsetof(Com098, mNodeName);
            text.mEnd = text.mStart + sizeof(Com098::mNodeName);
            break;
    }
    return text;
}

// Checks a script in the byte order of the disc without changing it: all pages and commands lie in the file, one page
// behind the other.
static bool IsValidScript(const char* data, unsigned int size) {
    const unsigned int kHeaderSize = 12;
    unsigned int count = tns::be_load<unsigned int>(data + 4);
    if (count > (size - kHeaderSize) / 8) {
        return false;
    }
    unsigned int end = kHeaderSize + count * 8;
    for (unsigned int i = 0; i < count; i++) {
        unsigned int position = tns::be_load<unsigned int>(data + kHeaderSize + i * 8 + 4);
        if (position < end || position % 4 != 0 || position > size || size - position < sizeof(gs::EventScript)) {
            return false;
        }
        unsigned int commandCount =
            tns::be_load<unsigned int>(data + position + offsetof(gs::EventScript, mCommandCount));
        position += sizeof(gs::EventScript);
        for (unsigned int j = 0; j < commandCount; j++) {
            if (size - position < sizeof(gs::Command)) {
                return false;
            }
            unsigned int id = tns::be_load<unsigned int>(data + position);
            if (id >= sizeof(sCommandSizes) / sizeof(sCommandSizes[0]) ||
                size - position < (unsigned int)sCommandSizes[id]) {
                return false;
            }
            position += sCommandSizes[id];
        }
        end = position;
    }
    return true;
}

// Turns a file from the byte order of the disc into that of the host, once. Everything in it is a word of 32 bits,
// apart from the texts of some commands. Returns false and leaves the file as it is if it is not a valid script.
static bool ConvertScript(char* data, unsigned int size) {
    const unsigned int kVersion = 6;  // the first word of every script on the disc
    const unsigned int kHeaderSize = 12;
    if (size < kHeaderSize) {
        return false;
    }
    if (tns::load_unaligned<unsigned int>(data) == kVersion) {
        return true;  // already done
    }
    if (tns::be_load<unsigned int>(data) != kVersion || !IsValidScript(data, size)) {
        return false;
    }
    // Nothing can fail from here on.
    unsigned int count = tns::be_load<unsigned int>(data + 4);
    tns::be_swap_in_place<unsigned int>(data, 3 + count * 2);
    const unsigned int* addresses = (const unsigned int*)(data + kHeaderSize);
    for (unsigned int i = 0; i < count; i++) {
        unsigned int position = addresses[i * 2 + 1];
        gs::EventScript* page = (gs::EventScript*)(data + position);
        tns::be_swap_in_place<unsigned int>(page, sizeof(gs::EventScript) / 4);
        position += sizeof(gs::EventScript);
        for (unsigned int j = 0; j < page->mCommandCount; j++) {
            unsigned int id = tns::be_load<unsigned int>(data + position);
            CommandText text = GetCommandText(id);
            for (unsigned int k = 0; k < (unsigned int)sCommandSizes[id]; k += 4) {
                if (k < text.mStart || k >= text.mEnd) {
                    tns::be_swap_in_place<unsigned int>(data + position + k);
                }
            }
            position += sCommandSizes[id];
        }
    }
    return true;
}

// 0x80394BA4
bool GameEventScript::Query() {
    for (int i = 0; i < 3; i++) {
        if (mFiles[i].IsLoading()) {
            return false;
        }
    }
    for (int i = 0; i < 3; i++) {
        if (mFiles[i].GetBuffer() != 0) {
            unsigned int size = mFiles[i].GetSize();
            if (!ConvertScript((char*)mFiles[i].GetBuffer(), size)) {
                OSReport("GameEventScript: file %d is not a valid script\n", i);
                continue;
            }
            AddAddresses(i, (const ScriptFile*)mFiles[i].GetBuffer(), size);
        }
    }
    return true;
}

// 0x80394C68
void GameEventScript::CreateLists() {
    mNpcs.Create(mScene->GetNpcSetPointList().size(), MEMORY_TAG_1);
    mEnemies.Create(mScene->GetEnemySetPointList().size(), MEMORY_TAG_1);
    mFriends.Create(mScene->GetFriendSetPointList().size(), MEMORY_TAG_1);
    mBoxes.Create(mScene->GetEventBoxList().size(), MEMORY_TAG_1);
    mSpheres.Create(mScene->GetEventSphereList().size(), MEMORY_TAG_1);
    mColliBoxes.Create(mScene->GetEventBoxList().size(), MEMORY_TAG_1);
    mLinkedBoxes.Create(mScene->GetEventBoxList().size(), MEMORY_TAG_1);
    mLinkedSpheres.Create(mScene->GetEventSphereList().size(), MEMORY_TAG_1);
    const atn::SimpleArray<gs::EventBox>& boxes = mScene->GetEventBoxList();
    for (unsigned int i = 0; i < boxes.size(); i++) {
        const gs::EventBox& box = boxes[i];
        atn::Vector3 position = box.mPosition;
        position.y += box.mSize.y;
        mColliBoxes[i].SetBox(position, atn::Vector3(0.0f, box.mRotationY, 0.0f), box.mSize);
        for (unsigned int j = 0; j < boxes.size(); j++) {
            const gs::EventBox& other = boxes[j];
            if (i == j || box.mParent == j || other.mParent == i ||
                (box.mParent >= 0 && box.mParent == other.mParent)) {
                mLinkedBoxes[i].push_back(j);
            }
        }
    }
    const atn::SimpleArray<gs::EventSphere>& spheres = mScene->GetEventSphereList();
    for (unsigned int i = 0; i < spheres.size(); i++) {
        const gs::EventSphere& sphere = spheres[i];
        for (unsigned int j = 0; j < spheres.size(); j++) {
            const gs::EventSphere& other = spheres[j];
            if (i == j || sphere.mParent == j || other.mParent == i ||
                (sphere.mParent >= 0 && sphere.mParent == other.mParent)) {
                mLinkedSpheres[i].push_back(j);
            }
        }
    }
    UpdateAllPages(1);
    mFrame = 0;
    mLookPageId = -1;
    mLookFrames = 0;
}

// Always inlined, in the destructor (0x80394320). It stands behind 0x80394C68: the strings of the Create
// functions come out in reverse order, and those for EventScriptState are the first (0x8087DD40).
// The name is descriptive.
void GameEventScript::CreateLogStates() {
    if (mNpcStates.size() == 0) {
        mNpcStates.Create(mScene->mNpcSetPointList.size(), MEMORY_TAG_1);
    }
    if (mEnemyStates.size() == 0) {
        mEnemyStates.Create(mScene->GetEnemySetPointList().size(), MEMORY_TAG_1);
    }
    if (mFriendStates.size() == 0) {
        mFriendStates.Create(mScene->mFriendSetPointList.size(), MEMORY_TAG_1);
    }
    if (mBoxStates.size() == 0) {
        mBoxStates.Create(mScene->GetEventBoxList().size(), MEMORY_TAG_1);
    }
    if (mSphereStates.size() == 0) {
        mSphereStates.Create(mScene->mEventSphereList.size(), MEMORY_TAG_1);
    }
}

// 0x803957F0
void GameEventScript::ClearNpcActivated(int id) {
    const atn::SimpleArray<gs::NpcSetPoint>& points = mScene->GetNpcSetPointList();
    for (unsigned int i = 0; i < points.size(); i++) {
        if (id == points[i].mId) {
            mNpcs[i].mFlags &= ~EventPageInfo::FLAG_ACTIVATED;
            return;
        }
    }
}

// 0x80396F44
template <typename T>
int GameEventScript::GetPageNo(const T& place) {
    if (place.mPageMode != 0 && GameTask::instance_ != 0) {
        bool isOn =
            GameTask::instance_->mIsDungeonFinished != 0
                ? (place.mPageMode & gs::EventBox::PAGE_MODE_AFTER_FINISH) != 0
                : (place.mPageMode & gs::EventBox::PAGE_MODE_BEFORE_FINISH) != 0;
        if (!isOn) {
            return -1;
        }
    }
    int isLeaving = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_LEAVE_DUNGEON);
    int pageNo = -1;
    for (int i = place.mPages.size() - 1; i >= 0; i--) {
        if (IsPageTrue(FindPage(place.mPages[i]), 0)) {
            pageNo = i;
            break;
        }
    }
    if (isLeaving != 0 && pageNo >= 0) {
        bool found = false;
        gs::EventScript* page = FindPage(place.mPages[pageNo]);
        for (int i = 0; i < page->mConditionCount; i++) {
            const gs::EventBootCondition& condition = page->mConditions[i];
            if (condition.mType == FLAG_GLOBAL && condition.mIndex == GLOBAL_FLAG_LEAVE_DUNGEON) {
                found = true;
                break;
            }
        }
        if (!found) {
            pageNo = -1;
        }
    }
    return pageNo;
}

// 0x80397BEC
template <typename Manager>
void GameEventScript::UpdatePages(const atn::SimpleArray<gs::NpcSetPoint>& points,
                                  atn::SimpleArray<EventPageInfo>& infos, atn::SimpleArray<EventScriptState>& states,
                                  Manager* manager, int type, int init, PlayerTask* player) {
    for (unsigned int i = 0; i < points.size(); i++) {
        const gs::NpcSetPoint& point = points[i];
        if (init != 0 && TownTask::instance_ != 0 && !HasPage(point)) {
            infos[i].mFlags |= EventPageInfo::FLAG_NO_PAGE;
        }
        if ((infos[i].mFlags & EventPageInfo::FLAG_NO_PAGE) != EventPageInfo::FLAG_NO_PAGE) {
            int no = GetPageNo(point);
            typename CharaOf<Manager>::Type* chara;
            for (chara = GetTop(manager); chara != 0; chara = chara->GetNext()) {
                if (point.mId == chara->GetScriptId()) {
                    break;
                }
            }
            gs::EventScript* page = no >= 0 ? FindPage(point.mPages[no]) : 0;
            if ((infos[i].mFlags & EventPageInfo::FLAG_ACTIVATED) != EventPageInfo::FLAG_ACTIVATED) {
                if (no >= 0) {
                    if (chara != 0 && !chara->IsPausedTask()) {
                        const gs::WarpPoint* start = mScene->FindPoint(page->mWarpPointId);
                        if (start != 0) {
                            chara->SetPosition(start->mPosition);
                            chara->SetRotation(atn::Vector3(0.0f, start->mRotationY, 0.0f));
                        }
                        chara->SetAITable(chara->mAiType, point.mPageAiNo);
                        chara->Activate();
                        infos[i].mFlags |= EventPageInfo::FLAG_ACTIVATED;
                    }
                } else if (chara != 0 && chara->IsQueriedTask() && !chara->IsFreezeTask()) {
                    chara->Deactivate();
                }
            } else if (no != infos[i].mPage && (chara != 0 || player == 0 || point.mId != player->GetScriptId())) {
                if (no >= 0) {
                    if ((chara->mAiType != chara->GetType() || point.mPageAiNo != chara->GetAiNo()) &&
                        point.mPageAiNo != 0) {
                        chara->SetAITable(chara->GetType(), point.mPageAiNo);
                    }
                    if (chara->IsFreezeTask()) {
                        const gs::WarpPoint* start = mScene->FindPoint(page->mWarpPointId);
                        if (start != 0) {
                            chara->SetPosition(start->mPosition);
                            chara->SetRotation(atn::Vector3(0.0f, start->mRotationY, 0.0f));
                        } else {
                            chara->SetPosition(point.mPosition);
                            chara->SetRotation(atn::Vector3(0.0f, point.mRotationY, 0.0f));
                        }
                        if (chara->IsEnemy() && chara->IsDead()) {
                            bool reset = true;
                            if (infos[i].mPage >= 0 && no >= 0) {
                                MapTask* map = mScene != 0 ? mScene->GetMap() : 0;
                                // In these maps an enemy keeps its state when its page changes.
                                if (map != 0 && map->mType == MapTask::MAP_TYPE_DUNGEON &&
                                    ((map->mId == db::DUNGEON_MOTHERS_TOMB && map->mSubId == 1) ||
                                     (map->mId == db::DUNGEON_SARMANDLE_TAVERN && map->mSubId == 1) ||
                                     (map->mId == db::DUNGEON_GURG_BASE && map->mSubId == 3) ||
                                     (map->mId == db::DUNGEON_TRIALS && map->mSubId == 1) ||
                                     (map->mId == db::DUNGEON_TRIALS && map->mSubId == 2) ||
                                     (map->mId == db::DUNGEON_FORTRESS_ISLAND && map->mSubId == 1) ||
                                     (map->mId == db::DUNGEON_FORTRESS_ISLAND && map->mSubId == 2) ||
                                     (map->mId == db::DUNGEON_FORTRESS_ISLAND && map->mSubId == 3) ||
                                     (map->mId == db::DUNGEON_FORTRESS_ISLAND && map->mSubId == 4) ||
                                     (map->mId == db::DUNGEON_LIZARD_CAVE_4 && map->mSubId == 3))) {
                                    reset = false;
                                }
                            }
                            if (GimmickManager::instance_ != 0 && GimmickManager::instance_->HasReinforcePoint(chara)) {
                                reset = false;
                            }
                            if (reset) {
                                chara->GetStatus()->ResetHpMp();
                                chara->GetStatus()->mLife = chara->GetStatus()->mBaseParam.mMaxLife;
                                chara->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
                                chara->SetTaskPause(0);
                                if (chara->IsInactive()) {
                                    chara->mInactive = 0;
                                }
                                chara->SetDeadDone(0);
                                chara->Update();
                            }
                        }
                        chara->Activate();
                    }
                } else if (!chara->IsFreezeTask()) {
                    chara->Deactivate();
                }
            }
            if (chara != 0 && !chara->IsFreezeTask() && page != 0) {
                if ((page->mFlags & gs::EventScript::FLAG_OTHER_SIDE) == gs::EventScript::FLAG_OTHER_SIDE) {
                    chara->SetFlag(CharaTask::CHARA_FLAG_OTHER_SIDE);
                } else {
                    chara->ClearFlag(CharaTask::CHARA_FLAG_OTHER_SIDE);
                }
            }
            if (no != infos[i].mPage) {
                infos[i].mFlags &= ~EventPageInfo::FLAG_ENTERED;
                infos[i].mFlags &= ~EventPageInfo::FLAG_INSIDE;
            }
            if (mRecordLog != 0) {
                states[i].mTrigger = type;
                states[i].mId = point.mId;
                states[i].mOldPage = infos[i].mPage;
                states[i].mNewPage = no;
            }
            infos[i].mPage = no;
        }
    }
}

// 0x80395848
void GameEventScript::UpdateAllPages(int init) {
    UpdatePages(mScene->mNpcSetPointList, mNpcs, mNpcStates, NpcManager::instance_, TRIGGER_NPC, init, 0);
    UpdatePages(mScene->GetEnemySetPointList(), mEnemies, mEnemyStates, EnemyManager::instance_, TRIGGER_ENEMY, init,
                0);
    UpdatePages(mScene->mFriendSetPointList, mFriends, mFriendStates, FriendManager::instance_, TRIGGER_FRIEND, init,
                PlayerManager::instance_->GetCharaTop());
    const atn::SimpleArray<gs::EventBox>& boxes = mScene->GetEventBoxList();
    for (unsigned int i = 0; i < boxes.size(); i++) {
        const gs::EventBox& box = boxes[i];
        if (box.mParent < 0) {
            if (init != 0 && TownTask::instance_ != 0 && !HasPage(box)) {
                mBoxes[i].mFlags |= EventPageInfo::FLAG_NO_PAGE;
            }
            if ((mBoxes[i].mFlags & EventPageInfo::FLAG_NO_PAGE) != EventPageInfo::FLAG_NO_PAGE) {
                int no = GetPageNo(box);
                if (box.mHasTreasure != 0) {
                    const db::TreasureTable* treasure = db::GetTreasureTable(box.mTreasureNo);
                    if (treasure != 0 && GameTask::instance_ != 0 &&
                        GameTask::instance_->GetGlobalFlag(treasure->mFlagNo) > 0) {
                        no = -1;
                    }
                }
                mBoxes[i].mFlags &= ~EventPageInfo::FLAG_LEFT;
                if (no != mBoxes[i].mPage) {
                    mBoxes[i].mFlags &= ~EventPageInfo::FLAG_ENTERED;
                    mBoxes[i].mFlags &= ~EventPageInfo::FLAG_INSIDE;
                    mBoxes[i].mPage = no;
                    gs::EventScript* page = no >= 0 ? FindPage(box.mPages[no]) : 0;
                    if (page != 0 &&
                        (page->mFlags & gs::EventScript::FLAG_COLLISION) == gs::EventScript::FLAG_COLLISION) {
                        mColliBoxes[i].SetFlags(atn::ColliBase::FLAG_ACTIVE);
                        mColliBoxes[i].SetAttributeFlags(box.mAttribute);
                        mColliBoxes[i].SetAttributeId(box.mAttributeId);
                        mColliBoxes[i].SetFlag(atn::ColliBase::FLAG_BIRD_VIEW,
                                               (page->mFlags & gs::EventScript::FLAG_BIRD_VIEW) ==
                                               gs::EventScript::FLAG_BIRD_VIEW);
                    } else {
                        mColliBoxes[i].ClearFlags(atn::ColliBase::FLAG_ACTIVE);
                    }
                }
                if (mRecordLog != 0) {
                    mBoxStates[i].mTrigger = TRIGGER_EVENT_BOX;
                    mBoxStates[i].mId = box.mId;
                    // BUG: mPage is the new page already.
                    mBoxStates[i].mOldPage = mBoxes[i].mPage;
                    mBoxStates[i].mNewPage = no;
                }
            }
        }
    }
    const atn::SimpleArray<gs::EventSphere>& spheres = mScene->GetEventSphereList();
    for (unsigned int i = 0; i < spheres.size(); i++) {
        const gs::EventSphere& sphere = spheres[i];
        if (sphere.mParent < 0) {
            if (init != 0 && TownTask::instance_ != 0 && !HasPage(sphere)) {
                mSpheres[i].mFlags |= EventPageInfo::FLAG_NO_PAGE;
            }
            if ((mSpheres[i].mFlags & EventPageInfo::FLAG_NO_PAGE) != EventPageInfo::FLAG_NO_PAGE) {
                int no = GetPageNo(sphere);
                mSpheres[i].mFlags &= ~EventPageInfo::FLAG_LEFT;
                if (no != mSpheres[i].mPage) {
                    mSpheres[i].mFlags &= ~EventPageInfo::FLAG_ENTERED;
                    mSpheres[i].mFlags &= ~EventPageInfo::FLAG_INSIDE;
                    mSpheres[i].mPage = no;
                }
                if (mRecordLog != 0) {
                    mSphereStates[i].mTrigger = TRIGGER_EVENT_SPHERE;
                    mSphereStates[i].mId = sphere.mId;
                    // BUG: mPage is the new page already.
                    mSphereStates[i].mOldPage = mSpheres[i].mPage;
                    mSphereStates[i].mNewPage = no;
                }
            }
        }
    }
}

// 0x80398530
bool GameEventScript::IsForChapter(const gs::EventScript* page) const {
    return page->IsForChapter(GameTask::instance_->GetChapterNo());
}

// 0x80398590.
bool GameEventScript::IsPageTrue(const gs::EventScript* page, int onlyGlobal) {
    bool result = false;
    if (page != 0 && IsForChapter(page)) {
        result = true;
        for (int i = 0; i < page->mConditionCount; i++) {
            const gs::EventBootCondition& condition = page->mConditions[i];
            if (onlyGlobal == 0 || condition.mType == FLAG_GLOBAL) {
                if (!IsTrue(page->mId, &condition)) {
                    result = false;
                    break;
                }
            }
        }
    }
    return result;
}

// 0x80398704
void GameEventScript::Execute() {
    if (Config::instance_->mPauseScriptExecute != 0) {
        return;
    }
    if (mAttentionChara != 0 && GameTask::instance_ != 0) {
        GameTask::instance_->GetCamera().GetAttention().mPosition = GetAttentionPosition(mAttentionChara);
    }
    if (mIsRunning != 0) {
        if (!ContinueCommand()) {
            return;
        }
    }
    mIsRunning = 0;
    for (unsigned int i = 0; i < mPointMoves.size();) {
        PointMoveInfo info = mPointMoves[i];
        if (info.mChara->mPointMove.IsStopped() != 0) {
            mPointMoves.erase(mPointMoves.begin() + i);
            if (info.mNext != 0 && !RunPage(info.mPage, info.mNext)) {
                mIsRunning = 1;
                mTriggerType = info.mTrigger;
                mId = info.mId;
                return;
            }
        } else {
            i++;
        }
    }
    if (mFlagChanged != 0) {
        mFlagChanged = 0;
        EndStoppedEvent();
    }
    UpdateAllPages(0);
    if (mIsAIChanged != 0) {
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        if (player->mPointMove.IsStopped() != 0) {
            player->SetControlMode(CharaTask::CONTROL_MODE_PLAYER);
            mIsAIChanged = 0;
        }
    }
    if (mRecordLog != 0 && (mIsRunning == 0 || mLastRunning == 0)) {
        mLastRunning = mIsRunning;
        WritePageLog(mNpcStates);
        WritePageLog(mEnemyStates);
        WritePageLog(mFriendStates);
        WritePageLog(mSphereStates);
        WritePageLog(mBoxStates);
    }
    mKeyPageInfo = 0;
    FindKeyPage(NpcManager::instance_, mScene->mNpcSetPointList, mNpcs, TRIGGER_NPC);
    FindKeyPage(EnemyManager::instance_, mScene->GetEnemySetPointList(), mEnemies, TRIGGER_ENEMY);
    FindKeyPage(FriendManager::instance_, mScene->mFriendSetPointList, mFriends, TRIGGER_FRIEND);
    FindKeyBox();
    FindKeySphere();
    GameUI::instance_->mAccessPoints.clear();
    if (GameUI* other = CoopPlayers::GetOtherUI(GameUI::instance_)) {
        other->mAccessPoints.clear();
    }
    ShowMarks(NpcManager::instance_, mScene->mNpcSetPointList, mNpcs, TRIGGER_NPC);
    ShowMarks(EnemyManager::instance_, mScene->GetEnemySetPointList(), mEnemies, TRIGGER_ENEMY);
    ShowMarks(FriendManager::instance_, mScene->mFriendSetPointList, mFriends, TRIGGER_FRIEND);
    ShowBoxMarks();
    ShowSphereMarks();
    mLookedPageId = 0;
    if (mIsRunning == 0) {
        StartPages(NpcManager::instance_, mScene->mNpcSetPointList, mNpcs, TRIGGER_NPC);
    }
    if (mIsRunning == 0) {
        StartPages(EnemyManager::instance_, mScene->GetEnemySetPointList(), mEnemies, TRIGGER_ENEMY);
    }
    if (mIsRunning == 0) {
        StartPages(FriendManager::instance_, mScene->mFriendSetPointList, mFriends, TRIGGER_FRIEND);
    }
    if (mIsRunning == 0) {
        StartBoxPages();
    }
    if (mIsRunning == 0) {
        StartSpherePages();
    }
    if (mLookedPageId == 0) {
        mLookPageId = 0;
        mLookFrames = 0;
    }
    mFrame++;
    if (mIsRunning == 0 && mKeyDisableFrames > 0) {
        mKeyDisableFrames--;
    }
    EndStoppedEvent();
}

// 0x80399148
void GameEventScript::StartBoxPages() {
    mChara = 0;
    mTriggerType = TRIGGER_EVENT_BOX;
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    atn::Sphere playerSphere = GetEventSphere(player);
    const atn::SimpleArray<gs::EventBox>& boxes = mScene->GetEventBoxList();
    GameUI::IconInfo help;
    for (unsigned int i = 0; i < boxes.size(); i++) {
        bool end = false;
        const gs::EventBox& place = boxes[i];
        mId = place.mId;
        int no = place.mParent >= 0 ? place.mParent : i;
        EventPageInfo& info = mBoxes[no];
        if (info.mPage >= 0) {
            mPage = info.mPage;
            gs::EventScript* page = FindPage(boxes[no].mPages[info.mPage]);
            if (page != 0) {
                bool start = false;
                if (page->mTrigger == gs::EventScript::TRIGGER_KEY) {
                    if ((info.mFlags & EventPageInfo::FLAG_KEY) == EventPageInfo::FLAG_KEY && mKeyPageInfo == &info) {
                        help.mHasPriority = 1;
                        help.mAction = GameUI::IconInfo::ICON_TALK;
                        switch (page->mKeyHelpKind) {
                        case gs::EventScript::KEY_HELP_OPEN:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_OPEN;
                            break;
                        case gs::EventScript::KEY_HELP_UP:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_UP;
                            break;
                        case gs::EventScript::KEY_HELP_DOWN:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_DOWN;
                            break;
                        case gs::EventScript::KEY_HELP_CHECK:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_CHECK;
                            break;
                        case gs::EventScript::KEY_HELP_OPERATE:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_OPERATE;
                            break;
                        case gs::EventScript::KEY_HELP_TALK:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_TALK;
                            break;
                        case gs::EventScript::KEY_HELP_SHOP:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_SHOP;
                            break;
                        case gs::EventScript::KEY_HELP_MAP:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_MAP;
                            break;
                        case gs::EventScript::KEY_HELP_WATCH:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_WATCH;
                            break;
                        case gs::EventScript::KEY_HELP_UPGRADE:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_UPGRADE;
                            break;
                        case gs::EventScript::KEY_HELP_COVERSLIP:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_COVERSLIP;
                            break;
                        default:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_OPEN;
                            break;
                        }
                        GameUI::instance_->mButtonRHelp = help;
                        if (IsKeyPressed()) {
                            mKeyDisableFrames = 36;
                            start = true;
                            if (GameUI::instance_ != 0) {
                                GameUI::instance_->ClearButtonHelp();
                            }
                        }
                    }
                } else if (page->mTrigger == gs::EventScript::TRIGGER_ENTER) {
                    if (IsTouchingBox(i, playerSphere, 1)) {
                        if ((info.mFlags & EventPageInfo::FLAG_ENTERED) != EventPageInfo::FLAG_ENTERED) {
                            start = true;
                        }
                        info.mFlags |= EventPageInfo::FLAG_ENTERED;
                    } else {
                        info.mFlags &= ~EventPageInfo::FLAG_ENTERED;
                    }
                } else if (page->mTrigger == gs::EventScript::TRIGGER_LEAVE) {
                    if (IsTouchingBox(i, playerSphere, 1)) {
                        info.mFlags |= EventPageInfo::FLAG_INSIDE;
                    } else {
                        if ((info.mFlags & EventPageInfo::FLAG_INSIDE) == EventPageInfo::FLAG_INSIDE) {
                            start = true;
                        }
                        info.mFlags &= ~EventPageInfo::FLAG_INSIDE;
                    }
                } else if (page->mTrigger == gs::EventScript::TRIGGER_OUTSIDE) {
                    if (!IsTouchingBox(i, playerSphere, 1)) {
                        if ((info.mFlags & EventPageInfo::FLAG_LEFT) != EventPageInfo::FLAG_LEFT) {
                            start = true;
                        }
                        info.mFlags |= EventPageInfo::FLAG_LEFT;
                    }
                } else if (page->mTrigger == gs::EventScript::TRIGGER_AUTO) {
                    start = true;
                }
                if (start) {
                    SetPageStarted(page);
                    if (!RunPage(page, page->GetCommands())) {
                        mIsRunning = 1;
                        end = true;
                    }
                }
            }
            if (mIsRunning != 0) {
                end = true;
            }
        }
        if (end) {
            break;
        }
    }
}

// 0x80399734. The lines of the camera are written out in the three cases, as in GameEventScript::IsLookedAt and
// LastCocoonImago::ShowTargetMark. Follows the public decompilation of the European version
// (TheSoraHD/TheLastStoryDecomp, CC0).
void GameEventScript::StartSpherePages() {
    mChara = 0;
    mTriggerType = TRIGGER_EVENT_SPHERE;
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    atn::Sphere playerSphere = GetEventSphere(player);
    const atn::SimpleArray<gs::EventSphere>& spheres = mScene->GetEventSphereList();
    GameUI::IconInfo help;
    for (unsigned int i = 0; i < spheres.size(); i++) {
        bool end = false;
        const gs::EventSphere& place = spheres[i];
        mId = place.mId;
        int no = place.mParent >= 0 ? place.mParent : i;
        EventPageInfo& info = mSpheres[no];
        if (info.mPage >= 0) {
            mPage = info.mPage;
            gs::EventScript* page = FindPage(spheres[no].mPages[info.mPage]);
            if (page != 0) {
                bool start = false;
                switch (page->mTrigger) {
                case gs::EventScript::TRIGGER_KEY:
                    if ((info.mFlags & EventPageInfo::FLAG_KEY) == EventPageInfo::FLAG_KEY && mKeyPageInfo == &info) {
                        help.mHasPriority = 1;
                        help.mAction = GameUI::IconInfo::ICON_TALK;
                        switch (page->mKeyHelpKind) {
                        case gs::EventScript::KEY_HELP_OPEN:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_OPEN;
                            break;
                        case gs::EventScript::KEY_HELP_UP:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_UP;
                            break;
                        case gs::EventScript::KEY_HELP_DOWN:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_DOWN;
                            break;
                        case gs::EventScript::KEY_HELP_CHECK:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_CHECK;
                            break;
                        case gs::EventScript::KEY_HELP_OPERATE:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_OPERATE;
                            break;
                        case gs::EventScript::KEY_HELP_TALK:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_TALK;
                            break;
                        case gs::EventScript::KEY_HELP_SHOP:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_SHOP;
                            break;
                        case gs::EventScript::KEY_HELP_MAP:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_MAP;
                            break;
                        case gs::EventScript::KEY_HELP_WATCH:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_WATCH;
                            break;
                        case gs::EventScript::KEY_HELP_UPGRADE:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_UPGRADE;
                            break;
                        case gs::EventScript::KEY_HELP_COVERSLIP:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_COVERSLIP;
                            break;
                        default:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_OPEN;
                            break;
                        }
                        GameUI::instance_->mButtonRHelp = help;
                        if (IsKeyPressed()) {
                            mKeyDisableFrames = 36;
                            start = true;
                            if (GameUI::instance_ != 0) {
                                GameUI::instance_->ClearButtonHelp();
                            }
                        }
                    }
                    break;
                case gs::EventScript::TRIGGER_ENTER:
                    if (IsTouchingSphere(i, playerSphere, 1)) {
                        if ((info.mFlags & EventPageInfo::FLAG_ENTERED) != EventPageInfo::FLAG_ENTERED) {
                            start = true;
                        }
                        info.mFlags |= EventPageInfo::FLAG_ENTERED;
                    } else {
                        info.mFlags &= ~EventPageInfo::FLAG_ENTERED;
                    }
                    break;
                case gs::EventScript::TRIGGER_LEAVE:
                    if (IsTouchingSphere(i, playerSphere, 1)) {
                        info.mFlags |= EventPageInfo::FLAG_INSIDE;
                    } else {
                        if ((info.mFlags & EventPageInfo::FLAG_INSIDE) == EventPageInfo::FLAG_INSIDE) {
                            start = true;
                        }
                        info.mFlags &= ~EventPageInfo::FLAG_INSIDE;
                    }
                    break;
                case gs::EventScript::TRIGGER_OUTSIDE:
                    if (!IsTouchingSphere(i, playerSphere, 1)) {
                        if ((info.mFlags & EventPageInfo::FLAG_LEFT) != EventPageInfo::FLAG_LEFT) {
                            start = true;
                        }
                        info.mFlags |= EventPageInfo::FLAG_LEFT;
                    }
                    break;
                case gs::EventScript::TRIGGER_AUTO:
                    start = true;
                    break;
                case gs::EventScript::TRIGGER_LOOK: {
                    GameTask* game = GameTask::instance_;
                    atn::Sphere target;
                    target.mCenter = place.mPosition;
                    target.mRadius = place.mRadius;
                    if (CanLook(&game->GetCamera())) {
                        atn::Segment line;
                        line.mStart = game->GetCamera().mCamera.GetPosition();
                        line.mEnd = game->GetCamera().mCamera.GetTarget();
                        line.mEnd -= line.mStart;
                        line.mEnd.Normalize();
                        line.mEnd *= 1200.0f;
                        line.mEnd += line.mStart;
                        atn::Sphere sphere = target;
                        if (atn::IsOverlap(line, sphere) &&
                            IsSightClear(line.mStart, sphere.mCenter, sphere.mRadius) && IsLookKey(1)) {
                            start = true;
                        }
                    }
                    break;
                }
                case gs::EventScript::TRIGGER_LOOK_LONG: {
                    bool isLookedAt = false;
                    atn::Sphere target;
                    target.mCenter = place.mPosition;
                    target.mRadius = place.mRadius;
                    GameTask* game = GameTask::instance_;
                    if (CanLook(&game->GetCamera())) {
                        atn::Segment line;
                        line.mStart = game->GetCamera().mCamera.GetPosition();
                        line.mEnd = game->GetCamera().mCamera.GetTarget();
                        line.mEnd -= line.mStart;
                        line.mEnd.Normalize();
                        line.mEnd *= 80.0f;
                        line.mEnd += line.mStart;
                        atn::Sphere sphere = target;
                        if (atn::IsOverlap(line, sphere) &&
                            IsSightClear(line.mStart, sphere.mCenter, sphere.mRadius) && IsLookKey(1)) {
                            isLookedAt = true;
                            if (mLookPageId != page->mId) {
                                mLookFrames = 0;
                            }
                            mLookPageId = page->mId;
                            if (mLookedPageId == 0) {
                                mLookedPageId = mLookPageId;
                            }
                            mLookFrames++;
                            int waitType = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_LOOK_WAIT_TYPE);
                            if (mLookFrames > sWaitTimes[waitType]) {
                                mLookFrames = 0;
                                start = true;
                                PlayEventSe(5, 1.0f);
                            }
                        }
                    }
                    if (!isLookedAt && mLookPageId == page->mId) {
                        mLookFrames = 0;
                    }
                    break;
                }
                case gs::EventScript::TRIGGER_LOOK_MARK: {
                    GameCamera* camera = &GameTask::instance_->GetCamera();
                    atn::Sphere target;
                    target.mCenter = place.mPosition;
                    target.mRadius = place.mRadius;
                    if (CanLook(camera)) {
                        atn::Segment line;
                        line.mStart = camera->GetCamera().GetPosition();
                        line.mEnd = camera->GetCamera().GetTarget();
                        line.mEnd -= line.mStart;
                        line.mEnd.Normalize();
                        line.mEnd *= 1200.0f;
                        line.mEnd += line.mStart;
                        atn::Sphere sphere = target;
                        float distance = sphere.mCenter.GetDistance(camera->GetCamera().GetPosition());
                        atn::Vector3 corner0(-target.mRadius, -target.mRadius, 0.0f);
                        atn::Vector3 corner1(target.mRadius, target.mRadius, 0.0f);
                        atn::Matrix3x4 matrix = atn::GetRotationMatrix(camera->GetCamera().mInverseViewMtx);
                        corner0.Transform(matrix);
                        corner1.Transform(matrix);
                        atn::Vector3 screen0 = target.mCenter + corner0;
                        screen0 = atn::RenderManager::instance_->GetScreenPosition(screen0);
                        atn::Vector3 screen1 = target.mCenter + corner1;
                        screen1 = atn::RenderManager::instance_->GetScreenPosition(screen1);
                        atn::Vector2 center(0.5f * (screen0.x + screen1.x), 0.5f * (screen0.y + screen1.y));
                        atn::Vector2 size(0.5f * atn::Abs(screen0.x - screen1.x),
                                          0.5f * atn::Abs(screen0.y - screen1.y));
                        size.x += 12.0f;
                        size.y += 12.0f;
                        bool isLockOn = false;
                        if (atn::IsOverlap(line, sphere) &&
                            IsSightClear(line.mStart, sphere.mCenter, sphere.mRadius) && IsLookKey(1)) {
                            isLockOn = true;
                            GameUI::instance_->StartAspectEvent(target.mCenter + corner0, target.mCenter + corner1);
                            start = true;
                            camera->TurnTo(target.mCenter);
                            PlayEventSe(5, 1.0f);
                        }
                        if (!isLockOn && distance < 1200.0f) {
                            if (IsSightClear(line.mStart, sphere.mCenter, sphere.mRadius) ||
                                (GameTask::instance_ != 0 &&
                                 GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SEEK_COLLISION_OFF) != 0)) {
                                atn::Vector3 screen(center.x, center.y, screen0.z);
                                GameUI::instance_->AddTargetLock(target.mCenter, screen, size, distance);
                            }
                        }
                    }
                    break;
                }
                }
                if (start) {
                    SetPageStarted(page);
                    if (!RunPage(page, page->GetCommands())) {
                        mIsRunning = 1;
                        end = true;
                    }
                }
            }
            if (mIsRunning != 0) {
                end = true;
            }
        }
        if (end) {
            break;
        }
    }
}

// 0x8039AB10
void GameEventScript::FindKeyBox() {
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    atn::Sphere playerSphere = GetEventSphere(player);
    const atn::SimpleArray<gs::EventBox>& list = mScene->GetEventBoxList();
    for (unsigned int i = 0; i < list.size(); i++) {
        const gs::EventBox& box = list[i];
        int no = box.mParent >= 0 ? box.mParent : i;
        EventPageInfo& info = mBoxes[no];
        if (info.mPage >= 0) {
            info.mFlags &= ~EventPageInfo::FLAG_KEY;
            gs::EventScript* page = FindPage(list[no].mPages[info.mPage]);
            if (page != 0 && page->mTrigger == gs::EventScript::TRIGGER_KEY) {
                int canStart = 1;
                if (box.mIsFrontOnly != 0) {
                    atn::Vector3 boxDirection(0.0f, 0.0f, 1.0f);
                    boxDirection.Transform(atn::RotMatrix('y', (float)M_PI + box.mRotationY));
                    atn::Vector3 playerDirection = player->GetDirection();
                    canStart &= boxDirection.Dot(playerDirection) > 0.70710677f;
                }
                canStart &= IsTouchingBox(i, playerSphere, 0);
                if (canStart && CanAct(player) && !IsKeyDisabled()) {
                    info.mFlags |= EventPageInfo::FLAG_KEY;
                    info.mSquareDistance = -1.0f;
                    if (mKeyPageInfo == 0 || info.mSquareDistance < mKeyPageInfo->mSquareDistance) {
                        mKeyPageInfo = &info;
                    }
                }
            }
        }
    }
}

// 0x8039AF50
void GameEventScript::FindKeySphere() {
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    atn::Sphere playerSphere = GetEventSphere(player);
    const atn::SimpleArray<gs::EventSphere>& list = mScene->GetEventSphereList();
    for (unsigned int i = 0; i < list.size(); i++) {
        const gs::EventSphere& sphere = list[i];
        int no = sphere.mParent >= 0 ? sphere.mParent : i;
        EventPageInfo& info = mSpheres[no];
        if (info.mPage >= 0) {
            info.mFlags &= ~EventPageInfo::FLAG_KEY;
            gs::EventScript* page = FindPage(list[no].mPages[info.mPage]);
            if (page != 0 && page->mTrigger == gs::EventScript::TRIGGER_KEY) {
                int canStart = IsTouchingSphere(i, playerSphere, 0);
                if (canStart && CanAct(player) && !IsKeyDisabled()) {
                    info.mFlags |= EventPageInfo::FLAG_KEY;
                    info.mSquareDistance = -1.0f;
                    if (mKeyPageInfo == 0 || info.mSquareDistance < mKeyPageInfo->mSquareDistance) {
                        mKeyPageInfo = &info;
                    }
                }
            }
        }
    }
}

// 0x8039B2BC
void GameEventScript::ShowBoxMarks() {
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    atn::Sphere playerSphere;
    playerSphere = player->mColliSphere;
    atn::Sphere nearSphere = playerSphere;
    nearSphere.mRadius = 150.0f;
    atn::Sphere actionSphere;
    actionSphere.mCenter = player->mColliSphere.mCenter;
    actionSphere.mRadius = 30.0f;
    atn::Sphere farSphere = actionSphere;
    farSphere.mRadius = 170.0f;
    const atn::SimpleArray<gs::EventBox>& boxes = mScene->GetEventBoxList();
    for (unsigned int i = 0; i < boxes.size(); i++) {
        const gs::EventBox& box = boxes[i];
        int no = box.mParent >= 0 ? box.mParent : i;
        EventPageInfo& info = mBoxes[no];
        if (info.mPage >= 0) {
            atn::Box colliBox;
            colliBox.mHalfSize = box.mSize;
            colliBox.mMatrix = atn::TransMatrix(box.mPosition);
            colliBox.mMatrix.RotateY(box.mRotationY);
            gs::EventScript* page = FindPage(boxes[no].mPages[info.mPage]);
            if (page != 0 && (mIsRunning == 0 || page->mTrigger != gs::EventScript::TRIGGER_KEY) &&
                atn::IsOverlap(farSphere, colliBox) && !IsKeyDisabled() &&
                (CanAct(player) || page->mTrigger != gs::EventScript::TRIGGER_KEY)) {
                GameUI::AccessPoint mark;
                if (page->mMarkType <= 0) {
                    if (page->mTrigger != gs::EventScript::TRIGGER_KEY) {
                        continue;
                    }
                    mark.mType = GameUI::AccessPoint::TYPE_NONE;
                } else {
                    mark.mType = page->mMarkType;
                }
                mark.mPosition = box.mPosition + atn::Vector3(0.0f, 15.0f, 0.0f);
                mark.mIsSelected = mKeyPageInfo == &info;
                mark.mIsFar = !atn::IsOverlap(nearSphere, colliBox);
                mark.mAlpha = (player->GetPosition().GetDistance(mark.mPosition) - 30.0f) / 120.0f;
                mark.mAlpha = 1.0f - CLAMP_RATE(mark.mAlpha);
                mark.mChara = 0;
                GameUI::instance_->AddAccessPoint(mark);
            }
        }
    }
}

// 0x8039B7B0
void GameEventScript::ShowSphereMarks() {
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    atn::Sphere playerSphere;
    playerSphere = player->mColliSphere;
    atn::Sphere nearSphere = playerSphere;
    nearSphere.mRadius = 150.0f;
    atn::Sphere actionSphere;
    actionSphere.mCenter = player->mColliSphere.mCenter;
    actionSphere.mRadius = 30.0f;
    atn::Sphere farSphere = actionSphere;
    farSphere.mRadius = 170.0f;
    const atn::SimpleArray<gs::EventSphere>& spheres = mScene->GetEventSphereList();
    for (unsigned int i = 0; i < spheres.size(); i++) {
        const gs::EventSphere& place = spheres[i];
        int no = place.mParent >= 0 ? place.mParent : i;
        EventPageInfo& info = mSpheres[no];
        if (info.mPage >= 0) {
            atn::Sphere sphere;
            sphere.mCenter = place.mPosition;
            sphere.mRadius = place.mRadius;
            gs::EventScript* page = FindPage(spheres[no].mPages[info.mPage]);
            if (page != 0 && (mIsRunning == 0 || page->mTrigger != gs::EventScript::TRIGGER_KEY) &&
                atn::IsOverlap(farSphere, sphere) && !IsKeyDisabled() &&
                (CanAct(player) || page->mTrigger != gs::EventScript::TRIGGER_KEY)) {
                GameUI::AccessPoint mark;
                if (page->mMarkType <= 0) {
                    if (page->mTrigger != gs::EventScript::TRIGGER_KEY) {
                        continue;
                    }
                    mark.mType = GameUI::AccessPoint::TYPE_NONE;
                } else {
                    mark.mType = page->mMarkType;
                }
                mark.mPosition = place.mPosition + atn::Vector3(0.0f, 15.0f, 0.0f);
                mark.mIsSelected = mKeyPageInfo == &info;
                mark.mIsFar = !atn::IsOverlap(nearSphere, sphere);
                mark.mAlpha = (player->GetPosition().GetDistance(mark.mPosition) - 30.0f) / 120.0f;
                mark.mAlpha = 1.0f - CLAMP_RATE(mark.mAlpha);
                mark.mChara = 0;
                GameUI::instance_->AddAccessPoint(mark);
            }
        }
    }
}

// Always inlined: 0x80399148, 0x80399734 and StartPages. It stands here because of find_insert_position of
// mStartedPages, which the compiler writes behind the function that mentions it first (0x8039BC0C).
void GameEventScript::SetPageStarted(gs::EventScript* page) {
    for (int i = 0; i < page->mConditionCount; i++) {
        if (page->mConditions[i].mType < 0) {
            mStartedPages[page->mId] = true;
            break;
        }
    }
}

// 0x8039BC6C
void GameEventScript::Draw() {
    if (Config::instance_->mDebugSceneFlag != 0) {
        atn::DrawHelper::instance_->DrawD2Rect(320.0f, 240.0f, 0.0f, 300.0f, 28.0f, 0x80000000);
        if (mIsRunning != 0) {
            char text[0x100];
            sprintf(text, "%s  ID:%d  PAGE:%d", sTriggerNames[mTriggerType], mId, mPage + 1);
            atn::DrawHelper::instance_->DrawFont(330.0f, 240.0f, 0.0f, 14.0f, 14.0f, text, 0xFFFFFFFF, false, 0, 0.0f,
                                                 false);
            if (mCurrentPage != 0 && mCommand != 0) {
                sprintf(text, "COM:%s", sCommandNames[mCommand->mId]);
                atn::DrawHelper::instance_->DrawFont(330.0f, 254.0f, 0.0f, 14.0f, 14.0f, text, 0xFFFFFFFF, true, 1,
                                                     0.0f, false);
            }
        }
    }
}

// 0x8039BDB4. Reads the head of the file step by step. That is an inference: Query keeps the call of this function, so
// it has more than the 14 statements up to which the compiler inlines,
// and a read through the members of ScriptFile has less.
void GameEventScript::AddAddresses(int index, const ScriptFile* file, unsigned int size) {
    const char* data = (const char*)file;
    data += sizeof(int);  // mUnk00
    int count = *(const int*)data;
    data += sizeof(int);
    data += sizeof(int);  // mUnk08
    const IdAddress* addresses = (const IdAddress*)data;
    mFileData[index] = file;
    mPageCount += count;
    mFileAddresses[index] = addresses;
    for (int i = 0; i < count; i++) {
        int id = mFileAddresses[index][i].mId + index * PAGE_ID_FILE;
        mAddresses[id] = mFileAddresses[index][i].mAddress;
    }
}

// 0x8039BF04
bool GameEventScript::ChangeFlag(int type, int index, int op, int valueType, int value) {
    if (GameTask::instance_ == 0) {
        return false;
    }
    int oldValue = GetFlag(type, index);
    int newValue = 0;
    switch (op) {
    case OPERATOR_SET:
        newValue = GetValue(valueType, value);
        break;
    case OPERATOR_ADD:
        newValue = GetFlag(type, index) + GetValue(valueType, value);
        break;
    case OPERATOR_SUBTRACT:
        newValue = GetFlag(type, index) - GetValue(valueType, value);
        break;
    case OPERATOR_MULTIPLY:
        newValue = GetFlag(type, index) * GetValue(valueType, value);
        break;
    case OPERATOR_DIVIDE:
        newValue = GetFlag(type, index) / GetValue(valueType, value);
        break;
    }
    bool result = SetFlag(type, index, newValue);
    if (mRecordLog != 0) {
        char text[0x100];
        sprintf(text, "%d,%s,%d,コマンド,Page%d,%s,%s%d %s %s%d,%s%d: %d -> %d,\0", mFrame, sTriggerNames[mTriggerType],
                mId, mPage + 1, sCommandNames[mCommand->mId], sFlagTypeNames[type], index,
                sOperatorNames[op], sValueTypeNames[valueType], value, sFlagTypeNames[type], index, oldValue, newValue);
        mLog.push_back(text);
    }
    return result;
}

// 0x8039C7F0
bool GameEventScript::TestFlag(int type, int index, int op, int valueType, int value) {
    if (GameTask::instance_ == 0) {
        return false;
    }
    bool result = false;
    switch (op) {
    case OPERATOR_EQUAL:
        result = GetFlag(type, index) == GetValue(valueType, value);
        break;
    case OPERATOR_NOT_EQUAL:
        result = GetFlag(type, index) != GetValue(valueType, value);
        break;
    case OPERATOR_LESS:
        result = GetFlag(type, index) < GetValue(valueType, value);
        break;
    case OPERATOR_LESS_EQUAL:
        result = GetFlag(type, index) <= GetValue(valueType, value);
        break;
    case OPERATOR_GREATER:
        result = GetFlag(type, index) > GetValue(valueType, value);
        break;
    case OPERATOR_GREATER_EQUAL:
        result = GetFlag(type, index) >= GetValue(valueType, value);
        break;
    }
    return result;
}

// 0x8039CC24
gs::EventScript* GameEventScript::FindPage(int id) {
    std::map<int, int>::iterator address = mAddresses.find(id);
    if (address != mAddresses.end()) {
        return (gs::EventScript*)((const char*)mFileData[id / PAGE_ID_FILE] + address->second);
    }
    return 0;
}

// 0x8039CCB4
const gs::Command* GameEventScript::GetNextCommand(const gs::Command* command) const {
    return (const gs::Command*)((const char*)command + sCommandSizes[command->mId]);
}

// 0x8039CCD0
bool GameEventScript::IsMessage(const gs::Command* command) {
    const gs::Command* end;
    if (command == 0 || command >= (end = GetEnd(mCurrentPage))) {
        return false;
    }
    if (command->IsSkipped() || command->mId == gs::Command::COMMAND_LABEL) {
        return IsMessage(GetNextCommand(command));
    }
    if (command->mId == gs::Command::COMMAND_MESSAGE || command->mId == gs::Command::COMMAND_CHOICE) {
        return true;
    }
    if (Config::instance_->mBranchGateAsMessage != 0 && command->mId == gs::Command::COMMAND_BRANCH_GATE) {
        return true;
    }
    return false;
}

// Always inlined in Execute. It stands here because its table (0x8078A80C) lies between the jump tables of
// GameEventScript::StartSpherePages and 0x8039CF8C. The name is descriptive.
bool GameEventScript::ContinueCommand() {
    static const ExecFunc waitFuncs[] = {
        0,
        &GameEventScript::WaitComWait,
        0,
        0,
        &GameEventScript::WaitComChangeMap,
        &GameEventScript::WaitComGameOver,
        0,
        &GameEventScript::WaitComMessage,
        &GameEventScript::WaitComChoice,
        0,
        0,
        0,
        0,
        0,
        0,
        &GameEventScript::WaitComBranchGate,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        &GameEventScript::WaitComStartStopEvent,
        0,
        &GameEventScript::WaitComSetMotion,
        &GameEventScript::WaitComGameClear,
        &GameEventScript::WaitComControlChara,
        0,
        &GameEventScript::WaitComShakeGround,
        &GameEventScript::WaitComSetBattleState,
        0,
        &GameEventScript::WaitComBirdView,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        &GameEventScript::WaitComCallTeam,
        0,
        0,
        0,
        0,
        0,
        &GameEventScript::WaitComSubtitle,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        &GameEventScript::WaitComShop,
        0,
        0,
        0,
        0,
        0,
        &GameEventScript::WaitComDoorAction,
        0,
        &GameEventScript::WaitComStartElevator,
        &GameEventScript::WaitComEndElevator,
        &GameEventScript::WaitComPrepareMapChange,
        &GameEventScript::WaitComTreasureAction,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        &GameEventScript::WaitComSelectChara,
        &GameEventScript::WaitComOpenSave,
        &GameEventScript::WaitComReturnToTown,
    };
    ExecResult result;
    (this->*waitFuncs[mCommand->mId])(result, mCommand);
    if (result.mWait != 0) {
        return false;
    }
    if (result.mNext != 0) {
        return RunPage(mCurrentPage, result.mNext);
    }
    return true;
}

// 0x8039CF8C
bool GameEventScript::RunPage(gs::EventScript* page, const gs::Command* command) {
    mCurrentPage = page;
    const gs::Command* end = GetEnd(page);
    unsigned int count = page->GetCommandCount();
    for (unsigned int i = 0; i < count; i++) {
        if (command == 0 || command >= end) {
            break;
        }
        ExecResult result;
        mCommand = command;
        if (command->IsSkipped()) {
            result.mNext = GetNextCommand(command);
            result.mWait = 0;
        } else {
            switch (command->mId) {
            case gs::Command::COMMAND_WAIT:
            case gs::Command::COMMAND_WARP:
            case gs::Command::COMMAND_CHANGE_MAP:
            case gs::Command::COMMAND_GAME_OVER:
            case gs::Command::COMMAND_MESSAGE:
            case gs::Command::COMMAND_CHOICE:
            case gs::Command::COMMAND_START_VIEW_CONTROL:
            case gs::Command::COMMAND_BRANCH_GATE:
            case gs::Command::COMMAND_MOVE_TO_POINT:
            case gs::Command::COMMAND_CHANGE_AI:
            case gs::Command::COMMAND_SET_BATTLE:
            case gs::Command::COMMAND_SET_CHARA_INFO:
            case gs::Command::COMMAND_MOVE_TEAM:
            case gs::Command::COMMAND_HIDE_TEAM:
            case gs::Command::COMMAND_JOIN_TEAM:
            case gs::Command::COMMAND_INIT_TEAM_ACTION:
            case gs::Command::COMMAND_SET_TEAM_INFO:
            case gs::Command::COMMAND_SET_MOTION:
            case gs::Command::COMMAND_GAME_CLEAR:
            case gs::Command::COMMAND_CONTROL_CHARA:
            case gs::Command::COMMAND_SHAKE_GROUND:
            case gs::Command::COMMAND_SET_BATTLE_STATE:
            case gs::Command::COMMAND_TERRAIN_INTERACTION:
            case gs::Command::COMMAND_BIRD_VIEW:
            case gs::Command::COMMAND_CALL_TEAM:
            case gs::Command::COMMAND_INVOKE_SKILL:
            case gs::Command::COMMAND_KNOCK_OUT:
            case gs::Command::COMMAND_CHANGE_PLAYER:
            case gs::Command::COMMAND_FOLLOW_TEAM:
            case gs::Command::COMMAND_SUBTITLE:
            case gs::Command::COMMAND_OPERATE_GIMMICK:
            case gs::Command::COMMAND_PAIR_ACTION:
            case gs::Command::COMMAND_SHOP:
            case gs::Command::COMMAND_REPLAY:
            case gs::Command::COMMAND_DOOR_ACTION:
            case gs::Command::COMMAND_RETURN_TO_TITLE:
            case gs::Command::COMMAND_START_ELEVATOR:
            case gs::Command::COMMAND_END_ELEVATOR:
            case gs::Command::COMMAND_PREPARE_MAP_CHANGE:
            case gs::Command::COMMAND_TREASURE_ACTION:
            case gs::Command::COMMAND_OPEN_MAP_LINK:
            case gs::Command::COMMAND_SET_PICK_INFO:
            case gs::Command::COMMAND_SELECT_CHARA:
            case gs::Command::COMMAND_OPEN_SAVE:
                EndStoppedEvent();
                break;
            }
            (this->*sExecFuncs[command->mId])(result, command);
        }
        if (result.mWait != 0) {
            return false;
        }
        command = result.mNext;
    }
    return true;
}

// 0x8039D178: command 0, 変数セット
void GameEventScript::ExecComSetVariable(ExecResult& result, const gs::Command* command) {
    const Com000* com = static_cast<const Com000*>(command);
    ChangeFlag(com->mType, com->mIndex, com->mOperator, com->mValueType, com->mValue);
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x8039D1E8: command 1, ウェイト
void GameEventScript::ExecComWait(ExecResult& result, const gs::Command* command) {
    const Com001* com = static_cast<const Com001*>(command);
    mWaitFrames = 0;
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    if (com->mType == Com001::WAIT_TIME && mIsAIChanged != 0) {
        player->SetControlMode(CharaTask::CONTROL_MODE_NONE);
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 1;
}

// 0x8039D274: command 1, wait
void GameEventScript::WaitComWait(ExecResult& result, const gs::Command* command) {
    const Com001* com = static_cast<const Com001*>(command);
    mWaitFrames++;
    result.mWait = 1;
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    if (com->mType == Com001::WAIT_TIME) {
        if (mWaitFrames >= com->mTime) {
            result.mWait = 0;
            if (mIsAIChanged != 0) {
                player->SetControlMode(CharaTask::CONTROL_MODE_PLAYER);
            }
        }
    } else if (com->mType == Com001::WAIT_POINT_MOVE) {
        if (mIsAIChanged != 0 && player->mPointMove.IsStopped() != 0) {
            result.mWait = 0;
        }
    } else if (com->mType == Com001::WAIT_TOWN_QUERY) {
        if (TownTask::instance_ != 0 && GameBgm::instance_ != 0 &&
            GameBgm::instance_->GetState() == GameBgm::STATE_LOADING) {
            GameBgm::instance_->SetPause(1, atn::SoundManager::PAUSE_EVENT, 15);
        }
        if (TownTask::instance_ == 0 || TownTask::instance_->IsChildTaskAllQueried()) {
            result.mWait = 0;
            if (TownTask::instance_ != 0 && GameBgm::instance_ != 0) {
                GameBgm::instance_->SetPause(0, atn::SoundManager::PAUSE_EVENT, 30);
            }
        } else {
            atn::Loader::sInstance->SetNowLoading(0);
        }
    }
    result.mNext = GetNextCommand(com);
}

// 0x8039D3E0: command 2, フェード
void GameEventScript::ExecComFade(ExecResult& result, const gs::Command* command) {
    const Com002* com = static_cast<const Com002*>(command);
    switch (com->mType) {
    case Com002::FADE_OUT:
        GameTask::instance_->StartFadeColor(com->mColor, com->mTime, 0, -9.0f);
        break;
    case Com002::FADE_OUT_DEPTH_1:
        GameTask::instance_->StartFadeColor(com->mColor, com->mTime, 0, -1.0f);
        break;
    case Com002::FADE_IN:
        GameTask::instance_->StartFadeIn(com->mTime, 0, -9.0f);
        break;
    case Com002::FADE_IN_DEPTH_1:
        GameTask::instance_->StartFadeIn(com->mTime, 0, -1.0f);
        break;
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x8039D4C4: command 3, ワープ
void GameEventScript::ExecComWarp(ExecResult& result, const gs::Command* command) {
    const Com003* com = static_cast<const Com003*>(command);
    const gs::WarpPoint* point = mScene->FindPoint(com->mPointId);
    if (com->mCharaType == CHARA_PLAYER) {
        Warp(PlayerManager::instance_->GetCharaTop(), point);
        GameTask::instance_->GetCamera().StartRollBack(1, 1, -1.0f);
    } else if (com->mCharaType == CHARA_NPC) {
        for (NpcTask* npc = NpcManager::instance_->GetCharaTop(); npc != 0; npc = npc->GetNext()) {
            if (com->mCharaId == npc->GetScriptId()) {
                Warp(npc, point);
                break;
            }
        }
    } else if (com->mCharaType == CHARA_ENEMY) {
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            if (com->mCharaId == enemy->GetScriptId()) {
                Warp(enemy, point);
                break;
            }
        }
    } else if (com->mCharaType == CHARA_FRIEND) {
        for (PlayerTask* player = FriendManager::instance_->GetFriendTop(); player != 0; player = player->GetNext()) {
            if (com->mCharaId == player->GetScriptId()) {
                Warp(player, point);
                break;
            }
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x8039D930: command 4, マップチェンジ
void GameEventScript::ExecComChangeMap(ExecResult& result, const gs::Command* command) {
    const Com004* com = static_cast<const Com004*>(command);
    GameTask::instance_->ChangeMap(com->mMapType, com->mMapId, com->mMapSubId, com->mPointId, com->mUnk18, 0, 18, 0);
    result.mNext = 0;
    result.mWait = 1;
}

// 0x8039D99C: command 4, wait
void GameEventScript::WaitComChangeMap(ExecResult& result, const gs::Command* command) {
    result.mNext = 0;
    result.mWait = 1;
}

// 0x8039D9B0: command 5, ゲームオーバー
void GameEventScript::ExecComGameOver(ExecResult& result, const gs::Command* command) {
    GameTask::instance_->RequestGameOver();
    PlayerManager::instance_->GetCharaTop()->SetControlMode(CharaTask::CONTROL_MODE_NONE);
    result.mNext = 0;
    result.mWait = 1;
}

// 0x8039DA00: command 5, wait
void GameEventScript::WaitComGameOver(ExecResult& result, const gs::Command* command) {
    result.mNext = 0;
    result.mWait = 0;
}

// 0x8039DA10: command 6, コメント
void GameEventScript::ExecComComment(ExecResult& result, const gs::Command* command) {
    result.mNext = GetNextCommand(command);
    result.mWait = 0;
}

// 0x8039DA38: command 7, メッセージ
void GameEventScript::ExecComMessage(ExecResult& result, const gs::Command* command) {
    const Com007* com = static_cast<const Com007*>(command);
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    const GameMessage* message = mScene->GetMessage(com->mMessageId);
    GameMessageWindow* window = GameUI::instance_->GetMessageWindow();
    if (message != 0) {
        if (window->IsOpen()) {
            window->OpenNext(*message, 0);
        } else {
            window->Open(*message, 0);
        }
        mWaitFrames = 0;
        if ((com->mFlags & Com007::FLAG_NO_LOCK) != Com007::FLAG_NO_LOCK) {
            mMessageShown = 1;
            player->SetControlMode(CharaTask::CONTROL_MODE_LOCK);
            result.mWait = 1;
        } else {
            result.mWait = 1;
        }
    } else {
        result.mWait = 0;
    }
    result.mNext = GetNextCommand(com);
}

// 0x8039DB2C: command 7, wait
void GameEventScript::WaitComMessage(ExecResult& result, const gs::Command* command) {
    const Com007* com = static_cast<const Com007*>(command);
    GameMessageWindow* window = GameUI::instance_->mMessageWindow;
    if (mMessageShown != 0) {
        result.mNext = GetNextCommand(com);
        result.mWait = 1;
        mWaitFrames++;
        if (window->IsDecided() || (mWaitFrames >= com->mTime && com->mTime > 0)) {
            PlayEventSe(2, 1.0f);
            mWaitFrames = com->mTime;
            mMessageShown = 0;
            CloseMessage(result.mNext);
        }
    } else {
        if (mWaitFrames >= com->mTime) {
            result.mNext = GetNextCommand(com);
            result.mWait = !(window->IsOpen() || window->IsClosed());
            return;
        }
        result.mNext = GetNextCommand(com);
        result.mWait = 1;
        mWaitFrames++;
        if (mWaitFrames >= com->mTime) {
            CloseMessage(result.mNext);
        }
    }
}

// 0x8039E280: command 8, 選択肢
void GameEventScript::ExecComChoice(ExecResult& result, const gs::Command* command) {
    const Com008* com = static_cast<const Com008*>(command);
    GameMessageWindow* window = GameUI::instance_->GetMessageWindow();
    const GameMessage* message = mScene->GetMessage(com->mMessageId);
    CharaTask* player = PlayerManager::instance_->GetCharaTop();
    if (message != 0) {
        window->OpenChoice(message);
        player->SetControlMode(CharaTask::CONTROL_MODE_LOCK);
        mWaitFrames = 0;
        mMessageShown = 1;
        result.mWait = 1;
    } else {
        result.mWait = 0;
    }
    result.mNext = GetNextCommand(com);
}

// 0x8039E328: command 8, wait
void GameEventScript::WaitComChoice(ExecResult& result, const gs::Command* command) {
    const Com008* com = static_cast<const Com008*>(command);
    GameMessageWindow* window = GameUI::instance_->GetMessageWindow();
    if (mMessageShown != 0) {
        int answer = -1;
        result.mNext = GetNextCommand(com);
        result.mWait = 1;
        mWaitFrames++;
        if (window->GetChoice()->IsAnswered()) {
            answer = window->GetChoice()->GetAnswer();
            PlayEventSe(0, 1.0f);
        }
        if (mWaitFrames >= com->mTime && com->mTime > 0) {
            answer = window->GetChoice()->mChoiceNum - 1;
        }
        if (answer >= 0) {
            if (com->mJumpTypes[answer] == JUMP_NEXT) {
                mAnswerCommand = GetNextCommand(com);
            } else if (com->mJumpTypes[answer] == JUMP_END) {
                mAnswerCommand = 0;
            } else {
                mAnswerCommand = FindLabel(mCurrentPage, com->mLabels[answer]);
            }
            mMessageShown = 0;
            window->CloseChoice();
            CloseMessage(mAnswerCommand);
        }
    } else {
        result.mNext = mAnswerCommand;
        result.mWait = !(window->IsOpen() || window->IsClosed());
    }
}

// 0x8039E80C: command 9, ラベル
void GameEventScript::ExecComLabel(ExecResult& result, const gs::Command* command) {
    result.mNext = GetNextCommand(command);
    result.mWait = 0;
}

// 0x8039E834: command 10, ラベルジャンプ
void GameEventScript::ExecComJumpToLabel(ExecResult& result, const gs::Command* command) {
    const Com010* com = static_cast<const Com010*>(command);
    result.mNext = FindLabel(mCurrentPage, com->mLabel);
    result.mWait = 0;
}

// 0x8039E8A8: command 11, 条件分岐
void GameEventScript::ExecComBranch(ExecResult& result, const gs::Command* command) {
    const Com011* com = static_cast<const Com011*>(command);
    int jumpType;
    int label;
    if (TestFlag(com->mType, com->mIndex, com->mOperator, com->mValueType, com->mValue)) {
        jumpType = com->mTrueType;
        label = com->mTrueLabel;
    } else {
        jumpType = com->mFalseType;
        label = com->mFalseLabel;
    }
    if (jumpType == JUMP_NEXT) {
        result.mNext = GetNextCommand(com);
    } else if (jumpType == JUMP_END) {
        result.mNext = 0;
    } else {
        result.mNext = FindLabel(mCurrentPage, label);
    }
    result.mWait = 0;
}

// 0x8039E9C4: command 12, スクリプト終了
void GameEventScript::ExecComEndScript(ExecResult& result, const gs::Command* command) {
    result.mNext = 0;
    result.mWait = 0;
}

// 0x8039E9D4: command 13, 視点操作開始
void GameEventScript::ExecComStartViewControl(ExecResult& result, const gs::Command* command) {
    PlayerManager::instance_->GetCharaTop()->mForceCrouch = 1;
    PlayerManager::instance_->GetCharaTop()->SetCrouch(1);
    result.mNext = GetNextCommand(command);
    result.mWait = 0;
}

// 0x8039EA50: command 14, 視点操作終了
void GameEventScript::ExecComEndViewControl(ExecResult& result, const gs::Command* command) {
    PlayerManager::instance_->GetCharaTop()->mForceCrouch = 0;
    PlayerManager::instance_->GetCharaTop()->SetCrouch(0);
    result.mNext = GetNextCommand(command);
    result.mWait = 0;
}

// 0x8039EACC: command 15, 分岐ゲート
void GameEventScript::ExecComBranchGate(ExecResult& result, const gs::Command* command) {
    const Com015* com = static_cast<const Com015*>(command);
    GameUI::instance_->GetMessageWindow()->OpenChoice(com->mMessageId);
    PlayEventSe(1, 1.0f);
    if (Config::instance_->mBranchGateAsMessage == 0 || !GameUI::instance_->GetMessageWindow()->IsOpen()) {
        PlayerManager::instance_->GetCharaTop()->SetControlMode(CharaTask::CONTROL_MODE_LOCK);
    }
    mComStep = 0;
    mComFrame = 20;
    result.mNext = GetNextCommand(com);
    result.mWait = 1;
}

// 0x8039EBB8: command 15, wait
void GameEventScript::WaitComBranchGate(ExecResult& result, const gs::Command* command) {
    const Com015* com = static_cast<const Com015*>(command);
    GameMessageWindow* window = GameUI::instance_->GetMessageWindow();
    bool end = false;
    if (mComStep == 0) {
        mComFrame--;
        if (mComFrame <= 0 && window->GetChoice()->IsAnswered()) {
            if (window->GetChoice()->GetAnswer() == 0) {
                mComStep = 1;
                mComWork0 = com->mJumpType0;
                mComWork1 = com->mLabel0;
                window->CloseChoice();
            } else {
                mComStep = 1;
                mComWork0 = com->mJumpType1;
                mComWork1 = com->mLabel1;
                window->CloseChoice();
            }
            PlayEventSe(0, 1.0f);
        }
    } else if (window->GetChoice()->mState == GameChoiceWindow::STATE_CLOSED) {
        end = true;
    }
    if (end) {
        if (mComWork0 == JUMP_NEXT) {
            result.mNext = GetNextCommand(com);
        } else if (mComWork0 == JUMP_END) {
            result.mNext = 0;
        } else {
            result.mNext = FindLabel(mCurrentPage, mComWork1);
        }
        if (Config::instance_->mBranchGateAsMessage != 0) {
            CloseMessage(result.mNext);
        } else {
            PlayerManager::instance_->GetCharaTop()->SetControlMode(CharaTask::CONTROL_MODE_PLAYER);
        }
        result.mWait = 0;
        return;
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 1;
}

// 0x8039F08C: command 16, ポイント移動
void GameEventScript::ExecComMoveToPoint(ExecResult& result, const gs::Command* command) {
    const Com016* com = static_cast<const Com016*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    if (chara != 0 && !chara->IsFreezeTask() && (!chara->IsEnemy() || !chara->IsDead())) {
        switch (com->mType) {
        case Com016::POINT_MOVE:
            chara->MoveToMovePoint(com->mPointId, 0);
            break;
        case Com016::POINT_HIDE:
            chara->MoveToHidePoint(com->mPointId, 0);
            break;
        case Com016::POINT_WARP:
            chara->MoveToWarpPoint(com->mPointId, 0);
            break;
        }
        if (com->mJumpAtEnd != 0) {
            RemovePointMove(chara);
            PointMoveInfo info = {chara, mCurrentPage, FindLabel(mCurrentPage, com->mLabel), mTriggerType, mId};
            mPointMoves.push_back(info);
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x8039F600: command 17, AI変更
void GameEventScript::ExecComChangeAI(ExecResult& result, const gs::Command* command) {
    const Com017* com = static_cast<const Com017*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    if (chara != 0) {
        if (chara->IsPlayer()) {
            mIsAIChanged = 1;
        }
        RemovePointMove(chara);
        chara->SetAITable(chara->mAiType, com->mAiNo);
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x8039F7D8: command 18, チャプター変更
void GameEventScript::ExecComChangeChapter(ExecResult& result, const gs::Command* command) {
    const Com018* com = static_cast<const Com018*>(command);
    GameTask::instance_->SetChapterNo(com->mChapterNo);
    mFlagChanged = 1;
    GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_MAP_LINK_STATE, 0, 0);
    GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_STORY_LOG, 0, 0);
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x8039F878: command 19, キャラ情報取得
void GameEventScript::ExecComGetCharaInfo(ExecResult& result, const gs::Command* command) {
    const Com019* com = static_cast<const Com019*>(command);
    GetCharaInfo(GetChara(com->mCharaType, com->mCharaId), com);
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x8039F9A4
void GameEventScript::GetCharaInfo(CharaTask* chara, const gs::Command* command) {
    const Com019* com = static_cast<const Com019*>(command);
    if (chara == 0) {
        return;
    }
    int value = 0;
    switch (com->mInfo) {
    case CHARA_INFO_HP_RATE:
        value = (int)chara->GetStatus()->mHP * 100 / chara->GetStatus()->GetMaxHP();
        if (value == 0 && chara->GetStatus()->mHP > 0.0f) {
            value = 1;
        }
        break;
    case CHARA_INFO_MOVE_SPEED:
        value = chara->GetMoveSpeed() * 100.0f;
        break;
    case CHARA_INFO_NO_GRAVITY:
        value = chara->GetStatus()->mBaseParam.mFlags & CharaParamBase::FLAG_NO_GRAVITY;
        break;
    case CHARA_INFO_BATTLE_MODE:
        value = chara->GetAIData()->mBattleMode;
        break;
    case CHARA_INFO_AREA_ID:
        value = chara->GetAIData()->mAreaID;
        break;
    case CHARA_INFO_ACTION_FLAG:
        value = chara->GetAIData()->mActionFlag & CharaAIData::ACTION_FLAG_NO_TARGET;
        break;
    case CHARA_INFO_HAS_ARMS:
        value = chara->mArmsNo >= 0;
        break;
    case CHARA_INFO_PICK_STATE:
        if (chara->GetAIData()->mPick.mState == PickData::STATE_NONE ||
            chara->GetAIData()->mPick.mState == PickData::STATE_WATCH) {
            value = 0;
        } else if (chara->GetAIData()->mPick.mState == PickData::STATE_FOUND) {
            value = 2;
        } else {
            value = 1;
        }
        break;
    case CHARA_INFO_PLAYER_DISTANCE: {
        PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
        if (player != 0) {
            value = (chara->GetPosition() - player->GetPosition()).GetLength();
        }
        break;
    }
    case CHARA_INFO_UNTARGETABLE:
        value = chara->IsUntargetable();
        break;
    case CHARA_INFO_LIFE:
        value = chara->GetStatus()->mLife;
        break;
    case CHARA_INFO_LEVEL:
        value = chara->GetStatus()->mNakedParam.mLv;
        break;
    case CHARA_INFO_LEVEL_OFFSET:
        value = chara->GetStatus()->mLevelOffset;
        break;
    case CHARA_INFO_PICK_SHOWN_STATE:
        if (chara->GetAIData()->mPick.mShownState == PickData::STATE_NONE ||
            chara->GetAIData()->mPick.mShownState == PickData::STATE_WATCH) {
            value = 0;
        } else if (chara->GetAIData()->mPick.mShownState == PickData::STATE_FOUND) {
            value = 2;
        } else {
            value = 1;
        }
        break;
    case CHARA_INFO_TEAM:
        value = chara->mTeam;
        break;
    case CHARA_INFO_JOB:
        value = chara->GetParam()->mJob;
        break;
    case CHARA_INFO_PICK_FLAG:
        if (chara->GetAIData()->mPick.mState == PickData::STATE_NONE) {
            value = -1;
        } else if (chara->GetAIData()->mPick.mState == PickData::STATE_FOUND) {
            value = ((chara->GetAIData()->mPick.mFlags & PickData::FLAG_FOUND_SAFE) != 0) + 1;
        } else {
            value = 0;
        }
        break;
    case CHARA_INFO_PATH_ENABLED:
        value = chara->mPathEnabled;
        break;
    case CHARA_INFO_ATTRACT_HATE:
        value = chara->GetAttractHate();
        break;
    }
    ChangeFlag(com->mFlagType, com->mFlagIndex, OPERATOR_SET, VALUE_NUMBER, value);
}

// 0x8039FBFC
void GameEventScript::SetCharaInfo(CharaTask* chara, const gs::Command* command) {
    const Com025* com = static_cast<const Com025*>(command);
    if (chara == 0) {
        return;
    }
    int value = GetValue(com->mValueType, com->mValue);
    switch (com->mInfo) {
    case CHARA_INFO_HP_RATE:
        chara->GetStatus()->mHP = value * chara->GetStatus()->GetMaxHP() / 100.0f;
        chara->GetStatus()->ClampHpMp();
        if (value <= 0.0f && BattleTask::instance_ != 0) {
            BattleTask::instance_->ExecDeadDamage(0, chara, atn::Vector3(0.0f, 1.0f, 0.0f));
        }
        if (value > 99.0f && GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0 &&
            GameTask::instance_->GetCurrentMap()->GetMapType() == MapTask::MAP_TYPE_DUNGEON &&
            GameTask::instance_->GetCurrentMap()->GetMapId() == db::DUNGEON_TRIALS_TASHA &&
            GameTask::instance_->GetCurrentMap()->GetMapSubId() == 1) {
            chara->GetStatus()->ResetHpMp();
        }
        break;
    case CHARA_INFO_MOVE_SPEED:
        chara->SetMoveSpeed(value / 100.0f);
        break;
    case CHARA_INFO_NO_GRAVITY:
        if (value != 0) {
            chara->GetStatus()->mBaseParam.SetParamFlag(CharaParamBase::FLAG_NO_GRAVITY);
        } else {
            chara->GetStatus()->mBaseParam.ClearFlag(CharaParamBase::FLAG_NO_GRAVITY);
        }
        break;
    case CHARA_INFO_BATTLE_MODE:
        chara->GetAIData()->mBattleMode = value;
        break;
    case CHARA_INFO_AREA_ID:
        chara->GetAIData()->mAreaID = value;
        break;
    case CHARA_INFO_ACTION_FLAG:
        if (value != 0) {
            chara->GetAIData()->mActionFlag |= CharaAIData::ACTION_FLAG_NO_TARGET;
        } else {
            chara->GetAIData()->mActionFlag &= ~CharaAIData::ACTION_FLAG_NO_TARGET;
        }
        break;
    case CHARA_INFO_HAS_ARMS:
        if (value != 0 && chara->GetArmsList().size() != 0) {
            chara->ChangeArms(0, 0, 0);
        } else {
            chara->RemoveArms(0);
        }
        break;
    case CHARA_INFO_PICK_STATE:
        if (chara->IsEnemy()) {
            chara->GetAIData()->mPick.SetState(static_cast<BattleCharaTask*>(chara), value);
        }
        break;
    case CHARA_INFO_UNTARGETABLE:
        if (value != 0) {
            chara->SetFlag(CharaTask::CHARA_FLAG_UNTARGETABLE);
        } else {
            chara->ClearFlag(CharaTask::CHARA_FLAG_UNTARGETABLE);
        }
        break;
    case CHARA_INFO_LIFE:
        chara->GetStatus()->mLife = value;
        if (value < 5) {
            chara->GetStatus()->SetLevelGuardCount(0);
        }
        break;
    case CHARA_INFO_LEVEL:
        chara->GetStatus()->mGrowth.mLv += value - chara->GetStatus()->mNakedParam.mLv;
        chara->GetStatus()->CalcNakedParam();
        chara->GetStatus()->CalcBaseParam();
        chara->GetStatus()->ResetHpMp();
        break;
    case CHARA_INFO_LEVEL_OFFSET:
        chara->GetStatus()->SetLevelOffset(value);
        chara->GetStatus()->ResetHpMp();
        break;
    case CHARA_INFO_PICK_SHOWN_STATE:
        if (chara->IsEnemy()) {
            if (value == 1) {
                chara->GetAIData()->mPick.mShownState = PickData::STATE_NOTICE;
                if (!chara->IsFreezeTask()) {
                    atn::SE::Play(sSeNames[6], 1.0f, 0, -1);
                }
            } else if (value == 2) {
                chara->GetAIData()->mPick.mShownState = PickData::STATE_FOUND;
                if (!chara->IsFreezeTask()) {
                    atn::SE::Play(sSeNames[7], 1.0f, 0, -1);
                }
            } else {
                chara->GetAIData()->mPick.mShownState = PickData::STATE_NONE;
            }
        }
        break;
    case CHARA_INFO_TEAM:
        chara->mPrevTeam = chara->mTeam;
        chara->mTeam = value;
        break;
    case CHARA_INFO_PATH_ENABLED:
        chara->mPathEnabled = value != 0;
        break;
    }
}

// 0x803A0040: command 20, バトル設定
void GameEventScript::ExecComSetBattle(ExecResult& result, const gs::Command* command) {
    const Com020* com = static_cast<const Com020*>(command);
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    SetArmsVisible(player, com->mEnable);
    {
        int enable = com->mEnable;
        float range = com->mLength;
        float length = range * range;
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            if ((enemy->mPosition - player->mPosition).GetSquareLength() < length) {
                SetArmsVisible(enemy, enable);
            }
        }
    }
    {
        int enable = com->mEnable;
        float length = com->mLength;
        for (PlayerTask* task = FriendManager::instance_->GetFriendTop(); task != 0; task = task->GetNext()) {
            if ((task->mPosition - player->mPosition).GetSquareLength() < length * length) {
                SetArmsVisible(task, enable);
            }
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A02C8: command 21, ギミック制御
void GameEventScript::ExecComControlGimmick(ExecResult& result, const gs::Command* command) {
    const Com021* com = static_cast<const Com021*>(command);
    GimmickCommon* gimmick = GimmickManager::instance_->FindGimmick(com->mGimmickId, com->mNo);
    if (gimmick != 0) {
        if ((com->mFlags & Com021::FLAG_FORCE) != Com021::FLAG_FORCE) {
            gmk::ScriptParam param(com->mState);
            gimmick->ScriptTrigger(&param);
        } else {
            gimmick->SetGimmickState(com->mState);
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A03A0: command 22, バトルエリア設定
void GameEventScript::ExecComSetBattleArea(ExecResult& result, const gs::Command* command) {
    result.mNext = GetNextCommand(command);
    result.mWait = 0;
}

// 0x803A03C8: command 23, ギミック情報取得
void GameEventScript::ExecComGetGimmickInfo(ExecResult& result, const gs::Command* command) {
    const Com023* com = static_cast<const Com023*>(command);
    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0; gimmick = gimmick->GetNext()) {
        if (com->mGimmickId == gimmick->GetId() && com->mNo == gimmick->GetNo()) {
            int value = 0;
            switch (com->mInfo) {
            case 0:
                value = gimmick->GetState();
                break;
            case 1:
            case 2:
            case 3:
                value = gimmick->GetInfo(com->mInfo - 1);
                break;
            }
            ChangeFlag(com->mFlagType, com->mFlagIndex, OPERATOR_SET, VALUE_NUMBER, value);
            break;
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A04C0: command 24, ポイント再配置
void GameEventScript::ExecComReplacePoint(ExecResult& result, const gs::Command* command) {
    mScene->CheckPointConditions();
    result.mNext = GetNextCommand(command);
    result.mWait = 0;
}

// 0x803A0520: command 25, キャラ情報設定
void GameEventScript::ExecComSetCharaInfo(ExecResult& result, const gs::Command* command) {
    const Com025* com = static_cast<const Com025*>(command);
    SetCharaInfo(GetChara(com->mCharaType, com->mCharaId), com);
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A064C: command 26, ギミック狙う
void GameEventScript::ExecComAimGimmick(ExecResult& result, const gs::Command* command) {
    const Com026* com = static_cast<const Com026*>(command);
    CharaTask* chara = 0;
    if (com->mCharaType != CHARA_FRIEND || com->mCharaId > 0) {
        chara = GetChara(com->mCharaType, com->mCharaId);
    } else if (PlayerManager::instance_ != 0) {
        CharaTask* yuris = 0;
        CharaTask* jackal = 0;
        CharaTask* kanan = 0;
        CharaTask* mage = 0;
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            if (!player->IsPlayer() && !player->IsFreezeTask() && !player->IsUntargetable()) {
                switch (db::GetPlayerTypeFromCharaId(player->GetCharaId())) {
                case db::PLAYER_TYPE_YURIS:
                    yuris = player;
                    break;
                case db::PLAYER_TYPE_JACKAL:
                    jackal = player;
                    break;
                case db::PLAYER_TYPE_KANAN:
                case db::PLAYER_TYPE_AL:
                case db::PLAYER_TYPE_KANAN_TORN_DRESS:
                    kanan = player;
                    break;
                default:
                    if (player->GetParam()->mJob == CharaParam::JOB_MAGIC) {
                        mage = player;
                    }
                    break;
                }
            }
        }
        if (yuris != 0) {
            chara = yuris;
        } else if (jackal != 0) {
            chara = jackal;
        } else if (kanan != 0) {
            chara = kanan;
        } else {
            chara = mage;
        }
    }
    if (chara != 0) {
        AIManager::instance_->SetAimGimmick(chara, com->mGimmickId, com->mNo);
    } else if (atn::ErrorMessage::instance_ != 0) {
        char text[0x100];
        sprintf(text, "ScriptError: ExecComAimGimmick chara not found [gm%03d_%03d_%04d]\0", com->mGimmickId / 1000,
                com->mGimmickId % 1000, com->mNo);
        atn::ErrorMessage::instance_->AddError(text);
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A08D4: command 27, キャラクター狙う
void GameEventScript::ExecComAimChara(ExecResult& result, const gs::Command* command) {
    const Com027* com = static_cast<const Com027*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    CharaTask* target = GetChara(com->mTargetType, com->mTargetId);
    AIManager::instance_->AddMaxHate(chara, target);
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A0AB8: command 28, チーム移動
void GameEventScript::ExecComMoveTeam(ExecResult& result, const gs::Command* command) {
    TeamAIManager::instance_->AddMoveCommand(command);
    result.mNext = GetNextCommand(command);
    result.mWait = 0;
}

// 0x803A0B1C: command 29, チーム隠れる
void GameEventScript::ExecComHideTeam(ExecResult& result, const gs::Command* command) {
    TeamAIManager::instance_->AddHideCommand(command);
    result.mNext = GetNextCommand(command);
    result.mWait = 0;
}

// 0x803A0B80: command 30, チーム合流
void GameEventScript::ExecComJoinTeam(ExecResult& result, const gs::Command* command) {
    TeamAIManager::instance_->JoinTeam(command);
    result.mNext = GetNextCommand(command);
    result.mWait = 0;
}

// 0x803A0BE4: command 31, チーム行動初期化
void GameEventScript::ExecComInitTeamAction(ExecResult& result, const gs::Command* command) {
    TeamAIManager::instance_->ResetTeam(command);
    result.mNext = GetNextCommand(command);
    result.mWait = 0;
}

// 0x803A0C48: command 32, チーム完了処理
void GameEventScript::ExecComCompleteTeam(ExecResult& result, const gs::Command* command) {
    TeamAIManager::instance_->AddFlagCommand(command);
    result.mNext = GetNextCommand(command);
    result.mWait = 0;
}

// 0x803A0CAC: command 33, チームギミック狙う
void GameEventScript::ExecComAimGimmickTeam(ExecResult& result, const gs::Command* command) {
    TeamAIManager::instance_->AddAimGimmickCommand(command);
    result.mNext = GetNextCommand(command);
    result.mWait = 0;
}

// 0x803A0D10: command 34, チームキャラ狙う
void GameEventScript::ExecComAimCharaTeam(ExecResult& result, const gs::Command* command) {
    TeamAIManager::instance_->AddAimCharaCommand(command);
    result.mNext = GetNextCommand(command);
    result.mWait = 0;
}

// 0x803A0D74: command 35, チーム情報取得
void GameEventScript::ExecComGetTeamInfo(ExecResult& result, const gs::Command* command) {
    const Com035* com = static_cast<const Com035*>(command);
    if (com->mTeamId == 0) {
        PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
        if (player != 0) {
            switch (com->mInfo) {
            case TeamAI::INFO_BATTLE_MODE:
                ChangeFlag(com->mFlagType, com->mFlagIndex, OPERATOR_SET, VALUE_NUMBER,
                           player->GetAIData()->mBattleMode);
                break;
            case TeamAI::INFO_AREA_ID:
                ChangeFlag(com->mFlagType, com->mFlagIndex, OPERATOR_SET, VALUE_NUMBER, player->GetAIData()->mAreaID);
                break;
            }
        }
    } else {
        TeamAI* team = TeamAIManager::instance_->FindTeam(com->mSide, com->mTeamId);
        if (team != 0) {
            int value;
            switch (com->mInfo) {
            case TeamAI::INFO_HP_RATE:
                value = team->GetHpRate();
                if (value == 0 && team->GetHpRate() > 0.0f) {
                    value = 1;
                }
                break;
            case TeamAI::INFO_MEMBER_RATE:
                value = team->GetMemberRate();
                break;
            case TeamAI::INFO_LEADER_HP_RATE:
                value = team->GetLeaderHpRate();
                break;
            case TeamAI::INFO_AI_TYPE:
                value = team->mAIType;
                break;
            case TeamAI::INFO_BATTLE_MODE:
                value = team->mBattleMode;
                break;
            case TeamAI::INFO_AREA_ID:
                value = team->mAreaID;
                break;
            case TeamAI::INFO_BASE_AREA_ID:
                value = team->mBaseAreaID;
                break;
            default:
                return;
            }
            ChangeFlag(com->mFlagType, com->mFlagIndex, OPERATOR_SET, VALUE_NUMBER, value);
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A0F4C: command 36, チーム情報設定
void GameEventScript::ExecComSetTeamInfo(ExecResult& result, const gs::Command* command) {
    const Com036* com = static_cast<const Com036*>(command);
    if (com->mTeamId == 0) {
        PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
        if (player != 0) {
            switch (com->mInfo) {
            case TeamAI::INFO_BATTLE_MODE:
                player->GetAIData()->mBattleMode = GetValue(com->mValueType, com->mValue);
                break;
            case TeamAI::INFO_AREA_ID:
                player->GetAIData()->mAreaID = GetValue(com->mValueType, com->mValue);
                break;
            }
        }
    } else {
        TeamAI* team = TeamAIManager::instance_->FindTeam(com->mSide, com->mTeamId);
        if (team != 0) {
            int value = GetValue(com->mValueType, com->mValue);
            switch (com->mInfo) {
            case TeamAI::INFO_HP_RATE:
                team->SetHpRate(value);
                break;
            case TeamAI::INFO_AI_TYPE:
                team->SetAIType(value);
                break;
            case TeamAI::INFO_BATTLE_MODE:
                team->SetBattleMode(value);
                break;
            case TeamAI::INFO_AREA_ID:
                team->SetAreaID(value);
                break;
            case TeamAI::INFO_BASE_AREA_ID:
                team->SetBaseAreaID(value);
                break;
            default:
                return;
            }
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// Inlined in StartEventAtPoint; the name is descriptive.
static inline void StartBlend(Event::Camera* camera, const atn::Camera& from, float time) {
    camera->mGameCamera = from;
    camera->mGameBlendFrames = time;
    camera->mGameBlendTime = 0.0f;
}

// 0x803A11D8, name descriptive
bool StartEventAtPoint(int id, int notifyFlag, int pointId, const db::Event::Table::Entry* info) {
    bool started = false;
    GameScene* scene = GameTask::Order() != 0 ? GameTask::Order()->GetCurrentScene() : 0;
    if (Event::Manager::s_Instance->IsMain(id)) {
        if (Event::Manager::s_Instance->GetCurrentSequence() != 0) {
            Event::Manager::s_Instance->Stop(Event::Manager::s_Instance->GetCurrentSequence()->GetId(), 0);
        }
        if (ChaseManager::sInstance != 0) {
            ChaseManager::sInstance->Pause();
        }
        GameTask::Order()->StartEvent();
        if (id == db::EVENT_JOIN_TALK) {
            atn::RenderConfig::instance_->mEnableCoverage = 0;
        }
        if (id == db::EVENT_STAFF_ROLL) {
            atn::RenderManager::instance_->GetLayer(atn::RenderManager::LAYER_REFLECT)->SetEnabled(0);
        }
        if (id == db::EVENT_FIND_PICKPOCKET) {
            EnemyTask* enemy = EnemyManager::instance_->FindByScriptId(400004);
            if (enemy != 0) {
                PlayerTask* player = PlayerManager::instance_->GetCharaTop();
                atn::Vector3 direction = enemy->GetPosition() - player->GetPosition();
                if (direction.GetSquareLength() > 0.01f) {
                    atn::DirectionToRotation(direction);
                    direction.x = 0.0f;
                    float side = rand() % 2 == 0 ? 1.0f : -1.0f;
                    direction.y = atn::NormalizeAngle((float)M_PI / 5.0f * side + direction.y);
                    PlayerManager::instance_->GetCharaTop()->SetRotation(direction);
                }
            }
        }
        started = true;
    }
    atn::Vector3 position;
    float rotationY = 0.0f;
    position = atn::constant::VEC3_ZERO;
    const gs::WarpPoint* point = scene != 0 ? scene->FindPoint(pointId) : 0;
    if (point != 0) {
        position = point->mPosition;
        rotationY = point->mRotationY;
    }
    if (started && GameVoice::instance_ != 0) {
        GameVoice::instance_->StopAll(15, 1);
        if ((Event::Manager::s_Instance->IsMain(id) || Event::Manager::s_Instance->IsInGame(id)) &&
            !Event::Manager::s_Instance->IsCEvent(id)) {
            GameVoice::instance_->mVoiceNum = 2;
        } else {
            GameVoice::instance_->mVoiceNum = 1;
        }
    }
    Event::Manager::s_Instance->Play(id, position, rotationY, notifyFlag);
    Event::Manager::s_Instance->SetAutoLightFix(info->mAutoLightFixType, info->mAutoLightFixRatio);
    Event::Manager::s_Instance->SetAutoLightFixIntensity(info->mKeyIntensity, info->mAmbientIntensity);
    if (info->mStartType == db::Event::Table::Entry::FADE_CAMERA) {
        StartBlend(&Event::Manager::s_Instance->mCameras[Event::Manager::s_Instance->mActiveCamera],
                   GameTask::Order()->GetCamera().mCamera, 30.0f);
    }
    if (GameTask::Order()->mFadeState == GameTask::FADE_COLOR) {
        float depth = -9.0f;
        GameTask::Order()->StartFadeIn(20, id == db::EVENT_MOVIE_6 ? 15 : 3, depth);
    }
    return started;
}

// 0x803A19B4, name descriptive
bool StopEventById(int id, int unlockPlayer, int keepActors) {
    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    if (unlockPlayer != 0 && player != 0) {
        player->ClearFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
    }
    player->EndAttractHate(0);
    Event::Manager::s_Instance->Stop(id, keepActors);
    if (Event::Manager::s_Instance->IsMain(id)) {
        GameTask::instance_->EndEvent();
        if (GameVoice::instance_ != 0) {
            GameVoice::instance_->StopAll(15, 0);
            if (GameTask::instance_->GetCurrentMap() != 0 &&
                GameTask::instance_->GetCurrentMap()->GetMapType() == MapTask::MAP_TYPE_TOWN) {
                GameVoice::instance_->mVoiceNum = 2;
            } else {
                GameVoice::instance_->mVoiceNum = 1;
            }
        }
        if (id == db::EVENT_JOIN_TALK) {
            atn::RenderConfig::instance_->mEnableCoverage = 1;
        }
        if (id == db::EVENT_STAFF_ROLL) {
            atn::RenderManager::instance_->GetLayer(atn::RenderManager::LAYER_REFLECT)->SetEnabled(1);
        }
        if (id == db::EVENT_MEET_TASHA) {
            for (PlayerTask* task = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
                 task != 0; task = task->GetNext()) {
                task->ClearAttackers();
            }
        }
    }
    if (ChaseManager::sInstance != 0) {
        ChaseManager::sInstance->Restart();
    }
    return true;
}

// 0x803A1B20: command 37, イベント起動/停止
void GameEventScript::ExecComStartStopEvent(ExecResult& result, const gs::Command* command) {
    const Com037* com = static_cast<const Com037*>(command);
    mWaitFrames = 0;
    bool wait = false;
    const db::Event::Table::Entry* info = db::Event::Table::Instance()->GetEntryById(com->mEventId);
    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    if (info != 0 &&
        (info->mStartType == db::Event::Table::Entry::FADE_CAPTURE ||
         info->mStartType == db::Event::Table::Entry::FADE_TV)) {
        if ((com->mFlags & Com037::FLAG_PREPARE) != Com037::FLAG_PREPARE &&
            (com->mFlags & Com037::FLAG_STOP) != Com037::FLAG_STOP &&
            Event::Manager::s_Instance->IsMain(com->mEventId)) {
            mWaitFrames = -1;
            GameTask::instance_->mFadeCaptureLayer = atn::RenderManager::LAYER_2D_OBJECT;
            GameTask::instance_->DelayFade();
            wait = true;
            if ((info->mFlags & db::Event::Table::Entry::FLAG_PLAYER_STOP) ==
                db::Event::Table::Entry::FLAG_PLAYER_STOP && player != 0) {
                mComWork1 = player->GetControlLock();
                player->SetFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
            }
        }
    }
    if (mWaitFrames != -1) {
        if ((com->mFlags & Com037::FLAG_PREPARE) == Com037::FLAG_PREPARE) {
            Event::Manager::s_Instance->Prepare(com->mEventId, 1);
        } else if ((com->mFlags & Com037::FLAG_STOP) != Com037::FLAG_STOP) {
            if (info != 0) {
                wait = StartEventAtPoint(com->mEventId, com->mNotifyFlag, com->mPointId, info);
                if ((info->mFlags & db::Event::Table::Entry::FLAG_PLAYER_STOP) ==
                    db::Event::Table::Entry::FLAG_PLAYER_STOP && player != 0) {
                    mComWork1 = player->GetControlLock();
                    player->SetFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
                }
                mComWork0 = 0;
                Event::Sequence* sequence = Event::Manager::s_Instance->GetCurrentSequence();
                if (wait && sequence != 0 && sequence->mFlag.mCEvent == 1 && player != 0) {
                    player->SetFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
                    mComWork0 = 1;
                }
            } else {
                char text[0x100];
                sprintf(text, "Event not found! ev%04d\0", com->mEventId);
                if (atn::ErrorMessage::instance_ != 0) {
                    atn::ErrorMessage::instance_->AddError(text);
                }
            }
        } else {
            int id = com->mEventId;
            if (id <= 0 && Event::Manager::s_Instance->GetCurrentSequence() != 0) {
                id = Event::Manager::s_Instance->GetCurrentSequence()->GetId();
            }
            Event::Manager::s_Instance->Stop(id, 0);
        }
        if (wait) {
            Event::Sequence* sequence = Event::Manager::s_Instance->GetCurrentSequence();
            if (sequence != 0 && sequence->GetState() != Event::Sequence::STATE_PLAYING) {
                GameTask::instance_->DelayFade();
            }
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = wait;
}

// 0x803A1DB0: command 37, wait
void GameEventScript::WaitComStartStopEvent(ExecResult& result, const gs::Command* command) {
    const Com037* com = static_cast<const Com037*>(command);
    const db::Event::Table::Entry* info = db::Event::Table::Instance()->GetEntryById(com->mEventId);
    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    result.mWait = 1;
    result.mNext = GetNextCommand(com);
    if (mWaitFrames == -1) {
        StartEventAtPoint(com->mEventId, com->mNotifyFlag, com->mPointId, info);
        if (info->mStartType == db::Event::Table::Entry::FADE_CAPTURE) {
            GameTask::instance_->StartFadeCapture(-1, 0xFFFFFF, 0, 0, 15);
        }
        mComWork0 = 0;
        Event::Sequence* sequence = Event::Manager::s_Instance->GetCurrentSequence();
        if (sequence != 0 && sequence->mFlag.mCEvent == 1 && player != 0) {
            player->SetFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
            mComWork0 = 1;
        }
        GameTask::instance_->DelayFade();
        mWaitFrames++;
        return;
    }
    mWaitFrames++;
    if (info != 0 && mWaitFrames > 15 && info->mStartType != db::Event::Table::Entry::FADE_TV) {
        bool ready = Event::Manager::s_Instance->mFadeCaptureState == Event::Manager::FADE_CAPTURE_NONE;
        if (Event::Manager::s_Instance->mFadeCaptureState == Event::Manager::FADE_CAPTURE_READY &&
            (com->mEventId == db::EVENT_DAY_TOWN_NARRATION || com->mEventId == db::EVENT_SONG ||
             com->mEventId == db::EVENT_LIFE_ON_THE_BLADE)) {
            ready = true;
        }
        if (ready) {
            GameTask::instance_->mFadeCaptureLayer = atn::RenderManager::LAYER_2D_OBJECT;
        }
    }
    if (Event::Manager::s_Instance->IsFinished(com->mEventId)) {
        const db::Event::Table::Entry* endInfo = db::Event::Table::Instance()->GetEntryById(com->mEventId);
        if (endInfo != 0) {
            switch (endInfo->mEndType) {
            case db::Event::Table::Entry::FADE_CAPTURE:
                GameTask::instance_->GetCamera().StartRollBack(1, 1, -1.0f);
                GameTask::instance_->StartFadeCapture(-1, 0xFFFFFF, 0, 0, 30);
                break;
            case db::Event::Table::Entry::FADE_CAMERA:
                GameTask::instance_->StartFadeCapture(-1, 0xFFFFFF, 5, 0, 10);
                GameTask::instance_->GetCamera().StartInterpolation(
                    Event::Manager::s_Instance->mCameras[Event::Manager::s_Instance->mActiveCamera], 0.05f);
                GameTask::instance_->GetCamera().StartRollBack(1, 1, -1.0f);
                break;
            default:
                GameTask::instance_->GetCamera().StartRollBack(1, 1, -1.0f);
                break;
            }
            if ((endInfo->mFlags & db::Event::Table::Entry::FLAG_PLAYER_STOP) ==
                db::Event::Table::Entry::FLAG_PLAYER_STOP && player != 0) {
                if (mComWork1 != 0) {
                    player->SetFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
                } else {
                    player->ClearFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
                }
            }
        }
        StopEventById(com->mEventId, mComWork0 == 1, Config::instance_->mProcessSuccessiveEvent);
        if (Config::instance_->mProcessSuccessiveEvent != 0) {
            mEventId = com->mEventId;
        }
        mKeyDisableFrames = 36;
        result.mWait = 0;
    } else if (Event::Manager::s_Instance->GetCurrentSequence() != 0) {
        if (Event::Manager::s_Instance->GetCurrentSequence()->GetState() != Event::Sequence::STATE_PLAYING) {
            GameTask::instance_->DelayFade();
        } else if (com->mEventId == db::EVENT_MERCENARY_TRADE || com->mEventId == db::EVENT_WAR_LION_END) {
            for (PlayerTask* task = PlayerManager::instance_->GetCharaTop(); task != 0; task = task->GetNext()) {
                if (task->IsMainChara() &&
                    task->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
                    task->GetStatus()->ResetHpMp();
                    task->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
                }
            }
        }
    }
}

// 0x803A2154: command 38, BGM変更
void GameEventScript::ExecComChangeBgm(ExecResult& result, const gs::Command* command) {
    const Com038* com = static_cast<const Com038*>(command);
    if (GameBgm::instance_ != 0 && (com->mNumber > 0 || GameBgm::instance_->GetNumber() != 103)) {
        if (!GameTask::instance_->IsBattleBgmEnabled()) {
            GameBgm::instance_->ChangeBgm(com->mNumber, com->mVolume, com->mFrame, 1, 0);
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A2210: command 39, モーション設定
void GameEventScript::ExecComSetMotion(ExecResult& result, const gs::Command* command) {
    const Com039* com = static_cast<const Com039*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    int wait = 0;
    if (chara != 0) {
        char name[0x20];
        memcpy(name, com->mMotionName, sizeof(name));
        chara->StartOneMotion(db::GetMotionIdFromMotionName(name), 0, 0, -1.0f, -1.0f);
        if ((com->mFlags & Com039::FLAG_WAIT) == Com039::FLAG_WAIT) {
            wait = 1;
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = wait;
}

// 0x803A2378: command 39, wait
void GameEventScript::WaitComSetMotion(ExecResult& result, const gs::Command* command) {
    const Com039* com = static_cast<const Com039*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    int wait = 0;
    if (chara != 0 && chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
        chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_ONE_MOTION) {
        wait = 1;
    }
    result.mNext = GetNextCommand(com);
    result.mWait = wait;
}

// 0x803A24A4: command 40, ゲームクリア
void GameEventScript::ExecComGameClear(ExecResult& result, const gs::Command* command) {
    if (GameTask::instance_ != 0 && GameTask::instance_->mIsDungeonFinished != 0) {
        if (GameUI::instance_ != 0) {
            GameUI::instance_->StartArenaClear();
            PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
            if (player != 0) {
                mComWork0 = player->GetControlLock();
                player->SetFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
            }
        }
        result.mNext = GetNextCommand(command);
        result.mWait = 1;
        return;
    }
    result.mNext = GetNextCommand(command);
    result.mWait = 0;
    if (GameTask::instance_->GetCurrentMap() != 0 &&
        GameTask::instance_->GetCurrentMap()->mType == MapTask::MAP_TYPE_DUNGEON &&
        GameTask::instance_->GetCurrentMap()->mId == db::DUNGEON_STAR_TOWER_3 &&
        GameTask::instance_->GetCurrentMap()->mSubId == 1) {
        Sequence::instance_->SetNextSequence("Title");
        GameTask::instance_->DeleteTask();
    }
}

// 0x803A2600: command 40, wait
void GameEventScript::WaitComGameClear(ExecResult& result, const gs::Command* command) {
    if (GameTask::instance_ != 0 && GameTask::instance_->mIsDungeonFinished != 0) {
        int wait;
        if (GameUI::instance_ != 0 && GameUI::instance_->IsArenaClear()) {
            wait = 1;
        } else {
            wait = 0;
            PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
            if (player != 0) {
                if (mComWork0 != 0) {
                    player->SetFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
                } else {
                    player->ClearFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
                }
            }
        }
        result.mNext = GetNextCommand(command);
        result.mWait = wait;
        return;
    }
    result.mNext = 0;
    result.mWait = 0;
}

// 0x803A26F4: command 41, キャラコントロール
void GameEventScript::ExecComControlChara(ExecResult& result, const gs::Command* command) {
    const Com041* com = static_cast<const Com041*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    int wait = 0;
    if (chara != 0) {
        mComFrame = 0;
        wait = 1;
        bool noWait = (com->mFlags & Com041::FLAG_NO_WAIT) == Com041::FLAG_NO_WAIT;
        bool warp = (com->mFlags & Com041::FLAG_WARP) == Com041::FLAG_WARP;
        bool passWalls = (com->mFlags & Com041::FLAG_PASS_WALLS) == Com041::FLAG_PASS_WALLS;
        if (warp && chara->GetCharaId() == db::CHARA_ID_TIMID_MAN &&
            chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM) {
            chara->ResetControl(0, 0, 0);
        }
        switch (com->mType) {
        case Com041::CONTROL_TURN_BY:
            if (!warp) {
                float rotationY = com->mRotationY + chara->GetRotation().y;
                chara->MoveToPosition(chara->GetPosition(), 0, rotationY, -1.0f);
            } else {
                chara->SetRotation(chara->GetRotation() + atn::Vector3(0.0f, com->mRotationY, 0.0f));
            }
            break;
        case Com041::CONTROL_TURN_TO:
            if (!warp) {
                chara->MoveToPosition(chara->GetPosition(), 0, com->mRotationY, -1.0f);
            } else {
                atn::Vector3 rotation(chara->GetRotation());
                rotation.y = com->mRotationY;
                chara->SetRotation(rotation);
            }
            break;
        case Com041::CONTROL_MOVE_TO_CHARA: {
            CharaTask* target = GetChara(com->mTargetType, com->mTargetId);
            float distance = MAX(com->mDistance, 5.0f + (chara->GetCollisionRadius() + target->GetCollisionRadius()));
            if (!warp) {
                chara->MoveToChara(target, distance, 0);
            } else {
                atn::Vector3 direction = chara->GetPosition() - target->GetPosition();
                if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
                    direction.Normalize();
                }
                direction *= distance;
                chara->SetPosition(target->GetPosition() + direction);
            }
            break;
        }
        case Com041::CONTROL_FACE_CHARA: {
            CharaTask* target = GetChara(com->mTargetType, com->mTargetId);
            if (target != 0) {
                atn::Vector3 direction = target->GetPosition() - chara->GetPosition();
                if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
                    direction.Normalize();
                }
                if (!warp) {
                    chara->MoveToPosition(chara->GetPosition(), 0, atn::GetRotationFromDirection(direction).y, -1.0f);
                } else {
                    atn::Vector3 rotation(chara->GetRotation());
                    rotation.y = atn::GetRotationFromDirection(direction).y;
                    chara->SetRotation(rotation);
                }
            }
            break;
        }
        case Com041::CONTROL_MOVE_TO_SET_POINT: {
            GameScene* scene = GameTask::Order() != 0 ? GameTask::Order()->GetCurrentScene() : 0;
            if (scene != 0) {
                atn::Vector3 position;
                atn::Vector3 rotation;
                if (scene->GetNpcSetPoint(chara, &position, &rotation)) {
                    if (!warp) {
                        chara->MoveToPosition(position, 0, rotation.y, -1.0f);
                    } else {
                        chara->SetPosition(position);
                        chara->SetRotation(rotation);
                    }
                }
            }
            break;
        }
        case Com041::CONTROL_MOVE_TO_WARP_POINT: {
            float distance =  // not used
                MAX(com->mDistance, 5.0f + chara->GetCollisionRadius());
            if (!warp) {
                chara->MoveToWarpPoint(com->mPointId, 0);
            } else {
                GameScene* scene = GameTask::Order() != 0 ? GameTask::Order()->GetCurrentScene() : 0;
                const gs::WarpPoint* point = scene != 0 ? scene->FindPoint(com->mPointId) : 0;
                if (point != 0) {
                    chara->SetPosition(point->mPosition);
                    chara->SetRotation(atn::Vector3(0.0f, point->mRotationY, 0.0f));
                }
            }
            break;
        }
        case Com041::CONTROL_FACE_WARP_POINT: {
            GameScene* scene = GameTask::Order() != 0 ? GameTask::Order()->GetCurrentScene() : 0;
            const gs::WarpPoint* point = scene != 0 ? scene->FindPoint(com->mPointId) : 0;
            if (point != 0) {
                atn::Vector3 direction = point->mPosition - chara->GetPosition();
                if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
                    direction.Normalize();
                }
                if (!warp) {
                    chara->MoveToPosition(chara->GetPosition(), 0, atn::GetRotationFromDirection(direction).y, -1.0f);
                } else {
                    atn::Vector3 rotation(chara->GetRotation());
                    rotation.y = atn::GetRotationFromDirection(direction).y;
                    chara->SetRotation(rotation);
                }
            }
            break;
        }
        case Com041::CONTROL_FACE_ATTENTION_POINT: {
            GameScene* scene = GameTask::Order() != 0 ? GameTask::Order()->GetCurrentScene() : 0;
            const gs::AttentionPoint* point = scene != 0 ? scene->FindAttentionPoint(com->mPointId) : 0;
            if (point != 0) {
                atn::Vector3 direction = point->mPosition - chara->GetPosition();
                if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
                    direction.Normalize();
                }
                if (!warp) {
                    chara->MoveToPosition(chara->GetPosition(), 0, atn::GetRotationFromDirection(direction).y, -1.0f);
                } else {
                    atn::Vector3 rotation(chara->GetRotation());
                    rotation.y = atn::GetRotationFromDirection(direction).y;
                    chara->SetRotation(rotation);
                }
            }
            break;
        }
        }
        if (noWait || warp) {
            wait = 0;
        }
        if (wait != 0 && passWalls) {
            mComStep = chara->CheckFlag(CharaTask::CHARA_FLAG_PASS_WALLS);
            chara->SetFlag(CharaTask::CHARA_FLAG_PASS_WALLS);
        }
    }
    result.mNext = GetNextCommand(command);
    result.mWait = wait;
}

// 0x803A2E20: command 41, wait
void GameEventScript::WaitComControlChara(ExecResult& result, const gs::Command* command) {
    const Com041* com = static_cast<const Com041*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    int wait = 0;
    if (chara != 0) {
        wait = 1;
        switch (com->mType) {
        case Com041::CONTROL_TURN_BY:
        case Com041::CONTROL_TURN_TO:
        case Com041::CONTROL_MOVE_TO_CHARA:
        case Com041::CONTROL_FACE_CHARA:
        case Com041::CONTROL_MOVE_TO_SET_POINT:
        case Com041::CONTROL_MOVE_TO_WARP_POINT:
        case Com041::CONTROL_FACE_WARP_POINT:
        case Com041::CONTROL_FACE_ATTENTION_POINT:
            if (chara->mInertia > 0.1f &&
                (chara->GetPrevPositions(1) - chara->GetPrevPositions(0)).GetSquareLength() < 1.0f) {
                mComFrame++;
                if (mComFrame > 45 && !chara->CheckFlag(CharaTask::CHARA_FLAG_PASS_WALLS)) {
                    mComStep = chara->CheckFlag(CharaTask::CHARA_FLAG_PASS_WALLS);
                    chara->SetFlag(CharaTask::CHARA_FLAG_PASS_WALLS);
                }
                if (mComFrame > 90) {
                    switch (com->mType) {
                    case Com041::CONTROL_MOVE_TO_CHARA: {
                        CharaTask* target = GetChara(com->mTargetType, com->mTargetId);
                        float distance = MAX(com->mDistance,
                                             5.0f + (chara->GetCollisionRadius() + target->GetCollisionRadius()));
                        atn::Vector3 direction = chara->GetPosition() - target->GetPosition();
                        if (!(atn::Abs(direction.GetSquareLength()) < FLT_EPSILON)) {
                            direction.Normalize();
                        }
                        direction *= distance;
                        chara->SetPosition(target->GetPosition() + direction);
                        chara->StopPointMove();
                        break;
                    }
                    case Com041::CONTROL_MOVE_TO_SET_POINT: {
                        GameScene* scene = GameTask::Order() != 0 ? GameTask::Order()->GetCurrentScene() : 0;
                        if (scene != 0) {
                            atn::Vector3 position;
                            atn::Vector3 rotation;
                            if (scene->GetNpcSetPoint(chara, &position, &rotation)) {
                                chara->SetPosition(position);
                                chara->SetRotation(rotation);
                            }
                        }
                        chara->StopPointMove();
                        break;
                    }
                    case Com041::CONTROL_MOVE_TO_WARP_POINT: {
                        GameScene* scene = GameTask::Order() != 0 ? GameTask::Order()->GetCurrentScene() : 0;
                        const gs::WarpPoint* point = scene != 0 ? scene->FindPoint(com->mPointId) : 0;
                        if (point != 0) {
                            chara->SetPosition(point->mPosition);
                            chara->SetRotation(atn::Vector3(0.0f, point->mRotationY, 0.0f));
                        }
                        chara->StopPointMove();
                        break;
                    }
                    }
                }
            } else {
                mComFrame = 0;
            }
            if (chara->mPointMove.IsStopped() != 0) {
                wait = 0;
                if (mComStep == 0) {
                    chara->ClearFlag(CharaTask::CHARA_FLAG_PASS_WALLS);
                }
            }
            break;
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = wait;
}

// 0x803A330C: command 42, モーションセット設定
void GameEventScript::ExecComSetMotionSet(ExecResult& result, const gs::Command* command) {
    const Com042* com = static_cast<const Com042*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    if (chara != 0) {
        if (com->mMotion == 0) {
            chara->SetWeaponWaitMotion();
        } else {
            chara->SetBaseMotion(CharaTask::BASE_MOTION_WAIT, MOTION_ID::CH_SWAP01 - 1 + com->mMotion);
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A3444: command 43, 地面揺れる
void GameEventScript::ExecComShakeGround(ExecResult& result, const gs::Command* command) {
    const Com043* com = static_cast<const Com043*>(command);
    GameTask::instance_->GetCamera().SetShake(90, 1.0f, 1.0f);
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (player->IsLiving()) {
            player->StartStaggerControl(90, com->mKind);
        }
    }
    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
        if (enemy->IsLiving()) {
            enemy->StartStaggerControl(90, com->mKind);
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 1;
}

// 0x803A362C: command 43, wait
void GameEventScript::WaitComShakeGround(ExecResult& result, const gs::Command* command) {
    result.mNext = GetNextCommand(command);
    result.mWait = 0;
}

// 0x803A3654: command 44, バトル状態
void GameEventScript::ExecComSetBattleState(ExecResult& result, const gs::Command* command) {
    const Com044* com = static_cast<const Com044*>(command);
    int wait = 0;
    if (GameTask::instance_ != 0) {
        GameTask::instance_->SetBattleState(com->mBattleState);
        if (com->mBattleState == GameTask::BATTLE_END_LEVEL_UP) {
            wait = 1;
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = wait;
}

// 0x803A36D8: command 44, wait
void GameEventScript::WaitComSetBattleState(ExecResult& result, const gs::Command* command) {
    int wait = 0;
    if (GameTask::instance_ != 0 &&
        (GameTask::instance_->GetState() == GameTask::STATE_LEARN_RESULT ||
         GameTask::instance_->GetState() == GameTask::STATE_MP_RESULT ||
                                     GameTask::instance_->GetState() == GameTask::STATE_TUTORIAL)) {
        wait = 1;
    }
    result.mNext = GetNextCommand(command);
    result.mWait = wait;
}

// 0x803A372C: command 45, 地形インタラクション
void GameEventScript::ExecComTerrainInteraction(ExecResult& result, const gs::Command* command) {
    const Com045* com = static_cast<const Com045*>(command);
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    if (player != 0) {
        if ((com->mFlags & Com045::FLAG_END) != Com045::FLAG_END) {
            switch (com->mType) {
            case gs::InteractionPoint::KIND_CLIFFHANG:
                player->StartCliffhang(com->mId, com->mAngle, com->mFlags);
                break;
            case gs::InteractionPoint::KIND_LADDER: {
                const gs::InteractionPoint* place = mScene->FindInteractionPoint(com->mId);
                if ((com->mFlags & Com045::FLAG_FROM_SECOND) != Com045::FLAG_FROM_SECOND) {
                    const gs::InteractionPoint* other = mScene->FindConnectSecond(place);
                    player->StartLadder(place->mPosition, other->mPosition);
                } else {
                    const gs::InteractionPoint* other = mScene->FindConnectFirst(place);
                    player->StartLadder(place->mPosition, other->mPosition);
                }
                break;
            }
            case gs::InteractionPoint::KIND_DIVE_INTO_WATER: {
                const gs::InteractionPoint* place = mScene->FindInteractionPoint(com->mId);
                if (place != 0) {
                    const gs::InteractionPointConnect* pair =
                        mScene->FindInteractionConnect(gs::InteractionPoint::KIND_DIVE_INTO_WATER, place->mId);
                    if (pair != 0) {
                        const gs::InteractionPoint* other = &mScene->mInteractionPointList[pair->mTo];
                        player->StartDiveIntoWater(player->GetPosition(),
                                                   player->GetPosition() + (other->mPosition - place->mPosition));
                    }
                }
                break;
            }
            }
        } else if (com->mType == gs::InteractionPoint::KIND_CLIFFHANG) {
            player->EndCliffhang();
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A39F8: command 46, バードビュー
void GameEventScript::ExecComBirdView(ExecResult& result, const gs::Command* command) {
    const Com046* com = static_cast<const Com046*>(command);
    int wait = 0;
    if (GameTask::instance_ != 0) {
        if (com->mType == 0) {
            if (GameTask::instance_->GetCamera().GetMode() == GameCamera::MODE_BIRD_VIEW) {
                GameTask::instance_->EndBirdView(1);
            }
            GameTask::instance_->StartBirdView(com->mPointId);
        } else if (GameTask::instance_->GetCamera().GetMode() == GameCamera::MODE_BIRD_VIEW) {
            if (com->mType == 2) {
                TacView::instance_->Open();
            }
            wait = 1;
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = wait;
}

// 0x803A3AB4: command 46, wait
void GameEventScript::WaitComBirdView(ExecResult& result, const gs::Command* command) {
    const Com046* com = static_cast<const Com046*>(command);
    int wait = 0;
    if (GameTask::instance_ != 0) {
        if (com->mType == 2) {
            if (TacView::instance_->IsOpen() == 0) {
                TacView::instance_->Close();
                GameTask::instance_->EndBirdView(1);
                wait = 0;
            } else {
                wait = 1;
            }
        } else {
            if (GameUI::instance_ != 0) {
                // ICON_SUB_RESUME or ICON_SUB_BATTLE
                GameUI::instance_->mButtonRHelp =
                    GameUI::IconInfo(GameUI::IconInfo::ICON_TALK, com->mType == 3 ? 13 : 12);
            }
            if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                atn::SE::Play(sSeNames[8], 1.0f, 0, -1);
                GameTask::instance_->EndBirdView(1);
                wait = 0;
            } else {
                wait = 1;
            }
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = wait;
}

// 0x803A3BF4: command 47, カメラ変更
void GameEventScript::ExecComChangeCamera(ExecResult& result, const gs::Command* command) {
    const Com047* com = static_cast<const Com047*>(command);
    MapTask* map = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentMap() : 0;
    if (map != 0) {
        map->SetCameraId(com->mCameraId, com->mFade != 0 ? 10 : 0, -1, 0);
        map->SetDefaultCameraId(com->mCameraId);
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A3CA8: command 48, チェックポイント
void GameEventScript::ExecComCheckPoint(ExecResult& result, const gs::Command* command) {
    if (GameTask::instance_ != 0 && SetConfig::instance_->mAutoSave != 0) {
        GameTask::instance_->StartAutoSave();
    }
    result.mNext = GetNextCommand(command);
    result.mWait = 0;
}

// 0x803A3D20: command 49, キャラ行動取得
void GameEventScript::ExecComGetCharaAction(ExecResult& result, const gs::Command* command) {
    const Com049* com = static_cast<const Com049*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    if (chara != 0) {
        int value = 0;
        int mode = chara->GetCtrlMode();
        int subMode = chara->GetCtrlModeSub();
        switch (com->mInfo) {
        case Com049::ACTION_HIDE:
            value = chara->GetHide();
            break;
        case Com049::ACTION_HIDE_AT_SIDE:
            value = chara->IsHidingAtSide();
            break;
        case Com049::ACTION_KNOCKDOWN:
            value = mode == CharaTask::CONTROL_MODE_PROGRAM && subMode == CharaTask::CTRL_SUB_KNOCKDOWN;
            break;
        case Com049::ACTION_FALL_DEAD:
            value = mode == CharaTask::CONTROL_MODE_PROGRAM && subMode == CharaTask::CTRL_SUB_FALL_DEAD;
            break;
        case Com049::ACTION_ATTACK: {
            bool attack = mode == CharaTask::CONTROL_MODE_PROGRAM && subMode >= CharaTask::CTRL_SUB_ATTACK &&
                          subMode < CharaTask::CTRL_SUB_ATTACK_SETUP;
            if (attack) {
                value = 1;
            }
            break;
        }
        case Com049::ACTION_DAMAGE:
            value = mode == CharaTask::CONTROL_MODE_PROGRAM && subMode == CharaTask::CTRL_SUB_DAMAGE;
            break;
        case Com049::ACTION_MAGIC:
            if (mode == CharaTask::CONTROL_MODE_PROGRAM &&
                (subMode == CharaTask::CTRL_SUB_CHANT || subMode == CharaTask::CTRL_SUB_MAGIC)) {
                value = 1;
            }
            break;
        case Com049::ACTION_CROUCH:
            value = chara->GetCrouch();
            break;
        case Com049::ACTION_SHOOT:
            value = mode == CharaTask::CONTROL_MODE_PROGRAM && subMode == CharaTask::CTRL_SUB_SHOOT;
            break;
        case Com049::ACTION_PUSHED_DOWN:
            value = mode == CharaTask::CONTROL_MODE_PROGRAM && subMode == CharaTask::CTRL_SUB_PUSHED_DOWN;
            break;
        case Com049::ACTION_SLIP:
            if (chara->IsSlipping()) {
                value = 1;
            }
            break;
        case Com049::ACTION_BUMP_HEAD:
            value = mode == CharaTask::CONTROL_MODE_PROGRAM && subMode == CharaTask::CTRL_SUB_BUMP_HEAD;
            break;
        case Com049::ACTION_SITTING:
            value = mode == CharaTask::CONTROL_MODE_PROGRAM && subMode == CharaTask::CTRL_SUB_SITTING;
            break;
        }
        ChangeFlag(com->mFlagType, com->mFlagIndex, OPERATOR_SET, VALUE_NUMBER, value);
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A3FFC: command 50, アイテム制御
void GameEventScript::ExecComControlItem(ExecResult& result, const gs::Command* command) {
    const Com050* com = static_cast<const Com050*>(command);
    int id = com->mItemId;
    if (db::GetItem(id) == 0) {
        id = ITEM_DEBUG;
    }
    Inventory::instance_->mReplaceItems = 0;
    if ((com->mFlags & Com050::FLAG_REMOVE) == Com050::FLAG_REMOVE) {
        Inventory::instance_->SubItem(id, GetValue(com->mValueType, com->mValue));
    } else {
        int success = 1;
        Inventory::instance_->AddItem(id, GetValue(com->mValueType, com->mValue), 0, 1, &success, 1, 1);
        if (db::IsWeaponItemId(com->mItemId) && success == 0) {
            BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_GET_APPRAISE_ITEM, 0, com->mItemId,
                                               GetValue(com->mValueType, com->mValue));
            GameUI::instance_->StartItemGet(id, GetValue(com->mValueType, com->mValue), 0);
        } else {
            BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_GET_ITEM, 0, id,
                                               GetValue(com->mValueType, com->mValue));
            GameUI::instance_->StartItemGet(id, GetValue(com->mValueType, com->mValue), 1);
        }
        atn::SE::Play(sSeNames[4], 1.0f, 0, -1);
    }
    Inventory::instance_->mReplaceItems = 1;
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A4400: command 51, 仲間の作戦
void GameEventScript::ExecComFriendTactics(ExecResult& result, const gs::Command* command) {
    const Com051* com = static_cast<const Com051*>(command);
    if (GameTask::instance_ != 0) {
        GameTask::instance_->SetStrategyAi(com->mNo, com->mType, com->mLength);
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A4474: command 52, アイテム情報取得
void GameEventScript::ExecComGetItemInfo(ExecResult& result, const gs::Command* command) {
    const Com052* com = static_cast<const Com052*>(command);
    if (com->mInfo == 0) {
        ChangeFlag(com->mFlagType, com->mFlagIndex, OPERATOR_SET, VALUE_NUMBER,
                   Inventory::instance_->GetItemNum(com->mItemId));
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A450C: command 53, カメラ揺れる
void GameEventScript::ExecComShakeCamera(ExecResult& result, const gs::Command* command) {
    const Com053* com = static_cast<const Com053*>(command);
    GameTask::instance_->GetCamera().SetShake(com->mFrame, com->mShakeX, com->mShakeY);
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A4568: command 54, オプションパーツ
void GameEventScript::ExecComOptionParts(ExecResult& result, const gs::Command* command) {
    const Com054* com = static_cast<const Com054*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    if (chara != 0) {
        atn::Model* model = chara->GetModel();
        char name[0x20];
        memcpy(name, com->mName, sizeof(name));
        if (name[0] == '@') {
            if (strncmp(name, "@eq", 3) == 0) {
                EquipItemData* protector = chara->GetProtectorItem(atoi(&name[3]));
                if (protector != 0) {
                    protector->SetVisible(com->mHide == 0);
                } else {
                    char text[0x100];
                    sprintf(text, "OptionParts not found! <%s>", name);
                    atn::ErrorMessage::instance_->AddError(text);
                }
            }
        } else if (model->GetNodeNoByName(name, 0) >= 0) {
            model->ClearNodeVisible(name);
            model->SetNodeVisible(name, com->mHide == 0);
        } else {
            char text[0x100];
            sprintf(text, "OptionParts not found! <%s>", name);
            atn::ErrorMessage::instance_->AddError(text);
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A47A4: command 55, SE再生/停止
void GameEventScript::ExecComPlayStopSe(ExecResult& result, const gs::Command* command) {
    const Com055* com = static_cast<const Com055*>(command);
    char name[0x20];
    memcpy(name, com->mName, sizeof(name));
    if (atn::SoundManager::instance_ != 0) {
        if ((com->mFlags & Com055::FLAG_STOP) != Com055::FLAG_STOP) {
            if (strncmp(com->mName, "SE_VOTWN_041", 12) == 0) {
                atn::SoundManager::instance_->StopOwner(GameTask::instance_, 15);
            }
            atn::SoundManager::instance_->mNextOwner = GameTask::instance_;
            PlayEventSe(name, com->mVolume);
            atn::SoundManager::instance_->mNextOwner = 0;
        } else {
            atn::SoundManager::instance_->StopOwner(GameTask::instance_, 15);
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A48A8: command 56, チーム仲間を呼ぶ
void GameEventScript::ExecComCallTeam(ExecResult& result, const gs::Command* command) {
    const Com056* com = static_cast<const Com056*>(command);
    int wait = 0;
    if (com->mSide == CHARA_ENEMY) {
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        TeamAI* team = TeamAIManager::instance_->FindTeam(com->mSide, com->mTeamId);
        if (team != 0) {
            CharaTask** members = team->mMembers;
            CharaTask* farthest = 0;
            float maxSquareLength = 0.0f;
            for (int i = 0; i < team->mMemberNum; i++) {
                CharaTask* chara = members[i];
                if (chara->GetAIData()->mBattleMode > 0) {
                    float squareLength = (player->GetPosition() - chara->GetPosition()).GetSquareLength();
                    if (squareLength > maxSquareLength) {
                        maxSquareLength = squareLength;
                        farthest = chara;
                    }
                }
            }
            if (farthest != 0) {
                farthest->StartOneMotion(MOTION_ID::CH_SKM01, 0, 0, -1.0f, -1.0f);
                mWaitFrames = 0;
                wait = 1;
            }
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = wait;
}

// 0x803A49F4: command 56, wait
void GameEventScript::WaitComCallTeam(ExecResult& result, const gs::Command* command) {
    const Com056* com = static_cast<const Com056*>(command);
    int wait = 1;
    mWaitFrames++;
    if (mWaitFrames >= 30) {
        TeamAIManager::instance_->FindTeam(com->mSide, com->mTeamId)->SetBattleMode(1);
        wait = 0;
    }
    result.mNext = GetNextCommand(com);
    result.mWait = wait;
}

// 0x803A4A7C: command 57, スキル発動
void GameEventScript::ExecComInvokeSkill(ExecResult& result, const gs::Command* command) {
    const Com057* com = static_cast<const Com057*>(command);
    TeamAI* team = TeamAIManager::instance_->FindTeam(com->mSide, com->mTeamId);
    const db::Skill* skill = db::GetSkill(com->mSkillId);
    if (team != 0) {
        switch (com->mType) {
        case Com057::SKILL_APPLY:
        case Com057::SKILL_EXPLODE:
            if (skill != 0) {
                CharaTask** members = team->mMembers;
                for (int i = 0; i < team->mMemberNum; i++) {
                    CharaTask* chara = members[i];
                    if (chara->IsLiving()) {
                        if (com->mType == Com057::SKILL_APPLY) {
                            Battle::ApplyResult damage;
                            Battle::ApplySkillChara(&damage, skill, chara, chara, 0, Battle::gNullFactor, 0, 0);
                        } else if (com->mType == Com057::SKILL_EXPLODE) {
                            if (BattleTask::instance_ != 0) {
                                BattleTask::instance_->SetDisableSP(1);
                                atn::Vector3 position = chara->GetCapsuleCenter() + chara->GetDirection();
                                BattleTask* battle = BattleTask::instance_;
                                battle->Explode(chara, skill, battle->GetHitId(), position, chara->GetRotation(), 0.0f,
                                                0, 30, -1, -1, 1.0f);
                                BattleTask::instance_->SetDisableSP(0);
                            }
                        }
                    }
                }
            } else {
                CharaTask** members = team->mMembers;
                for (int i = 0; i < team->mMemberNum; i++) {
                    CharaTask* chara = members[i];
                    if (chara->IsLiving() && SkillEffectManager::instance_ != 0) {
                        SkillEffectManager::instance_->Stop(chara, 0);
                    }
                }
            }
            break;
        default: {
            const atn::EfpFile* applyEfp = BattleEffSe::GetApplyEfp(com->mSkillId);
            const atn::EfpFile* loopEfp = BattleEffSe::GetLoopEfp(com->mSkillId);
            const atn::EfpFile* explodeEfp = BattleEffSe::GetExplodeEfp(com->mSkillId);
            if (applyEfp != 0 || loopEfp != 0 || explodeEfp != 0) {
                CharaTask** members = team->mMembers;
                for (int i = 0; i < team->mMemberNum; i++) {
                    const CharaTask* chara = members[i];
                    atn::eff::nbEffGroup(chara, 9997);
                    if (applyEfp != 0) {
                        atn::EffectManager::instance_->PlayEfp(*applyEfp, chara->GetModel(), 1.0f);
                    }
                    if (loopEfp != 0) {
                        atn::EffectManager::instance_->PlayEfp(*loopEfp, chara->GetModel(), 1.0f);
                    }
                    if (explodeEfp != 0) {
                        atn::EffectManager::instance_->PlayEfp(*explodeEfp, chara->GetPosition(), chara->GetRotation(),
                                                               chara->GetConditionEffScale());
                    }
                }
            } else {
                CharaTask** members = team->mMembers;
                for (int i = 0; i < team->mMemberNum; i++) {
                    atn::EffectManager::instance_->GroupClear(members[i], 9997, 1);
                }
            }
            break;
        }
        }
    } else if (com->mType == Com057::SKILL_EFFECT && com->mSide == CHARA_NPC) {
        CharaTask* chara = GetChara(com->mSide, com->mTeamId);
        if (chara != 0) {
            const atn::EfpFile* efp = BattleEffSe::GetApplyEfp(com->mSkillId);
            if (efp != 0) {
                atn::eff::nbEffGroup(chara, 999);
                atn::EffectManager::instance_->PlayEfp(*efp, chara->GetModel(), 1.0f);
            } else {
                atn::EffectManager::instance_->GroupClear(chara, 999, 1);
            }
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A5118: command 58, 戦闘不能
void GameEventScript::ExecComKnockOut(ExecResult& result, const gs::Command* command) {
    const Com058* com = static_cast<const Com058*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    if (chara != 0) {
        chara->SetDead();
        switch (com->mType) {
        case Com058::KNOCK_OUT_DEACTIVATE:
            chara->Deactivate();
            break;
        case Com058::KNOCK_OUT_LIE: {
            chara->FreezeTask();
            chara->StartKnockdown(-chara->GetDirection(), -1, 0);
            chara->GetModel()->SetMotionBlend(0, 1.0f);
            chara->GetModel()->SetMotionFrame(0, chara->GetModel()->GetMotionEndFrame(0));
            chara->Update();
            chara->MeltTask();
            break;
        }
        case Com058::KNOCK_OUT_FALL: {
            chara->StartKnockdown(-chara->GetDirection(), -1, 0);
            break;
        }
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A5384: command 59, バトル勢力設定
void GameEventScript::ExecComSetBattleForce(ExecResult& result, const gs::Command* command) {
    const Com059* com = static_cast<const Com059*>(command);
    TeamAI* team = TeamAIManager::instance_->FindTeam(com->mSide0, com->mTeamId0);
    if (team != 0) {
        for (int i = 0; i < team->mMemberNum; i++) {
            CharaTask* chara = team->mMembers[i];
            chara->mPrevTeam = chara->mTeam;
            chara->mTeam = 0;
        }
    }
    team = TeamAIManager::instance_->FindTeam(com->mSide1, com->mTeamId1);
    if (team != 0) {
        for (int i = 0; i < team->mMemberNum; i++) {
            CharaTask* chara = team->mMembers[i];
            chara->mPrevTeam = chara->mTeam;
            chara->mTeam = 1;
        }
    }
    team = TeamAIManager::instance_->FindTeam(com->mSide2, com->mTeamId2);
    if (team != 0) {
        for (int i = 0; i < team->mMemberNum; i++) {
            CharaTask* chara = team->mMembers[i];
            chara->mPrevTeam = chara->mTeam;
            chara->mTeam = 2;
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A54C0: command 60, 操作キャラ変更
void GameEventScript::ExecComChangePlayer(ExecResult& result, const gs::Command* command) {
    const Com060* com = static_cast<const Com060*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    if (chara->IsPlayer() || chara->IsFriend()) {
        if (GameTask::instance_->GetCamera().GetMode() == GameCamera::MODE_BIRD_VIEW) {
            GameTask::instance_->EndBirdView(0);
        }
        CoopPlayers::Leave();
        mIsScriptIdSwapped = com->mSwapScriptId;
        PlayerManager::instance_->SetLeader(static_cast<PlayerTask*>(chara), com->mSwapScriptId);
        GameTask::instance_->GetCamera().StartRollBack(1, 1, -1.0f);
        if (GameUI::instance_ != 0) {
            GameUI::instance_->ClearPlayerInfo();
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A5650: command 61, チームついていく
void GameEventScript::ExecComFollowTeam(ExecResult& result, const gs::Command* command) {
    const Com061* com = static_cast<const Com061*>(command);
    TeamAI* team = TeamAIManager::instance_->FindTeam(com->mSide, com->mTeamId);
    CharaTask* target = GetChara(com->mTargetType, com->mTargetId);
    if (team != 0 && target != 0) {
        for (int i = 0; i < team->mMemberNum; i++) {
            CharaTask* chara = team->mMembers[i];
            if (!chara->IsPlayer() && chara != target && !chara->IsFreezeTask() &&
                (!chara->IsEnemy() || !chara->IsDead())) {
                if (com->mStop == 0) {
                    chara->MoveToCharaDistance(target, 0, com->mDistance);
                } else {
                    chara->StopPointMove();
                }
            }
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A5804: command 62, 字幕
void GameEventScript::ExecComSubtitle(ExecResult& result, const gs::Command* command) {
    const Com062* com = static_cast<const Com062*>(command);
    const GameMessage* message = mScene->GetMessage(com->mMessageId);
    GameTextMessageWindow* window = GameUI::instance_->GetTextMessageWindow();
    if ((com->mFlags & Com062::FLAG_CLOSE) != Com062::FLAG_CLOSE) {
        if (window != 0 && window->IsReady(5.0f) && message != 0) {
            if (window->GetState() == GameTextMessageWindow::STATE_OPEN) {
                window->Reopen(*message, com->mTime, 5.0f);
            } else {
                window->Open(*message, com->mTime, 5.0f);
            }
            window->mNextMessages.clear();
            if (com->mLastMessageId > com->mMessageId) {
                for (int i = com->mMessageId + 1; i <= com->mLastMessageId; i++) {
                    const GameMessage* next = mScene->GetMessage(i);
                    if (next != 0) {
                        window->PushNext(*next);
                    }
                }
            }
            window->SetEndFlag();
            if ((com->mFlags & Com062::FLAG_SET_END_FLAG) == Com062::FLAG_SET_END_FLAG) {
                window->mHasEndFlag = true;
                window->mIsEndFlagGlobal = com->mIsEndFlagGlobal;
                window->mEndFlagNo = com->mEndFlagNo;
            }
            mWaitFrames = 0;
            if ((com->mFlags & Com062::FLAG_NO_WAIT) != Com062::FLAG_NO_WAIT) {
                result.mWait = 1;
            } else {
                result.mWait = 0;
            }
        } else {
            result.mWait = 0;
        }
    } else {
        if (window->mState != 0) {
            window->mNextMessages.clear();
            window->Close(0);
        }
        result.mWait = 0;
    }
    result.mNext = GetNextCommand(com);
}

// 0x803A59D4: command 62, wait
void GameEventScript::WaitComSubtitle(ExecResult& result, const gs::Command* command) {
    const GameTextMessageWindow* window = GameUI::instance_->GetTextMessageWindow();
    result.mNext = GetNextCommand(command);
    result.mWait = window->mState != 0;
}

// 0x803A5A10: command 63, ログ表示
void GameEventScript::ExecComShowLog(ExecResult& result, const gs::Command* command) {
    const Com063* com = static_cast<const Com063*>(command);
    const GameMessage* message = mScene->GetMessage(com->mMessageId);
    if (message != 0) {
        BattleTask::instance_->AddLogMessage(message->mText);
    }
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803A5A8C: command 64, チェイス情報取得
void GameEventScript::ExecComGetChaseInfo(ExecResult& result, const gs::Command* command) {
    const Com064* com = static_cast<const Com064*>(command);
    int value = 0;
    switch (com->mInfo) {
    case CHASE_INFO_RUNNING:
        if (ChaseManager::sInstance != 0 && ChaseManager::sInstance->GetState() != ChaseManager::STATE_STOPPED) {
            value = 1;
        } else if (ChaserNpc::GetInstance() != 0 && ChaserNpc::GetInstance()->GetState() != ChaserNpc::STATE_STOP) {
            value = 1;
        }
        break;
    case CHASE_INFO_STATE:
        if (ChaseManager::sInstance != 0 && ChaseManager::sInstance->GetState() != ChaseManager::STATE_STOPPED) {
            if (ChaseManager::sInstance->GetState() == ChaseManager::STATE_FOUND) {
                value = 4;
            } else if (ChaseManager::sInstance->GetChaseGuardNum() > 0) {
                value = 3;
            } else if (ChaseManager::sInstance->GetLostGuardNum() > 0) {
                value = 2;
            } else {
                value = 1;
            }
        } else if (ChaserNpc::GetInstance() != 0) {
            value = ChaserNpc::GetInstance()->GetState();
        }
        break;
    case CHASE_INFO_TARGET:
        if (ChaseManager::sInstance != 0 && ChaseManager::sInstance->GetState() != ChaseManager::STATE_STOPPED) {
            value = ChaseManager::sInstance->GetTargetPointId();
        } else if (ChaserNpc::GetInstance() != 0) {
            value = ChaserNpc::GetInstance()->GetPoint();
        }
        break;
    case CHASE_INFO_SEARCH_DISTANCE:
        value = Config::instance_->mChase.mVisSearchDistance;
        break;
    case CHASE_INFO_CHASE_DISTANCE:
        value = Config::instance_->mChase.mVisChaseDistance;
        break;
    case CHASE_INFO_ANGLE:
        value = atn::RadToDeg(Config::instance_->mChase.mVisAngle);
        break;
    case CHASE_INFO_NPC_PLAYER_HIT:
        value = Config::instance_->mChaseNpc.playerHit;
        break;
    case CHASE_INFO_NPC_RUNNER_HIT:
        value = Config::instance_->mChaseNpc.runnerHit;
        break;
    case CHASE_INFO_DIRECTION_DRAW:
        if (ChaseManager::sInstance != 0) {
            value = ChaseManager::sInstance->GetDirectionDraw();
        }
        break;
    }
    SetFlag(com->mFlagType, com->mFlagIndex, value);
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803A5CDC: command 65, チェイス情報設定
void GameEventScript::ExecComSetChaseInfo(ExecResult& result, const gs::Command* command) {
    const Com065* com = static_cast<const Com065*>(command);
    int value = GetValue(com->mValueType, com->mValue);
    switch (com->mInfo) {
    case CHASE_INFO_RUNNING:
        if (ChaseManager::sInstance != 0 && value != 0) {
            ChaseManager::sInstance->Start();
        } else {
            ChaseManager::sInstance->End();
        }
        break;
    case CHASE_INFO_TARGET:
        if (ChaseManager::sInstance != 0) {
            ChaseManager::sInstance->SetTarget(value);
        }
        break;
    case CHASE_INFO_PLAYER:
        if (ChaseManager::sInstance != 0) {
            ChaseManager::sInstance->AddPlayer(value);
        }
        break;
    case CHASE_INFO_DELAY:
        Config::instance_->mChase.mChaseDelay = value;
        break;
    case CHASE_INFO_SEARCH_DISTANCE:
        Config::instance_->mChase.mVisSearchDistance = value;
        break;
    case CHASE_INFO_CHASE_DISTANCE:
        Config::instance_->mChase.mVisChaseDistance = value;
        break;
    case CHASE_INFO_ANGLE:
        Config::instance_->mChase.mVisAngle = atn::math::DegreeToRadian(value);
        break;
    case CHASE_INFO_NPC_MOVE:
        if (ChaserNpc::GetInstance() != 0) {
            if (value == 1) {
                ChaserNpc::GetInstance()->Move();
            } else if (value == 0) {
                ChaserNpc::GetInstance()->Start();
            }
        }
        break;
    case CHASE_INFO_NPC_PLAYER_HIT:
        Config::instance_->mChaseNpc.playerHit = value;
        break;
    case CHASE_INFO_NPC_RUNNER_HIT:
        Config::instance_->mChaseNpc.runnerHit = value;
        break;
    case CHASE_INFO_DIRECTION_DRAW:
        if (ChaseManager::sInstance != 0) {
            ChaseManager::sInstance->SetDirectionDraw(value);
        }
        break;
    }
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803A5F14: command 66, 描画設定
void GameEventScript::ExecComSetDrawing(ExecResult& result, const gs::Command* command) {
    const Com066* com = static_cast<const Com066*>(command);
    atn::IRenderLayer* target = 0;
    switch (com->mType) {
    case Com066::DRAW_REFLECT:
        target = atn::RenderManager::instance_->GetLayer(atn::RenderManager::LAYER_REFLECT);
        break;
    case Com066::DRAW_SHADOW:
        target = atn::RenderManager::instance_->GetLayer(atn::RenderManager::LAYER_SHADOW);
        atn::RenderConfig::instance_->GetShadowParams().mEnabled = com->mValue;
        break;
    }
    if (target != 0) {
        target->SetEnabled(com->mValue);
    }
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803A5F88: command 67, パッド制御
void GameEventScript::ExecComControlPad(ExecResult& result, const gs::Command* command) {
    const Com067* com = static_cast<const Com067*>(command);
    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    if (player != 0) {
        if (com->mEnable == 0) {
            player->SetFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
        } else {
            player->ClearFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
        }
    }
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803A5FF8: command 68, IF開始
void GameEventScript::ExecComStartIf(ExecResult& result, const gs::Command* command) {
    const Com068* com = static_cast<const Com068*>(command);
    result.mWait = 0;
    if (TestFlag(com->mType, com->mIndex, com->mOperator, com->mValueType, com->mValue)) {
        result.mNext = GetNextCommand(com);
        return;
    }
    result.mNext = FindEnd(com);
}

// 0x803A61CC: command 69, IF終了
void GameEventScript::ExecComEndIf(ExecResult& result, const gs::Command* command) {
    result.mWait = 0;
    result.mNext = GetNextCommand(command);
}

// 0x803A61F4: command 70, カメラ制御
void GameEventScript::ExecComControlCamera(ExecResult& result, const gs::Command* command) {
    const Com070* com = static_cast<const Com070*>(command);
    if (GameTask::instance_ != 0) {
        GameTask::instance_->mUpdateCamera = com->mUpdateCamera;
    }
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803A6230: command 71, イベント情報取得
void GameEventScript::ExecComGetEventInfo(ExecResult& result, const gs::Command* command) {
    const Com071* com = static_cast<const Com071*>(command);
    int id = com->mEventId;
    int value = 0;
    if (id <= 0 && Event::Manager::s_Instance->GetCurrentSequence() != 0) {
        id = Event::Manager::s_Instance->GetCurrentSequence()->GetId();
    }
    if (id > 0) {
        switch (com->mInfo) {
        case Com071::INFO_PREPARED:
            value = Event::Manager::s_Instance->IsPrepared(id) != 0;
            break;
        case Com071::INFO_PLAYING:
            value = Event::Manager::s_Instance->IsPlaying(id) != 0;
            break;
        }
    }
    ChangeFlag(com->mFlagType, com->mFlagIndex, OPERATOR_SET, VALUE_NUMBER, value);
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803A6324: command 72, アリーナ情報取得
void GameEventScript::ExecComGetArenaInfo(ExecResult& result, const gs::Command* command) {
    const Com072* com = static_cast<const Com072*>(command);
    int value = 0;
    if (ArenaTask::instance_ != 0) {
        switch (com->mInfo) {
        case Com072::INFO_IS_MATCH:
            value = ArenaTask::instance_->mState == ArenaTask::STATE_MATCH;
            break;
        case Com072::INFO_RULE:
            value = ArenaTask::instance_->mRule;
            break;
        case 2:
            value = ArenaTask::instance_->mUnk5C;
            break;
        case Com072::INFO_ENEMY_DEATHS:
            value = ArenaTask::instance_->mEnemyDeathNum;
            break;
        case Com072::INFO_ALLY_DEATHS:
            value = ArenaTask::instance_->mAllyDeathNum;
            break;
        case Com072::INFO_RESULT:
            value = ArenaTask::instance_->mResult;
            break;
        }
    }
    ChangeFlag(com->mFlagType, com->mFlagIndex, OPERATOR_SET, VALUE_NUMBER, value);
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803A6410: command 73, アリーナ情報設定
void GameEventScript::ExecComSetArenaInfo(ExecResult& result, const gs::Command* command) {
    const Com073* com = static_cast<const Com073*>(command);
    int value0 = GetValue(com->mValueType0, com->mValue0);
    int value1 = GetValue(com->mValueType1, com->mValue1);
    ArenaTask* arena = ArenaTask::instance_;
    if (arena != 0) {
        switch (com->mInfo) {
        case Com073::INFO_MATCH:
            if (value0 != 0) {
                arena->Start();
            } else {
                arena->Finish();
            }
            break;
        case Com073::INFO_RULE:
            arena->mRule = value0;
            break;
        case 2:
            arena->mUnk5C = value0;
            break;
        case Com073::INFO_ENEMY_DEATHS:
            arena->mEnemyDeathNum = value0;
            break;
        case Com073::INFO_ALLY_DEATHS:
            arena->mAllyDeathNum = value0;
            break;
        case Com073::INFO_RESULT:
            arena->mResult = value0;
            arena->mStartLayout = 1;
            break;
        case Com073::INFO_KILL_SE:
            arena->mKillSe = value0;
            break;
        case Com073::INFO_ENABLE_MESSAGE:
            arena->mEnableMessage = value0;
            break;
        case Com073::INFO_CLEAR_MESSAGES_0:
            arena->mMessages[0].clear();
            break;
        case Com073::INFO_ADD_MESSAGES_0:
            arena->mMessages[0].push_back(ArenaTask::MessageRange(value0, value1));
            break;
        case Com073::INFO_CLEAR_MESSAGES_1:
            arena->mMessages[1].clear();
            break;
        case Com073::INFO_ADD_MESSAGES_1:
            arena->mMessages[1].push_back(ArenaTask::MessageRange(value0, value1));
            break;
        case Com073::INFO_CLEAR_MESSAGES_2:
            arena->mMessages[2].clear();
            break;
        case Com073::INFO_ADD_MESSAGES_2:
            arena->mMessages[2].push_back(ArenaTask::MessageRange(value0, value1));
            break;
        case Com073::INFO_CLEAR_MESSAGES_3:
            arena->mMessages[3].clear();
            break;
        case Com073::INFO_ADD_MESSAGES_3:
            arena->mMessages[3].push_back(ArenaTask::MessageRange(value0, value1));
            break;
        }
    }
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803A66B0: command 74, 群集設定
void GameEventScript::ExecComSetCrowd(ExecResult& result, const gs::Command* command) {
    const Com074* com = static_cast<const Com074*>(command);
    int enable = com->mEnable;
    if (CrowdManager::sInstance != 0) {
        if (enable != 0) {
            CrowdManager::sInstance->MeltTask();
        } else {
            CrowdManager::sInstance->FreezeTask();
        }
        CrowdManager::sInstance->SetNpcsVisible(enable);
    }
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803A6744: command 75, レーダー設定
void GameEventScript::ExecComSetRadar(ExecResult& result, const gs::Command* command) {
    const Com075* com = static_cast<const Com075*>(command);
    if (TownTask::instance_ != 0) {
        MiniMapTask* miniMap = TownTask::instance_->mMiniMap;
        CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
        switch (com->mType) {
        case Com075::RADAR_ADD:
            miniMap->AddCharaIcon(chara, atn::Color(208.0f * (1.0f / 255.0f), 0.0f, 0.0f, 1.0f));
            break;
        case Com075::RADAR_REMOVE:
            miniMap->RemoveCharaIcon(chara);
            break;
        }
    }
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803A68B8: command 76, マップパーツ設定
void GameEventScript::ExecComSetMapParts(ExecResult& result, const gs::Command* command) {
    const Com076* com = static_cast<const Com076*>(command);
    int value = GetValue(com->mValueType, com->mValue);
    if (MapManager::instance_ != 0) {
        char name[0x20];
        memcpy(name, com->mName, sizeof(name));
        // Entry of the map parts with this checksum, a free one if there is none yet; 0 if all are used.
        int free = -1;
        MapPartsInfo* info = 0;
        unsigned int crc = atn::crc32(name);
        for (int i = 0; i < 64; i++) {
            if (crc == mMapPartsInfos[i].mNameCrc) {
                info = &mMapPartsInfos[i];
                break;
            }
            if (mMapPartsInfos[i].mNameCrc == 0 && free == -1) {
                free = i;
            }
        }
        if (info == 0 && free >= 0) {
            info = &mMapPartsInfos[free];
            info->mNameCrc = crc;
        }
        const atn::static_vector<MapTask*, 64>& maps = MapManager::instance_->GetMaps();
        for (unsigned int i = 0; i < maps.size(); i++) {
            MapTask* map = maps[i];
            switch (com->mType) {
            case Com076::PARTS_VISIBLE:
                map->SetPartsVisible(name, value);
                if (info != 0) {
                    if (value != 0) {
                        info->mFlags |= MapPartsInfo::FLAG_VISIBLE;
                    } else {
                        info->mFlags &= ~MapPartsInfo::FLAG_VISIBLE;
                    }
                    info->mFlags |= MapPartsInfo::FLAG_VISIBLE_SET;
                }
                break;
            case Com076::PARTS_REFLECT: {
                MapPartsLocatorSet* parts =
                    static_cast<MapPartsLocatorSet*>(map->FindParts(MapPartsBase::TYPE_LOCATOR_SET, name));
                if (parts != 0) {
                    int flags = parts->GetModelFlags();
                    parts->SetModelFlags(value != 0 ? flags | atn::ModelBase::ATTRIBUTE_REFLECT
                                                    : flags & ~atn::ModelBase::ATTRIBUTE_REFLECT);
                }
                if (info != 0) {
                    if (value != 0) {
                        info->mFlags |= MapPartsInfo::FLAG_REFLECT;
                    } else {
                        info->mFlags &= ~MapPartsInfo::FLAG_REFLECT;
                    }
                    info->mFlags |= MapPartsInfo::FLAG_REFLECT_SET;
                }
                break;
            }
            }
        }
    }
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803A6B9C: command 77, 宝箱アイテム入手
void GameEventScript::ExecComGetTreasureItem(ExecResult& result, const gs::Command* command) {
    const Com077* com = static_cast<const Com077*>(command);
    Inventory::instance_->mReplaceItems = 0;
    if ((com->mFlags & Com077::FLAG_BATTLE_RESULT) != Com077::FLAG_BATTLE_RESULT) {
        int itemId;
        int num;
        int success;
        if (Inventory::instance_->AddTreasureBoxItem(com->mTreasureId, 1, -1, 0, 0, &itemId, &num, &success)) {
            GameUI::instance_->StartItemGet(itemId, num, success);
            atn::SE::Play(sSeNames[4], 1.0f, 0, -1);
        }
    } else if (BattleResult::instance_ != 0) {
        BattleResult::instance_->AddTreasure(com->mTreasureId);
    }
    Inventory::instance_->mReplaceItems = 1;
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803A6CDC: command 78, タイマー設定
void GameEventScript::ExecComSetTimer(ExecResult& result, const gs::Command* command) {
    const Com078* com = static_cast<const Com078*>(command);
    int value = GetValue(com->mValueType, com->mValue);
    if (GameTimer::instance_ != 0) {
        switch (com->mType) {
        case Com078::TIMER_COUNT_DOWN:
        case Com078::TIMER_COUNT_UP:
            GameTimer::instance_->Start(value, com->mType == Com078::TIMER_COUNT_DOWN);
            break;
        case Com078::TIMER_PAUSE:
            GameTimer::instance_->SetPause(value != 0);
            break;
        case Com078::TIMER_STOP:
            GameTimer::instance_->Stop();
            break;
        case Com078::TIMER_ADD:
            GameTimer::instance_->AddTime(value);
            break;
        case Com078::TIMER_SUBTRACT:
            GameTimer::instance_->SubTime(value);
            break;
        }
    }
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803A6E24: command 79, キャラギミック操作
void GameEventScript::ExecComOperateGimmick(ExecResult& result, const gs::Command* command) {
    const Com079* com = static_cast<const Com079*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    if (chara != 0) {
        GimmickCommon* gimmick = GimmickManager::instance_->FindGimmick(com->mGimmickId, com->mNo);
        if (gimmick != 0) {
            gimmick->Operate(chara);
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A6F68: command 80, 装備品制御
void GameEventScript::ExecComControlEquipment(ExecResult& result, const gs::Command* command) {
    result.mNext = GetNextCommand(command);
    result.mWait = 0;
}

// 0x803A6F90: command 81, キャラ状態異常取得
void GameEventScript::ExecComGetCharaCondition(ExecResult& result, const gs::Command* command) {
    const Com081* com = static_cast<const Com081*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    if (chara != 0) {
        unsigned int mask = 1 << com->mCondition;
        SetFlag(com->mFlagType, com->mFlagIndex, chara->GetStatus()->CheckCondition(mask));
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A7124: command 82, カメラ注目
void GameEventScript::ExecComLookAtTarget(ExecResult& result, const gs::Command* command) {
    const Com082* com = static_cast<const Com082*>(command);
    GameTask* game = GameTask::instance_;
    if (game != 0) {
        GameCamera& camera = game->GetCamera();
        if ((com->mFlags & Com082::FLAG_STOP) == Com082::FLAG_STOP) {
            camera.StopAttention((com->mFlags & Com082::FLAG_IMMEDIATE) == Com082::FLAG_IMMEDIATE);
            camera.SetTargetChara(0);
            mAttentionChara = 0;
        } else {
            GameScene* scene = game->GetCurrentScene();
            CharaTask* chara;
            switch (com->mTargetType) {
            case Com082::TARGET_POINT: {
                const gs::AttentionPoint* point = scene != 0 ? scene->FindAttentionPoint(com->mTargetId) : 0;
                if (point != 0) {
                    camera.StartAttention(point->mPosition,
                                          (com->mFlags & Com082::FLAG_IMMEDIATE) == Com082::FLAG_IMMEDIATE,
                                          atn::math::DegreeToRadian(com->mAngle));
                    mAttentionChara = 0;
                }
                break;
            }
            case Com082::TARGET_NPC: {
                chara = NpcManager::instance_ != 0 ? NpcManager::instance_->FindByScriptId(com->mTargetId) : 0;
                if (chara != 0) {
                    camera.SetTargetChara(chara);
                    camera.StartAttention(GetAttentionPosition(chara),
                                          (com->mFlags & Com082::FLAG_IMMEDIATE) == Com082::FLAG_IMMEDIATE,
                                          atn::math::DegreeToRadian(com->mAngle));
                    mAttentionChara = chara;
                }
                break;
            }
            case Com082::TARGET_ENEMY: {
                chara = EnemyManager::instance_ != 0 ? EnemyManager::instance_->FindByScriptId(com->mTargetId) : 0;
                if (chara != 0) {
                    camera.SetTargetChara(chara);
                    camera.StartAttention(GetAttentionPosition(chara),
                                          (com->mFlags & Com082::FLAG_IMMEDIATE) == Com082::FLAG_IMMEDIATE,
                                          atn::math::DegreeToRadian(com->mAngle));
                    mAttentionChara = chara;
                }
                break;
            }
            case Com082::TARGET_FRIEND: {
                chara = FriendManager::instance_ != 0 ? FindCharaById(FriendManager::instance_, com->mTargetId) : 0;
                if (chara != 0) {
                    camera.SetTargetChara(chara);
                    camera.StartAttention(GetAttentionPosition(chara),
                                          (com->mFlags & Com082::FLAG_IMMEDIATE) == Com082::FLAG_IMMEDIATE,
                                          atn::math::DegreeToRadian(com->mAngle));
                    mAttentionChara = chara;
                }
                break;
            }
            }
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A7954: command 83, キャラペアアクション
void GameEventScript::ExecComPairAction(ExecResult& result, const gs::Command* command) {
    const Com083* com = static_cast<const Com083*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    CharaTask* target = GetChara(com->mTargetType, com->mTargetId);
    int value = GetValue(com->mValueType, com->mValue);
    if (com->mType == 0) {
        if (value == 1) {
            chara->SetCarriedChara(target, 1);
        } else {
            chara->SetCarriedChara(0, 1);
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A7BB0: command 84, カメラリセット
void GameEventScript::ExecComResetCamera(ExecResult& result, const gs::Command* command) {
    const Com084* com = static_cast<const Com084*>(command);
    if (GameTask::instance_ != 0) {
        GameTask::instance_->GetCamera().StartRollBack(com->mIsImmediate, 1, -1.0f);
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803A7C28: command 85, 海泳ぎ
void GameEventScript::ExecComSwimInSea(ExecResult& result, const gs::Command* command) {
    const Com085* com = static_cast<const Com085*>(command);
    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    if (player != 0) {
        if (com->mEnable != 0) {
            player->StartSwim();
        } else {
            player->ClearFlag(CharaTask::CHARA_FLAG_SWIM);
        }
    }
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803A7CC0: command 86, ショップ
void GameEventScript::ExecComShop(ExecResult& result, const gs::Command* command) {
    const Com086* com = static_cast<const Com086*>(command);
    if ((com->mFlags & Com086::FLAG_OPEN_PICTURES) == Com086::FLAG_OPEN_PICTURES) {
        if (GameUI::instance_ != 0) {
            GameUI::instance_->LoadTownPictures(com->mTown);
        }
    } else if ((com->mFlags & Com086::FLAG_CLOSE_PICTURES) == Com086::FLAG_CLOSE_PICTURES) {
        if (GameUI::instance_ != 0) {
            GameUI::instance_->CloseTownPictures();
        }
    } else if (GameTask::instance_ != 0) {
        if (com->mShopType == ShopBase::SHOP_TYPE_LIBRARY) {
            GameTask::instance_->OpenLibrary();
        } else if (com->mShopType != 5) {
            GameTask::instance_->OpenShop(com->mShopType, com->mShopNo, com->mTown);
        }
    }
    result.mWait = 1;
    result.mNext = GetNextCommand(com);
}

// 0x803A7D94: command 86, wait
void GameEventScript::WaitComShop(ExecResult& result, const gs::Command* command) {
    const Com086* com = static_cast<const Com086*>(command);
    int wait = 1;
    if ((com->mFlags & Com086::FLAG_OPEN_PICTURES) == Com086::FLAG_OPEN_PICTURES) {
        if (GameUI::instance_ != 0 && GameUI::instance_->IsLoadingTownPictures() == 0) {
            GameUI::instance_->StopTownPictures();
            GameUI::instance_->OpenTownPictures();
            wait = 0;
            if (TownTask::instance_ != 0 && TownTask::instance_->mMiniMap != 0) {
                TownTask::instance_->mMiniMap->SetEnable(0);
            }
        }
    } else if ((com->mFlags & Com086::FLAG_CLOSE_PICTURES) == Com086::FLAG_CLOSE_PICTURES) {
        if (GameUI::instance_ != 0 && GameUI::instance_->IsTownClosed()) {
            GameUI::instance_->ReleaseTownPictures();
            wait = 0;
            if (TownTask::instance_ != 0 && TownTask::instance_->mMiniMap != 0) {
                TownTask::instance_->mMiniMap->SetEnable(1);
            }
        }
    } else if (GameTask::instance_->GetState() != GameTask::STATE_SHOP) {
        wait = 0;
    }
    result.mNext = GetNextCommand(com);
    result.mWait = wait;
}

// 0x803A7EB8: command 87, 歌制御取得
void GameEventScript::ExecComGetSongControl(ExecResult& result, const gs::Command* command) {
    const Com087* com = static_cast<const Com087*>(command);
    int value = 0;
    if (SongManager::instance_ != 0) {
        switch (com->mInfo) {
        case SONG_INFO_STATE:
            value = SongManager::instance_->mState;
            break;
        case SONG_INFO_SONG_NO:
            value = SongManager::instance_->mSongNo;
            break;
        case SONG_INFO_DISTANCE:
            value = SongManager::instance_->mDistance.mEnd;
            break;
        case SONG_INFO_MIN_VOLUME:
            value = 100.0f * SongManager::instance_->GetMinVolume();
            break;
        case SONG_INFO_MAX_VOLUME:
            value = 100.0f * SongManager::instance_->GetMaxVolume();
            break;
        }
    }
    ChangeFlag(com->mFlagType, com->mFlagIndex, OPERATOR_SET, VALUE_NUMBER, value);
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803A7FBC: command 88, 歌制御設定
void GameEventScript::ExecComSetSongControl(ExecResult& result, const gs::Command* command) {
    const Com088* com = static_cast<const Com088*>(command);
    int value = GetValue(com->mValueType, com->mValue);
    if (SongManager::instance_ != 0) {
        switch (com->mType) {
        case SONG_INFO_STATE:
            SongManager::instance_->SetState(value);
            break;
        case SONG_INFO_SONG_NO:
            SongManager::instance_->SetSongNo(value);
            break;
        case SONG_INFO_POSITION: {
            GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
            const gs::WarpPoint* point = scene != 0 ? scene->FindPoint(value) : 0;
            if (point != 0) {
                SongManager::instance_->SetPosition(point->mPosition);
            }
            break;
        }
        case SONG_INFO_DISTANCE:
            SongManager::instance_->SetDistance(value);
            break;
        case SONG_INFO_MIN_VOLUME:
            SongManager::instance_->SetMinVolume(value / 100.0f);
            break;
        case SONG_INFO_MAX_VOLUME:
            SongManager::instance_->SetMaxVolume(value / 100.0f);
            break;
        case SONG_INFO_REDUCE_ENV_SE:
            SongManager::instance_->SetReduceEnvSe(value);
            break;
        }
    }
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803A81F8: command 89, インベントリ情報取得
void GameEventScript::ExecComGetInventoryInfo(ExecResult& result, const gs::Command* command) {
    const Com089* com = static_cast<const Com089*>(command);
    int value = 0;
    if (Inventory::instance_ != 0 && com->mInfo == 0) {
        value = Inventory::instance_->mMoney;
    }
    ChangeFlag(com->mFlagType, com->mFlagIndex, OPERATOR_SET, VALUE_NUMBER, value);
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803A8284: command 90, インベントリ情報設定
void GameEventScript::ExecComSetInventoryInfo(ExecResult& result, const gs::Command* command) {
    const Com090* com = static_cast<const Com090*>(command);
    int value = GetValue(com->mValueType, com->mValue);
    if (Inventory::instance_ != 0 && com->mType == 0) {
        if (BattleTask::instance_ != 0) {
            int money = value - Inventory::instance_->mMoney;
            if (money >= 0) {
                BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_GET_MONEY, 0, money, 0);
            } else {
                BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_LOST_MONEY, 0, -money, 0);
            }
            GameUI::instance_->StartItemGet(ITEM_MONEY, money, 1);
            atn::SE::Play(sSeNames[4], 1.0f, 0, -1);
        }
        Inventory::instance_->SetMoney(value);
    }
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803A83FC: command 91, リプレイ
void GameEventScript::ExecComReplay(ExecResult& result, const gs::Command* command) {
    if (GameTask::instance_ != 0) {
        GameTask::instance_->ForceReplay();
    }
    result.mWait = 0;
    result.mNext = GetNextCommand(command);
}

// 0x803A8464: command 92, 扉アクション
void GameEventScript::ExecComDoorAction(ExecResult& result, const gs::Command* command) {
    mComStep = 0;
    WaitComDoorAction(result, command);
}

// 0x803A8470: command 92, wait
void GameEventScript::WaitComDoorAction(ExecResult& result, const gs::Command* command) {
    const Com092* com = static_cast<const Com092*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    GimmickCommon* gimmick =
        GimmickManager::instance_ != 0 ? GimmickManager::instance_->FindGimmick(com->mGimmickId, com->mNo) : 0;
    int wait = 1;
    switch (mComStep) {
    case 0:
        if (((com->mFlags & Com092::FLAG_MOVE) == Com092::FLAG_MOVE ||
             (com->mFlags & Com092::FLAG_TURN) == Com092::FLAG_TURN) && chara != 0 && gimmick != 0) {
            if ((com->mFlags & Com092::FLAG_WARP_POINT) == Com092::FLAG_WARP_POINT) {
                chara->MoveToWarpPoint(com->mPointId, 0);
            } else {
                atn::Vector3 direction(0.0f, 0.0f, 1.0f);
                direction.Transform(atn::RotMatrix('y', gimmick->mRotation.y));
                atn::Vector3 side(gimmick->GetInfo(9), 0.0f, 0.0f);
                side.Transform(atn::RotMatrix('y', gimmick->mRotation.y));
                atn::Vector3 toChara = chara->GetPosition() - gimmick->GetPosition();
                toChara.y = 0.0f;
                if (!(atn::Abs(toChara.GetSquareLength()) < FLT_EPSILON)) {
                    toChara.Normalize();
                }
                bool front = direction.Dot(toChara) >= 0.0f;
                if (!front) {
                    direction.Transform(atn::RotMatrix('y', (float)M_PI));
                }
                float distance = 11.0f;
                switch (com->mType) {
                case 4:
                    distance = 5.0f;
                    break;
                case 5:
                    distance = 7.0f;
                    break;
                }
                atn::Vector3 position = gimmick->GetPosition() + direction * distance;
                atn::ColliResult entry;
                atn::Vector3 height(0.0f, 5.0f, 0.0f);
                if ((com->mFlags & Com092::FLAG_MOVE) == Com092::FLAG_MOVE) {
                    if (atn::ColliList::instance_->FindSegmentHit(&entry,
                                                                  gimmick->GetPosition() + direction * 12.0f + height,
                                                                  gimmick->GetPosition() + height,
                                                                  atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                        position = entry.mPosition + direction * distance;
                    }
                    position.y = chara->GetPosition().y;
                } else {
                    position = chara->GetPosition();
                }
                position += side;
                height.Set(0.0f, 12.0f, 0.0f);
                if (atn::ColliList::instance_->FindSegmentHit(&entry, position + height, position - height * 2.0f,
                                                              atn::ColliList::QUERY_NO_CHARA, 0,
                                                 0)) {
                    position = entry.mPosition;
                }
                float rotationY = gimmick->mRotation.y;
                if (!front) {
                    rotationY += (float)M_PI;
                }
                chara->MoveToPosition(position, CharaPointMove::FLAG_NO_PUSH, (float)M_PI + rotationY, 3.0f);
            }
            mComFrame = 0;
        }
        if ((com->mFlags & (Com092::FLAG_WAIT | Com092::FLAG_LOCK)) == (Com092::FLAG_WAIT | Com092::FLAG_LOCK)) {
            LockPlayer();
        }
        mComStep++;
        // fall through
    case 1:
        if (((com->mFlags & Com092::FLAG_MOVE) == Com092::FLAG_MOVE ||
             (com->mFlags & Com092::FLAG_TURN) == Com092::FLAG_TURN) && chara != 0 &&
             chara->mPointMove.IsStopped() == 0) {
            mComFrame++;
            atn::Vector3 move = chara->mPointMove.mTargetPosition - chara->GetPosition();
            if (0.0f < move.GetSquareLength() && move.GetSquareLength() < 25.0f) {
                chara->SetPosition(
                    chara->GetPosition() + move.GetNormalize() * (chara->mInertia < 0.5f ? chara->mInertia : 0.5f));
            }
            if (mComFrame < 90) {
                break;
            }
            chara->StopPointMove();
        }
        mComStep++;
        // fall through
    case 2:
        if (chara != 0) {
            switch (com->mType) {
            case 1:
                if (chara->HasMainArms()) {
                    chara->StartOneMotion(MOTION_ID::CH_WTA02, 0, 0, -1.0f, -1.0f);
                } else {
                    chara->StartOneMotion(MOTION_ID::CH_WTN02, 0, 0, -1.0f, -1.0f);
                }
                break;
            case 2:
                if (chara->HasMainArms()) {
                    chara->StartOneMotionTransition(MOTION_ID::CH_WTA02_02, chara->GetDirection() * -13.0f);
                } else {
                    chara->StartOneMotionTransition(MOTION_ID::CH_WTN02_02, chara->GetDirection() * -13.0f);
                }
                break;
            case 3:
                if (chara->HasMainArms()) {
                    chara->StartOneMotion(MOTION_ID::CH_WTA02_01, 0, 0, -1.0f, -1.0f);
                } else {
                    chara->StartOneMotion(MOTION_ID::CH_WTN02_01, 0, 0, -1.0f, -1.0f);
                }
                break;
            case 4: {
                chara->StartOneMotionTransition(MOTION_ID::CH_WTA02_04, chara->GetDirection() * 2.5f);
                break;
            }
            case 5: {
                chara->StartOneMotionTransition(MOTION_ID::CH_WTA02_05, chara->GetDirection() * 0.0f);
                break;
            }
            }
        }
        mComStep++;
        // fall through
    case 3: {
        int trigger = 0;
        if (chara != 0 && chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
            chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_ONE_MOTION) {
            switch (com->mType) {
            case 0:
                trigger = 1;
                break;
            case 1:
                if (chara->GetModel()->GetMotionFrame(0) >= 16.0f) {
                    trigger = 1;
                }
                break;
            case 2:
                if (chara->GetModel()->GetMotionFrame(0) >= 23.0f) {
                    trigger = 1;
                }
                break;
            case 3:
                if (chara->GetModel()->GetMotionFrame(0) >= 23.0f) {
                    trigger = 1;
                }
                break;
            case 4:
            case 5:
                if (chara->GetModel()->GetMotionFrame(0) >= 5.0f) {
                    trigger = 1;
                }
                break;
            }
        } else {
            trigger = 1;
        }
        if (!trigger) {
            break;
        }
        if (gimmick != 0 && com->mTrigger != Com092::TRIGGER_NONE) {
            gmk::ScriptParam param;
            if (gimmick->GetKind() == GimmickCommon::KIND_AUTOMATIC_DOOR) {
                param.mState = 3;
                if (com->mTrigger == Com092::TRIGGER_HALF_OPEN) {
                    param.mState = 4;
                }
            } else if (gimmick->GetKind() == GimmickCommon::KIND_MOTION_OBJECT) {
                param.mState = 3;
                if (gimmick->GetId() == 28085 || gimmick->GetId() == 28087) {
                    param.mState = 2;
                }
            } else {
                param.mState = 3;
            }
            gimmick->ScriptTrigger(&param);
        }
        mComStep++;
        // fall through
    }
    case 4:
        if (chara != 0 && chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
            chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_ONE_MOTION &&
            chara->GetModel()->GetMotionFrame(0) < chara->GetModel()->GetMotionEndFrame(0)) {
            break;
        }
        mComStep++;
        // fall through
    case 5:
        if ((com->mFlags & Com092::FLAG_WAIT) == Com092::FLAG_WAIT && com->mTrigger != Com092::TRIGGER_NONE) {
            if (gimmick != 0) {
                if (gimmick->GetInfo(0) > 0) {
                    wait = 0;
                }
            } else {
                wait = 0;
            }
        } else {
            wait = 0;
        }
        break;
    }
    if (wait == 0 &&
        (com->mFlags & (Com092::FLAG_WAIT | Com092::FLAG_LOCK)) == (Com092::FLAG_WAIT | Com092::FLAG_LOCK)) {
        UnlockPlayer();
    }
    result.mNext = GetNextCommand(com);
    result.mWait = wait;
}

// 0x803A90E8: command 93, タイトルに戻る
void GameEventScript::ExecComReturnToTitle(ExecResult& result, const gs::Command* command) {
    GameTask::instance_->ReturnToTitle();
    PlayerManager::instance_->GetCharaTop()->SetControlMode(CharaTask::CONTROL_MODE_NONE);
    result.mNext = 0;
    result.mWait = 1;
}

// 0x803A9138: command 94, エレベーター開始
void GameEventScript::ExecComStartElevator(ExecResult& result, const gs::Command* command) {
    mComStep = 0;
    mComWork0 = 60;
    WaitComStartElevator(result, command);
}

// 0x803A914C: command 94, wait
void GameEventScript::WaitComStartElevator(ExecResult& result, const gs::Command* command) {
    const Com094* com = static_cast<const Com094*>(command);
    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    int wait = 1;
    switch (mComStep) {
    case 0:
        if ((com->mFlags & ELEVATOR_LOCK_PLAYER) == ELEVATOR_LOCK_PLAYER) {
            LockPlayer();
        }
        if ((com->mFlags & ELEVATOR_NO_MOVE) != ELEVATOR_NO_MOVE && player != 0) {
            player->MoveToWarpPoint(com->mPointId, 0);
        }
        mComStep++;
        // fall through
    case 1:
        if ((com->mFlags & ELEVATOR_NO_MOVE) != ELEVATOR_NO_MOVE && player != 0 &&
            player->mPointMove.IsStopped() == 0) {
            break;
        }
        if ((com->mFlags & ELEVATOR_NO_CAMERA_WAIT) != ELEVATOR_NO_CAMERA_WAIT && GameTask::Order() != 0 &&
            GameTask::Order()->GetCamera().IsModeChanged()) {
            break;
        }
        mComStep++;
        // fall through
    case 2:
        if (GameTask::Order() != 0 && (com->mFlags & ELEVATOR_NO_FADE) != ELEVATOR_NO_FADE) {
            GameTask::Order()->StartFadeColor(0xFF000000, mComWork0 - 5, 5, -9.0f);
        }
        if ((com->mFlags & ELEVATOR_NO_SOUND) != ELEVATOR_NO_SOUND) {
            PlayEventSe(sDoorOpenSeNames[com->mDoorType][com->mSide], 1.0f);
        }
        mComFrame = 0;
        mComStep++;
        // fall through
    case 3:
        if (GameTask::Order() != 0 &&
            ((com->mFlags & ELEVATOR_NO_FADE) != ELEVATOR_NO_FADE ||
             (com->mFlags & ELEVATOR_NO_CAMERA_MOVE) != ELEVATOR_NO_CAMERA_MOVE)) {
            if ((com->mFlags & ELEVATOR_NO_CAMERA_MOVE) != ELEVATOR_NO_CAMERA_MOVE &&
                (com->mFlags & ELEVATOR_NO_CAMERA_MOVE_2) != ELEVATOR_NO_CAMERA_MOVE_2) {
                GameTask* game = GameTask::Order();
                GameCamera::ProgramOffset offset;
                float rate = (1.0f - cosf((float)M_PI * ((float)mComFrame / mComWork0) / 2.0f)) / 2.0f;
                float move = game->GetCamera().mCamera.GetLength() / 3.0f;
                // Always true, tested above.
                if ((com->mFlags & ELEVATOR_NO_CAMERA_MOVE_2) != ELEVATOR_NO_CAMERA_MOVE_2) {
                    if (com->mSide == 1) {
                        move *= -1.0f;
                    }
                    offset.mTarget.Set(0.0f, rate * move, 0.0f);
                } else {
                    if (com->mSide == 0) {
                        move *= -1.0f;
                    }
                    offset.mPosition.Set(0.0f, 0.7f * (rate * move), 0.0f);
                    offset.mTarget.Set(0.0f, rate * move, 0.0f);
                }
                game->GetCamera().SetProgramOffset(offset);
            }
            mComFrame++;
            if (mComFrame < mComWork0) {
                break;
            }
        }
        mComStep++;
        // fall through
    case 4:
        if (GameTask::Order() != 0) {
            GameTask::Order()->GetCamera().ClearProgramOffset();
        }
        if ((com->mFlags & ELEVATOR_LOCK_PLAYER) == ELEVATOR_LOCK_PLAYER) {
            UnlockPlayer();
        }
        wait = 0;
        break;
    }
    result.mNext = GetNextCommand(com);
    result.mWait = wait;
}

// 0x803A9558: command 95, エレベーター終了
void GameEventScript::ExecComEndElevator(ExecResult& result, const gs::Command* command) {
    mComStep = 0;
    mComWork0 = 60;
    WaitComEndElevator(result, command);
}

// 0x803A956C: command 95, wait
void GameEventScript::WaitComEndElevator(ExecResult& result, const gs::Command* command) {
    const Com095* com = static_cast<const Com095*>(command);
    int wait = 1;
    switch (mComStep) {
    case 0:
        if ((com->mFlags & ELEVATOR_LOCK_PLAYER) == ELEVATOR_LOCK_PLAYER) {
            LockPlayer();
        }
        if (GameTask::instance_ != 0 && GameTask::instance_->mFadeState == GameTask::FADE_COLOR) {
            GameTask::instance_->StartFadeIn(mComWork0, 0, 0.00001f);
        }
        mComFrame = 0;
        mComStep++;
        // fall through
    case 1: {
        GameTask* game = GameTask::instance_;
        if (game != 0 && (com->mFlags & ELEVATOR_NO_CAMERA_MOVE) != ELEVATOR_NO_CAMERA_MOVE &&
            (com->mFlags & ELEVATOR_NO_CAMERA_MOVE_2) != ELEVATOR_NO_CAMERA_MOVE_2) {
            GameCamera::ProgramOffset offset;
            float rate = 1.0f - sinf((float)M_PI * ((float)mComFrame / mComWork0) / 2.0f);
            float move = game->GetCamera().mCamera.GetLength() / 3.0f;
            // Always true, tested above.
            if ((com->mFlags & ELEVATOR_NO_CAMERA_MOVE_2) != ELEVATOR_NO_CAMERA_MOVE_2) {
                if (com->mSide == 1) {
                    move *= -1.0f;
                }
                offset.mTarget.Set(0.0f, rate * move, 0.0f);
            } else {
                if (com->mSide == 0) {
                    move *= -1.0f;
                }
                offset.mPosition.Set(0.0f, rate * move, 0.0f);
                offset.mTarget.Set(0.0f, 0.7f * (rate * move), 0.0f);
            }
            game->GetCamera().SetProgramOffset(offset);
            mComFrame++;
            if (mComFrame < mComWork0) {
                break;
            }
        }
        mComStep++;
        // fall through
    }
    case 2:
        GameTask* game = GameTask::instance_;
        if (game != 0) {
            game->GetCamera().ClearProgramOffset();
            game->SetShake(30, 0.1f, 0.2f);
        }
        if ((com->mFlags & ELEVATOR_NO_SOUND) != ELEVATOR_NO_SOUND) {
            PlayEventSe(sDoorCloseSeNames[com->mDoorType][com->mSide], 1.0f);
        }
        if ((com->mFlags & ELEVATOR_LOCK_PLAYER) == ELEVATOR_LOCK_PLAYER) {
            UnlockPlayer();
        }
        wait = 0;
        break;
    }
    result.mNext = GetNextCommand(com);
    result.mWait = wait;
}

// 0x803A98C4: command 96, マップチェンジ準備
void GameEventScript::ExecComPrepareMapChange(ExecResult& result, const gs::Command* command) {
    const Com096* com = static_cast<const Com096*>(command);
    mComStep = 0;
    mComWork0 = (com->mFlags & Com096::FLAG_SLOW_WALK) == Com096::FLAG_SLOW_WALK ? 45 : 25;
    WaitComPrepareMapChange(result, command);
}

// 0x803A98EC: command 96, wait
void GameEventScript::WaitComPrepareMapChange(ExecResult& result, const gs::Command* command) {
    const Com096* com = static_cast<const Com096*>(command);
    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    int wait = 1;
    switch (mComStep) {
    case 0:
        if ((com->mFlags & Com096::FLAG_NO_MOVE) != Com096::FLAG_NO_MOVE && player != 0) {
            player->MoveToWarpPoint(com->mPointId, 0);
        }
        if ((com->mFlags & Com096::FLAG_NO_FADE) != Com096::FLAG_NO_FADE && GameTask::instance_ != 0) {
            GameTask::instance_->StartFadeColor(0xFF000000, mComWork0 - 5, 5, -9.0f);
        }
        if ((com->mFlags & Com096::FLAG_SLOW_WALK) == Com096::FLAG_SLOW_WALK) {
            mComWork1 = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_ELZA_WALK_SPEED);
            GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_ELZA_WALK_SPEED, 1, 0);
        }
        if ((com->mFlags & Com096::FLAG_KEEP_CAMERA) != Com096::FLAG_KEEP_CAMERA && GameTask::instance_ != 0) {
            GameTask::instance_->mUpdateCamera = 0;
        }
        if (player != 0 && player->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
            (player->GetCtrlModeSub() == CharaTask::CTRL_SUB_LADDER ||
             player->GetCtrlModeSub() == CharaTask::CTRL_SUB_ALLEY_WAY)) {
            player->mAutoClimb = 1;
        }
        mComFrame = 0;
        mComStep++;
        if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0 &&
            (com->mFlags & Com096::FLAG_NO_MOVE) != Com096::FLAG_NO_MOVE) {
            int stopSound = 0;
            const MapTask* map = GameTask::instance_->GetCurrentMap();
            if (map->GetMapType() == MapTask::MAP_TYPE_TOWN && ((map->GetMapId() == 1 && com->mPointId == 105) ||
                                    (map->GetMapId() == 2 && com->mPointId == 25) ||
                                    (map->GetMapId() == 3 && com->mPointId == 17) ||
                                    (map->GetMapId() == 6 && com->mPointId == 72))) {
                stopSound = 1;
            }
            if (stopSound) {
                if (GameBgm::instance_ != 0) {
                    GameBgm::instance_->ChangeBgm(0, 1.0f, 45, 1, 0);
                }
                if (EnvSeManager::instance_ != 0) {
                    EnvSeManager::instance_->FadeOutAll();
                }
            }
        }
        // fall through
    case 1:
        if ((com->mFlags & Com096::FLAG_NO_MOVE) != Com096::FLAG_NO_MOVE ||
            (com->mFlags & Com096::FLAG_NO_FADE) != Com096::FLAG_NO_FADE) {
            if ((com->mFlags & Com096::FLAG_NO_FADE) != Com096::FLAG_NO_FADE) {
                mComFrame++;
                if (mComFrame < mComWork0) {
                    break;
                }
            } else if (player->mPointMove.IsStopped() == 0) {
                break;
            }
        }
        mComStep++;
        // fall through
    case 2:
        if ((com->mFlags & Com096::FLAG_SLOW_WALK) == Com096::FLAG_SLOW_WALK && GameTask::instance_ != 0) {
            GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_ELZA_WALK_SPEED, mComWork1, 0);
        }
        if ((com->mFlags & Com096::FLAG_KEEP_CAMERA) != Com096::FLAG_KEEP_CAMERA && GameTask::instance_ != 0) {
            GameTask::instance_->mUpdateCamera = 1;
        }
        if ((com->mFlags & Com096::FLAG_NO_MOVE) != Com096::FLAG_NO_MOVE && player != 0) {
            player->StopPointMove();
        }
        if (player != 0 && player->GetAutoClimb()) {
            player->mAutoClimb = 0;
        }
        wait = 0;
        break;
    }
    result.mNext = GetNextCommand(com);
    result.mWait = wait;
}

// 0x803A9C40: command 97, 宝箱アクション
void GameEventScript::ExecComTreasureAction(ExecResult& result, const gs::Command* command) {
    const Com097* com = static_cast<const Com097*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    mComStep = 0;
    mComWork0 = 0;
    if (chara != 0) {
        mComWork0 = (chara->mCharaFlags & CharaTask::CHARA_FLAG_INVINCIBLE) != 0;
        mComWork1 = (chara->GetStatus()->mCondition & CharaStatus::COND_INVINCIBLE) != 0;
        chara->GetStatus()->ClearCondition(0xFFFFFFFF);
        chara->ClearConditionEffect();
        chara->SetFlag(CharaTask::CHARA_FLAG_INVINCIBLE);
        chara->GetStatus()->SetCondition(CharaStatus::COND_INVINCIBLE, 0);
    }
    WaitComTreasureAction(result, command);
}

// Number of the box that started the page, -1 if something else did.
inline int GameEventScript::GetEventBoxId() const {
    return mTriggerType == TRIGGER_EVENT_BOX ? mId : -1;
}

// 0x803A9DBC: command 97, wait
void GameEventScript::WaitComTreasureAction(ExecResult& result, const gs::Command* command) {
    const Com097* com = static_cast<const Com097*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    const gs::EventBox* box = mScene->FindEventBox(GetEventBoxId());
    if ((box == 0 || box->mHasTreasure == 0 || box->mTreasureNo <= 0) &&
        (com->mFlags & Com097::FLAG_BOX_OF_PAGE) != Com097::FLAG_BOX_OF_PAGE) {
        box = mScene->FindEventBox(com->mNo);
    }
    const db::TreasureTable* treasure =
        db::GetTreasureTable(box != 0 && box->mHasTreasure != 0 ? box->mTreasureNo : -1);
    int gimmickId = 0;
    int gimmickNo = 0;
    if ((com->mFlags & Com097::FLAG_BOX_OF_PAGE) != Com097::FLAG_BOX_OF_PAGE) {
        gimmickId = com->mGimmickId;
        gimmickNo = com->mNo;
    } else if (treasure != 0 && box != 0) {
        gimmickId = 21000 + treasure->mGimmickNo;
        gimmickNo = box->mId;
    }
    GimmickCommon* gimmick =
        GimmickManager::instance_ != 0 ? GimmickManager::instance_->FindGimmick(gimmickId, gimmickNo) : 0;
    int wait = 1;
    switch (mComStep) {
    case 0:
        if (((com->mFlags & Com097::FLAG_MOVE) == Com097::FLAG_MOVE ||
             (com->mFlags & Com097::FLAG_TURN) == Com097::FLAG_TURN) && chara != 0 && gimmick != 0) {
            float distance = 6.0f;
            atn::Vector3 direction(0.0f, 0.0f, 1.0f);
            direction.Transform(atn::RotMatrix('y', gimmick->mRotation.y));
            atn::Vector3 position = gimmick->GetPosition() + direction * distance;
            if ((com->mFlags & Com097::FLAG_MOVE) == Com097::FLAG_MOVE) {
                atn::ColliResult entry;
                atn::Vector3 height(0.0f, 5.0f, 0.0f);
                if (atn::ColliList::instance_->FindSegmentHit(&entry,
                                                              gimmick->GetPosition() + direction * 20.0f + height,
                                                              gimmick->GetPosition() + height,
                                                              atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                    position = entry.mPosition + direction * distance;
                }
                position.y = chara->GetPosition().y;
            } else {
                position = chara->GetPosition();
            }
            float rotationY = gimmick->mRotation.y;
            chara->MoveToPosition(position, 0, (float)M_PI + rotationY, 3.0f);
            mComFrame = 0;
        }
        if ((com->mFlags & Com097::FLAG_LOCK) == Com097::FLAG_LOCK) {
            LockPlayer();
        }
        mComStep++;
        // fall through
    case 1:
        if (((com->mFlags & Com097::FLAG_MOVE) == Com097::FLAG_MOVE ||
             (com->mFlags & Com097::FLAG_TURN) == Com097::FLAG_TURN) && chara != 0 &&
             chara->mPointMove.IsStopped() == 0) {
            if (++mComFrame < 90) {
                break;
            }
            chara->StopPointMove();
        }
        mComStep++;
        // fall through
    case 2:
        if (gimmick != 0 && com->mTrigger != Com097::TRIGGER_NONE) {
            gmk::ScriptParam param(3);
            if (com->mTrigger == Com097::TRIGGER_CLOSE) {
                param.mState = 5;
            }
            gimmick->ScriptTrigger(&param);
        }
        if (chara != 0 && com->mType == 1) {
            chara->StartOneMotion(MOTION_ID::CH_ITN03, 0, 0, -1.0f, -1.0f);
        }
        mComStep++;
        // fall through
    case 3:
        if (chara != 0 && chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
            chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_ONE_MOTION &&
            chara->GetModel()->GetMotionFrame(0) < chara->GetModel()->GetMotionEndFrame(0)) {
            break;
        }
        mComStep++;
        // fall through
    case 4:
        if (gimmick != 0) {
            if (gimmick->GetState() == 1 || gimmick->GetState() == 4) {
                wait = 0;
            }
        } else {
            wait = 0;
        }
        break;
    }
    if (wait == 0) {
        int found = 0;
        if ((com->mFlags & Com097::FLAG_GIVE_ITEM) == Com097::FLAG_GIVE_ITEM) {
            int itemId;
            int num;
            int success;
            found = Inventory::instance_->AddTreasureBoxItem(com->mTreasureId, 1, -1, 0, 0, &itemId, &num, &success);
            if (found) {
                GameUI::instance_->StartItemGet(itemId, num, success);
            }
        } else if (treasure != 0) {
            found = 1;
            gimmick->Slot24(1, 0);
        }
        if (found) {
            atn::SE::Play(sSeNames[4], 1.0f, 0, -1);
        }
        if (treasure != 0 && treasure->mFlagNo > 0 && GameTask::instance_ != 0) {
            GameTask::instance_->SetGlobalFlag(treasure->mFlagNo, 1, 0);
        }
        if ((com->mFlags & Com097::FLAG_LOCK) == Com097::FLAG_LOCK) {
            UnlockPlayer();
        }
        if (chara != 0) {
            if (mComWork0 != 0) {
                chara->SetFlag(CharaTask::CHARA_FLAG_INVINCIBLE);
            } else {
                chara->ClearFlag(CharaTask::CHARA_FLAG_INVINCIBLE);
            }
            if (mComWork1 != 0) {
                chara->GetStatus()->SetCondition(CharaStatus::COND_INVINCIBLE, 0);
            } else {
                chara->GetStatus()->ClearCondition(CharaStatus::COND_INVINCIBLE);
            }
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = wait;
}

// 0x803AA5E4: command 98, モデルコンストレイン
void GameEventScript::ExecComConstrainModel(ExecResult& result, const gs::Command* command) {
    const Com098* com = static_cast<const Com098*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
    if (chara != 0 && scene != 0) {
        gs::ConstrainModel* model = scene->FindConstrainModel(com->mModelId);
        char name[0x100];
        if (model != 0) {
            if (com->mRelease == 0) {
                const atn::Model* charaModel = chara->GetModel();
                memset(name, 0, sizeof(name));
                memcpy(name, com->mNodeName, sizeof(com->mNodeName));
                int nodeNo = charaModel->GetNodeNoByName(name, 0);
                if (nodeNo < 0) {
                    char text[0x100];
                    sprintf(text, "ConstrainModel node not found! <%s>", name);
                    atn::ErrorMessage::instance_->AddError(text);
                }
                model->mVisible = !chara->IsFreezeTask();
                model->mTask = chara;
                model->mMatrix = charaModel->GetNodeMatrix(nodeNo);
                model->mRotation = com->mRotation;
            } else {
                model->mVisible = 0;
                model->mTask = 0;
                model->mMatrix = 0;
            }
        } else {
            char text[0x100];
            // BUG: name is not set here.
            sprintf(text, "ConstrainModel model not found! <%s>", name);
            atn::ErrorMessage::instance_->AddError(text);
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803AA82C: command 99, キャラクター読み込み
void GameEventScript::ExecComLoadChara(ExecResult& result, const gs::Command* command) {
    const Com099* com = static_cast<const Com099*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    if (chara != 0) {
        chara->mTexturesLoaded = 1;
        chara->GetModel()->LoadTexturesOrSkip(0);
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803AA954: command 100, キャラクター解放
void GameEventScript::ExecComReleaseChara(ExecResult& result, const gs::Command* command) {
    const Com100* com = static_cast<const Com100*>(command);
    CharaTask* chara = GetChara(com->mCharaType, com->mCharaId);
    if (chara != 0) {
        chara->mReleaseTextures = 1;
        chara->mTexturesLoaded = 0;
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803AAA74: command 101, マップリンク開く
void GameEventScript::ExecComOpenMapLink(ExecResult& result, const gs::Command* command) {
    const Com101* com = static_cast<const Com101*>(command);
    if (GameTask::instance_ != 0) {
        GameTask::instance_->OpenFieldMenu(2, com->mPageParam);
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803AAAE4: command 102, 経験値
void GameEventScript::ExecComExp(ExecResult& result, const gs::Command* command) {
    const Com102* com = static_cast<const Com102*>(command);
    if (GameTask::instance_ != 0 && !GameTask::instance_->IsRevisitedDungeon()) {
        const db::CharaIdTable* table = db::GetCharaIdTableFromCharaId(com->mCharaId);
        const CharaParam* param = table != 0 ? db::GetCharaParam(table->mParamName) : 0;
        if (param != 0) {
            const db::ChapterTable* chapter = GameTask::instance_ != 0 ? GameTask::instance_->mChapterTable : 0;
            int bonus = 0;
            if (Config::instance_->GetPlayerConfig().mLevelCorrection != 0 &&
                db::GetGrowthCurve(param->mGrowthCurveId) != 0 && chapter != 0) {
                const Config::DifficultyInfo& difficulty =
                    Config::instance_->mDifficulty[Config::instance_->mCurrentLevel];
                bonus = (int)(chapter->mAddLevel * difficulty.mLevelMul + 0.2f);
                bonus += difficulty.mLevelAdd;
            }
            int level = param->mLv;
            int starNum = param->mStarNum;
            if (GameTask::instance_ != 0 && GameTask::instance_->mChapterTable != 0) {
                level = param->mLevelAdd + GameTask::instance_->GetAdditionalLevel();
            }
            Inventory::instance_->AddExp(0, level + bonus, starNum, 0, 1.0f);
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803AAC60: command 103, マップエリア設定
void GameEventScript::ExecComSetMapArea(ExecResult& result, const gs::Command* command) {
    const Com103* com = static_cast<const Com103*>(command);
    MapTask* map = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentMap() : 0;
    if (map != 0) {
        int num = map->GetAreaCount();
        if (num > 0) {
            int area = com->mArea % num;
            float speed = 1.0f;
            if (com->mFrame > 0) {
                speed /= com->mFrame;
            }
            GameTask::instance_->GetCurrentMap()->ChangeArea(area, com->mAlpha, speed);
        }
    }
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803AAD58: command 104, マップ名表示
void GameEventScript::ExecComShowMapName(ExecResult& result, const gs::Command* command) {
    const Com104* com = static_cast<const Com104*>(command);
    GameUI::instance_->ShowPlaceName((com->mFlags & Com104::FLAG_HIDE) != Com104::FLAG_HIDE, com->mPlaceName, 45);
    result.mNext = GetNextCommand(com);
    result.mWait = 0;
}

// 0x803AADCC: command 105, チャプターIF開始
void GameEventScript::ExecComStartChapterIf(ExecResult& result, const gs::Command* command) {
    const Com105* com = static_cast<const Com105*>(command);
    result.mWait = 0;
    int chapter = GameTask::instance_ != 0 ? GameTask::instance_->GetChapterNo() : 0;
    if (com->mFirst <= chapter && chapter <= com->mLast) {
        result.mNext = GetNextCommand(com);
        return;
    }
    result.mNext = FindEnd(com);
}

// 0x803AAF74: command 106, PICK情報設定
void GameEventScript::ExecComSetPickInfo(ExecResult& result, const gs::Command* command) {
    const Com106* com = static_cast<const Com106*>(command);
    int value = GetValue(com->mValueType, com->mValue);
    if (com->mType == 1 && GameUI::instance_ != 0 && value == 0) {
        GameUI::instance_->StartCenterMessage(GameUI::NOTICE_INCOMING_ENEMY, 30, 0);
    }
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803AB06C: command 107, 2D表示
void GameEventScript::ExecComShow2D(ExecResult& result, const gs::Command* command) {
    const Com107* com = static_cast<const Com107*>(command);
    switch (com->mType) {
    case Com107::SHOW_STRONG_ENEMY:
        GameUI::instance_->StartCenterMessage(GameUI::NOTICE_STRONG_ENEMY, 0, 0);
        break;
    case Com107::SHOW_MUSIC_NAME:
        GameUI::instance_->StartMusicName();
        break;
    case Com107::SHOW_INCOMING_ENEMY:
        GameUI::instance_->StartCenterMessage(GameUI::NOTICE_INCOMING_ENEMY, 0, 0);
        break;
    case Com107::SHOW_ARENA_CLEAR:
        GameUI::instance_->StartArenaClear();
        break;
    case Com107::SHOW_FRIENDS_RESET:
        GameUI::instance_->ResetFriends();
        break;
    }
    result.mWait = 0;
    result.mNext = GetNextCommand(com);
}

// 0x803AB144: command 108, キャラクター選択
void GameEventScript::ExecComSelectChara(ExecResult& result, const gs::Command* command) {
    const Com108* com = static_cast<const Com108*>(command);
    GameTask::instance_->OpenSelectMember(com->mPlaceId, com->mIsGlobalFlag, com->mFlagNo);
    result.mWait = 1;
    result.mNext = GetNextCommand(com);
}

// 0x803AB1B0: command 108, wait
void GameEventScript::WaitComSelectChara(ExecResult& result, const gs::Command* command) {
    int wait = 1;
    if (GameTask::instance_ != 0 && GameTask::instance_->GetState() != GameTask::STATE_SELECT_MEMBER) {
        wait = 0;
    }
    result.mNext = GetNextCommand(command);
    result.mWait = wait;
}

// 0x803AB1F4: command 109, セーブ画面開く
void GameEventScript::ExecComOpenSave(ExecResult& result, const gs::Command* command) {
    const Com109* com = static_cast<const Com109*>(command);
    GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_SAVE_TYPE, com->mSaveType, 0);
    GameTask::instance_->OpenSaveLoadMenu(1);
    result.mWait = 1;
    result.mNext = GetNextCommand(com);
}

// 0x803AB26C: command 109, wait
void GameEventScript::WaitComOpenSave(ExecResult& result, const gs::Command* command) {
    const Com109* com = static_cast<const Com109*>(command);
    int wait = 1;
    if (MenuSaveTask::instance_ == 0) {
        if (gSavedSlot >= 0) {
            ChangeFlag(com->mFlagType, com->mFlagIndex, OPERATOR_SET, VALUE_NUMBER, 1);
        } else {
            ChangeFlag(com->mFlagType, com->mFlagIndex, OPERATOR_SET, VALUE_NUMBER, 0);
        }
        GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_SAVE_TYPE, 0, 0);
        wait = 0;
    }
    result.mNext = GetNextCommand(com);
    result.mWait = wait;
}

// 0x803AB328: command 110, 街に戻る
void GameEventScript::ExecComReturnToTown(ExecResult& result, const gs::Command* command) {
    GameTask::instance_->ReturnToTown();
    result.mWait = 1;
    result.mNext = 0;
}

// 0x803AB368: command 110, wait
void GameEventScript::WaitComReturnToTown(ExecResult& result, const gs::Command* command) {
    result.mNext = 0;
    result.mWait = 1;
}

// 0x803AB37C
void GameEventScript::RemovePointMove(const CharaTask* chara) {
    for (unsigned int i = 0; i < mPointMoves.size(); i++) {
        if (mPointMoves[i].mChara == chara) {
            mPointMoves.erase(mPointMoves.begin() + i);
            break;
        }
    }
}

// 0x803AB428
void GameEventScript::WritePageLog(const atn::SimpleArray<EventScriptState>& states) {
    for (unsigned int i = 0; i < states.size(); i++) {
        const EventScriptState& state = states[i];
        if (state.mOldPage != state.mNewPage) {
            char text[0x100];
            char change[0x100];
            if (state.mOldPage == -1) {
                sprintf(change, "START Page%d\0", state.mNewPage + 1);
            } else if (state.mNewPage == -1) {
                sprintf(change, "END\0");
            } else {
                sprintf(change, "Page%d -> %d", state.mOldPage + 1, state.mNewPage + 1);
            }
            sprintf(text, "%d,%s,%d,ページ切り替え,%s,\0", mFrame, sTriggerNames[state.mTrigger], state.mId, change);
            mLog.push_back(std::string(text));
        }
    }
}

GameEventScript::EventScriptState::EventScriptState()
    : mUnk00(0), mTrigger(0), mId(0), mUnk0C(0), mOldPage(-1), mNewPage(-1) {}

// 0x803AB96C
void GameEventScript::WriteFlagLog(int isGlobal, int index, int oldValue, int newValue) {
    if (mRecordLog != 0) {
        char text[0x100];
        sprintf(text, "%d,None,0,外部からフラグ変更,None,None,%s%d = %d,%s%d: %d -> %d,\0", mFrame,
                sFlagTypeNames[isGlobal], index, newValue, sFlagTypeNames[isGlobal], index, oldValue, newValue);
        mLog.push_back(std::string(text));
    }
}

// 0x803ABE54
bool IsSightClear(const atn::Vector3& start, const atn::Vector3& end, float radius) {
    atn::Segment line;
    line.mStart = start;
    line.mEnd = end;
    float length = line.mEnd.GetDistance(line.mStart);
    if (!(atn::Abs(length) < FLT_EPSILON)) {
        line.mEnd -= line.mStart;
        line.mEnd.Normalize();
        line.mEnd *= length - radius;
        line.mEnd += line.mStart;
    }
    if (length > 1.5f * radius &&
        atn::ColliList::GetInstance()->FindSegmentHitPosition(0, line.mStart, line.mEnd,
                                                              atn::ColliAttribute::FLAG_PASS_SIGHT |
                                                              atn::ColliList::QUERY_NO_CHARA, 0, 0) == 0) {
        return true;
    }
    return false;
}

// 0x803ABFD4
bool GameEventScript::CancelPointMove(const CharaTask* chara) {
    for (unsigned int i = 0; i < mPointMoves.size(); i++) {
        if (mPointMoves[i].mChara == chara) {
            mPointMoves.erase(mPointMoves.begin() + i);
            return true;
        }
    }
    return false;
}

// 0x803AC088
int GameEventScript::CountLookTargets() {
    PlayerTask* player;
    if (PlayerManager::instance_ == 0 || (player = PlayerManager::instance_->GetCharaTop()) == 0 ||
        GameTask::instance_ == 0 || !GameTask::instance_->IsQueriedTask()) {
        return 0;
    }
    // While he crouches, as high as his head is when he stands.
    atn::Vector3 position = player->GetColliCapsule()->GetEnd();
    if (player->GetCtrlMode() == CharaTask::CONTROL_MODE_PLAYER &&
        GameTask::instance_->GetCamera().GetMode() == GameCamera::MODE_DEFAULT) {
        position = player->GetColliCapsule()->GetStart() + atn::Vector3(0.0f, player->mCollisionHeight, 0.0f);
    }
    float length = 500.0f;
    int count = CountCharas(mScene->mNpcSetPointList, mNpcs, TRIGGER_NPC, player, position, 0x10, length);
    count += CountCharas(mScene->GetEnemySetPointList(), mEnemies, TRIGGER_ENEMY, player, position, 0x10, length);
    count += CountCharas(mScene->mFriendSetPointList, mFriends, TRIGGER_FRIEND, player, position, 0x10, length);
    count += CountPlaces(mScene->mEventSphereList, mSpheres, player, position, 0x10, length);
    return count;
}

// 0x803AC230
int GameEventScript::CountSeekTargets() {
    PlayerTask* player;
    if (PlayerManager::instance_ == 0 || (player = PlayerManager::instance_->GetCharaTop()) == 0 ||
        GameTask::instance_ == 0 || !GameTask::instance_->IsQueriedTask()) {
        return 0;
    }
    // While he crouches, as high as his head is when he stands.
    atn::Vector3 position = player->GetColliCapsule()->GetEnd();
    if (player->GetCtrlMode() == CharaTask::CONTROL_MODE_PLAYER &&
        GameTask::instance_->GetCamera().GetMode() == GameCamera::MODE_DEFAULT) {
        position = player->GetColliCapsule()->GetStart() + atn::Vector3(0.0f, player->mCollisionHeight, 0.0f);
    }
    float length = 500.0f;
    int count = CountCharas(mScene->mNpcSetPointList, mNpcs, TRIGGER_NPC, player, position, 0x30, length);
    count += CountCharas(mScene->GetEnemySetPointList(), mEnemies, TRIGGER_ENEMY, player, position, 0x30, length);
    count += CountCharas(mScene->mFriendSetPointList, mFriends, TRIGGER_FRIEND, player, position, 0x30, length);
    count += CountPlaces(mScene->mEventSphereList, mSpheres, player, position, 0x30, length);
    return count;
}

// 0x803AC3D8
bool GameEventScript::IsLookedAt(const CharaTask* chara, atn::Segment* result, int checkTime, float length) {
    GameCamera* camera = &GameTask::Order()->GetCamera();
    atn::Segment line;
    line.mStart = camera->GetCamera().GetPosition();
    line.mEnd = camera->GetCamera().GetTarget();
    line.mEnd -= line.mStart;
    NormalizeSafe(line.mEnd);
    line.mEnd *= length;
    line.mEnd += line.mStart;
    atn::Capsule shape = chara->mColliCapsule.GetShape();
    bool isLookedAt = false;
    if (atn::IsOverlap(line, shape) && IsSightClear(line.mStart, shape.mEnd, shape.mRadius) && IsLookKey(checkTime)) {
        isLookedAt = true;
    }
    if (result != 0) {
        *result = line;
    }
    return isLookedAt;
}

// 0x803AC708
bool GameEventScript::IsCameraOnHostileSphere() {
    const atn::Camera& camera = atn::RenderManager::instance_->GetCamera();
    atn::Segment line;
    atn::Vector3 position = camera.GetPosition();
    atn::Vector3 direction = camera.GetDirection();
    float length = 80.0f;
    atn::Vector3 start = position;
    atn::Vector3 end = position + direction * length;
    line.mStart = start;
    line.mEnd = end;
    const atn::SimpleArray<gs::EventSphere>& spheres = mScene->GetEventSphereList();
    for (unsigned int i = 0; i < spheres.size(); i++) {
        const gs::EventSphere& place = spheres[i];
        int no = place.mParent >= 0 ? place.mParent : i;
        const EventPageInfo& info = mSpheres[no];
        if (info.mPage >= 0) {
            gs::EventScript* page = FindPage(spheres[no].mPages[info.mPage]);
            if (page != 0 && page->mTrigger == gs::EventScript::TRIGGER_LOOK_LONG &&
                (page->mFlags & gs::EventScript::FLAG_OTHER_SIDE) == gs::EventScript::FLAG_OTHER_SIDE) {
                atn::Sphere sphere;
                sphere.mCenter = place.mPosition;
                sphere.mRadius = place.mRadius;
                if (atn::IsOverlap(line, sphere)) {
                    return true;
                }
            }
        }
    }
    return false;
}

// 0x803AC978
bool GameEventScript::HasLookPage(const CharaTask* chara) {
    if (chara == 0) {
        return false;
    }
    if (chara->IsNpc()) {
        const atn::SimpleArray<gs::NpcSetPoint>& points = mScene->mNpcSetPointList;
        for (unsigned int i = 0; i < points.size(); i++) {
            const gs::NpcSetPoint& point = points[i];
            if (point.mId == chara->GetScriptId()) {
                int no = mNpcs[i].mPage;
                if (no >= 0 && no < (int)point.mPages.size()) {
                    gs::EventScript* page = FindPage(point.mPages[no]);
                    if (page != 0 && page->mTrigger == gs::EventScript::TRIGGER_LOOK_LONG) {
                        return true;
                    }
                }
                break;
            }
        }
    }
    if (chara->IsEnemy()) {
        const atn::SimpleArray<gs::NpcSetPoint>& points = mScene->GetEnemySetPointList();
        for (unsigned int i = 0; i < points.size(); i++) {
            const gs::NpcSetPoint& point = points[i];
            if (point.mId == chara->GetScriptId()) {
                int no = mEnemies[i].mPage;
                if (no >= 0 && no < (int)point.mPages.size()) {
                    gs::EventScript* page = FindPage(point.mPages[no]);
                    if (page != 0 && page->mTrigger == gs::EventScript::TRIGGER_LOOK_LONG) {
                        return true;
                    }
                }
                break;
            }
        }
    }
    if (chara->IsFriend()) {
        const atn::SimpleArray<gs::NpcSetPoint>& points = mScene->mFriendSetPointList;
        for (unsigned int i = 0; i < points.size(); i++) {
            const gs::NpcSetPoint& point = points[i];
            if (point.mId == chara->GetScriptId()) {
                int no = mFriends[i].mPage;
                if (no >= 0 && no < (int)point.mPages.size()) {
                    gs::EventScript* page = FindPage(point.mPages[no]);
                    if (page != 0 && page->mTrigger == gs::EventScript::TRIGGER_LOOK_LONG) {
                        return true;
                    }
                }
                break;
            }
        }
    }
    return false;
}

// 0x803ACD08
void GameEventScript::EndStoppedEvent() {
    if (mEventId > 0) {
        Event::Manager::s_Instance->EndStoppedSequence();
        mEventId = 0;
        mUnkEC = 0;
    }
}

// 0x803ACD50
bool GameEventScript::IsUnsavedPage(int id) {
    gs::EventScript* page = FindPage(id);
    if (page != 0) {
        for (int i = 0; i < page->mConditionCount; i++) {
            if (page->mConditions[i].mType == -2) {
                return true;
            }
        }
    }
    return false;
}

// 0x803ACE18
bool GameEventScript::IsTouchingBox(int index, const atn::Sphere& sphere, int linked) {
    bool result = false;
    const gs::EventBox& box = mScene->GetEventBoxList()[index];
    if (linked != 0) {
        int no = box.mParent >= 0 ? box.mParent : index;
        for (unsigned int i = 0; i < mLinkedBoxes[no].size() && !result; i++) {
            result = IsTouchingBox(mLinkedBoxes[no][i], sphere, 0);
        }
    } else {
        atn::Box colliBox;
        colliBox.mHalfSize = box.mSize;
        colliBox.mMatrix = atn::TransMatrix(box.mPosition);
        colliBox.mMatrix.RotateY(box.mRotationY);
        result = atn::IsOverlap(sphere, colliBox);
    }
    return result;
}

// 0x803ACF88
bool GameEventScript::IsTouchingSphere(int index, const atn::Sphere& sphere, int linked) {
    bool result = false;
    const gs::EventSphere& place = mScene->mEventSphereList[index];
    if (linked != 0) {
        int no = place.mParent >= 0 ? place.mParent : index;
        for (unsigned int i = 0; i < mLinkedSpheres[no].size() && !result; i++) {
            result = IsTouchingSphere(mLinkedSpheres[no][i], sphere, 0);
        }
    } else {
        atn::Sphere other;
        other.mCenter = place.mPosition;
        other.mRadius = place.mRadius;
        result = atn::IsOverlap(sphere, other);
    }
    return result;
}

// 0x803AD05C
CharaTask* GameEventScript::GetChara(int type, int id) {
    CharaTask* chara = 0;
    switch (type) {
    case CHARA_PLAYER:
        chara = GetLeader();
        break;
    case CHARA_NPC:
        chara = NpcManager::instance_->FindByScriptId(id);
        if (TownTask::instance_ != 0 && chara != 0 && chara->IsPausedTask()) {
            chara = 0;
        }
        break;
    case CHARA_ENEMY:
        chara = EnemyManager::instance_->FindByScriptId(id);
        break;
    case CHARA_FRIEND:
        chara = PlayerManager::instance_->FindByScriptId(id);
        break;
    }
    return chara;
}

// 0x803AE1D4
template <typename Manager>
void GameEventScript::ShowMarks(Manager* manager, const atn::SimpleArray<gs::NpcSetPoint>& points,
                                atn::SimpleArray<EventPageInfo>& infos, int type) {
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    for (unsigned int i = 0; i < points.size(); i++) {
        const gs::NpcSetPoint& point = points[i];
        if (infos[i].mPage >= 0) {
            CharaTask* chara = FindCharaById(manager, point.mId);
            if (chara != 0 && !chara->IsFreezeTask()) {
                gs::EventScript* page = FindPage(point.mPages[infos[i].mPage]);
                if (page != 0 && (mIsRunning == 0 || page->mTrigger != gs::EventScript::TRIGGER_KEY)) {
                    atn::Vector3 direction = chara->GetPosition() - player->GetPosition();
                    float distance = NormalizeIfNotZero(direction);
                    bool isNear = distance < 170.0f * 170.0f;
                    if (isNear && !IsKeyDisabled() &&
                        (CanAct(player) || page->mTrigger != gs::EventScript::TRIGGER_KEY)) {
                        GameUI::AccessPoint mark;
                        if (page->mMarkType <= 0) {
                            if (page->mTrigger != gs::EventScript::TRIGGER_KEY) {
                                continue;
                            }
                            mark.mType = GameUI::AccessPoint::TYPE_NONE;
                        } else {
                            mark.mType = page->mMarkType;
                        }
                        const atn::Model* model = chara->GetModel();
                        const atn::Matrix3x4* node = model->GetNodeMatrix("head");
                        mark.mPosition = node != 0 ? node->GetTranslation() + atn::Vector3(0.0f, 5.0f, 0.0f)
                                                   : chara->GetPosition() + atn::Vector3(0.0f, 15.0f, 0.0f);
                        if (page->mMarkType == 2) {
                            mark.mIsSelected = chara->GetStatus()->mHP == 0.0f;
                        } else {
                            mark.mIsSelected = mKeyPageInfo == &infos[i];
                        }
                        mark.mIsFar = !(distance < 150.0f * 150.0f);
                        mark.mAlpha = (player->GetPosition().GetDistance(mark.mPosition) - 30.0f) / 120.0f;
                        mark.mAlpha = 1.0f - CLAMP_RATE(mark.mAlpha);
                        mark.mChara = chara;
                        GameUI::instance_->AddAccessPoint(mark);
                    }
                }
            }
        }
    }
}

// 0x803AE718
template <typename T>
int GameEventScript::CountPlaces(const atn::SimpleArray<T>& places, atn::SimpleArray<EventPageInfo>& infos,
                                 PlayerTask* player, const atn::Vector3& position, int ignore, float length) {
    // The game bar still counts while the next scene waits to start, before CreateLists().
    if (infos.size() < places.size()) {
        return 0;
    }
    int count = 0;
    for (unsigned int i = 0; i < places.size(); i++) {
        const T& place = places[i];
        int no = place.mParent >= 0 ? place.mParent : i;
        const EventPageInfo& info = infos[no];
        if (info.mPage >= 0) {
            gs::EventScript* page = FindPage(places[no].mPages[info.mPage]);
            if (page != 0 && page->mTrigger == gs::EventScript::TRIGGER_LOOK_MARK && !(page->mFlags & ignore)) {
                atn::Vector3 direction = place.mPosition - position;
                if (NormalizeIfNotZero(direction) < length * length) {
                    float offset = 5.0f;
                    if (player != 0 && !player->GetHide()) {
                        offset = 2.0f;
                    }
                    if (atn::ColliList::GetInstance()->FindSegmentHitPosition(
                            0, position + direction * offset, place.mPosition - direction * place.mRadius * 1.2f,
                            atn::ColliAttribute::FLAG_PASS_SIGHT | atn::ColliList::QUERY_NO_CHARA, 0, 0) == 0 ||
                        (GameTask::instance_ != 0 &&
                         GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SEEK_COLLISION_OFF) != 0)) {
                        count++;
                    }
                }
            }
        }
    }
    return count;
}

// 0x803AEA24
template <typename T>
int GameEventScript::CountCharas(const atn::SimpleArray<T>& points, atn::SimpleArray<EventPageInfo>& infos, int type,
                                 PlayerTask* player, const atn::Vector3& position, int ignore, float length) {
    // The game bar still counts while the next scene waits to start, before CreateLists().
    if (infos.size() < points.size()) {
        return 0;
    }
    int count = 0;
    for (unsigned int i = 0; i < points.size(); i++) {
        const T& point = points[i];
        if (infos[i].mPage >= 0) {
            gs::EventScript* page = FindPage(point.mPages[infos[i].mPage]);
            if (page != 0 && page->mTrigger == gs::EventScript::TRIGGER_LOOK_MARK && !(page->mFlags & ignore)) {
                CharaTask* chara = FindCharaOfType(type, point.mId);
                if (chara != 0 && chara->IsLiving()) {
                    atn::Vector3 end = chara->GetColliCapsule()->GetEnd();
                    if ((end - position).GetSquareLength() < length * length &&
                        (atn::ColliList::GetInstance()->FindSegmentHitPosition(0, position, end,
                                                                               atn::ColliAttribute::FLAG_PASS_SIGHT |
                                                                               atn::ColliList::QUERY_NO_CHARA, 0,
                                                                               0) == 0 ||
                         (GameTask::instance_ != 0 &&
                          GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SEEK_COLLISION_OFF) != 0))) {
                        count++;
                    }
                }
            }
        }
    }
    return count;
}

// 0x803AF49C
template <typename Manager>
void GameEventScript::FindKeyPage(Manager* manager, const atn::SimpleArray<gs::NpcSetPoint>& points,
                                  atn::SimpleArray<EventPageInfo>& infos, int type) {
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    atn::Vector3 playerDirection = player->GetDirection();
    for (unsigned int i = 0; i < points.size(); i++) {
        const gs::NpcSetPoint& point = points[i];
        if (infos[i].mPage >= 0) {
            infos[i].mFlags &= ~EventPageInfo::FLAG_KEY;
            typename CharaOf<Manager>::Type* chara;
            for (chara = GetTop(manager); chara != 0; chara = chara->GetNext()) {
                if (point.mId == chara->GetScriptId()) {
                    break;
                }
            }
            if (chara != 0 && !chara->IsLoading() && !chara->IsFreezeTask()) {
                gs::EventScript* page = FindPage(point.mPages[infos[i].mPage]);
                if (page != 0 && page->mTrigger == gs::EventScript::TRIGGER_KEY) {
                    atn::Vector3 direction = chara->GetPosition() - player->GetPosition();
                    float squareDistance = direction.GetSquareLength();
                    if (!(atn::Abs(squareDistance) < FLT_EPSILON)) {
                        direction.Normalize();
                    }
                    bool canStart = false;
                    if (squareDistance < 400.0f && direction.Dot(playerDirection) > 0.1f) {
                        canStart = true;
                    }
                    if (canStart && CanAct(player) && !IsKeyDisabled()) {
                        infos[i].mFlags |= EventPageInfo::FLAG_KEY;
                        infos[i].mSquareDistance = squareDistance;
                        if (mKeyPageInfo == 0 || squareDistance < mKeyPageInfo->mSquareDistance) {
                            mKeyPageInfo = &infos[i];
                        }
                    }
                }
            }
        }
    }
}

// 0x803B17C4
template <typename Manager>
void GameEventScript::StartPages(Manager* manager, const atn::SimpleArray<gs::NpcSetPoint>& points,
                                 atn::SimpleArray<EventPageInfo>& infos, int type) {
    mChara = 0;
    mTriggerType = type;
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    atn::Vector3 playerDirection = player->GetDirection();
    GameUI::IconInfo help;
    if (mLookedPageId <= 0) {
        // The characters that the camera points at; the nearest one counts.
        atn::static_vector<LookPage, 8> pages;
        for (unsigned int i = 0; i < points.size(); i++) {
            const gs::NpcSetPoint& point = points[i];
            if (infos[i].mPage >= 0) {
                typename CharaOf<Manager>::Type* chara;
                for (chara = GetTop(manager); chara != 0; chara = chara->GetNext()) {
                    int id = chara->GetScriptId();
                    if (point.mId == id) {
                        break;
                    }
                }
                if (chara != 0 && !chara->IsLoading() && !chara->IsFreezeTask()) {
                    gs::EventScript* page = FindPage(point.mPages[infos[i].mPage]);
                    if (page != 0 && page->mTrigger == gs::EventScript::TRIGGER_LOOK_LONG &&
                        CanLook(&GameTask::instance_->GetCamera())) {
                        atn::Segment line;
                        if (IsLookedAt(chara, &line, 1, 80.0f)) {
                            pages.push_back(LookPage(page, chara));
                        }
                        if (pages.full()) {
                            break;
                        }
                    }
                }
            }
        }
        if (pages.size() != 0) {
            if (pages.size() > 1) {
                GameTask* game = GameTask::instance_;
                float min = 1e16f;
                for (unsigned int i = 0; i < pages.size(); i++) {
                    float squareDistance =
                        (game->GetCamera().mCamera.GetPosition() - pages[i].mChara->GetPosition()).GetSquareLength();
                    if (squareDistance < min) {
                        min = squareDistance;
                        mLookedPageId = pages[i].mPage;
                    }
                }
            } else {
                mLookedPageId = pages[0].mPage;
            }
        }
    }
    for (unsigned int i = 0; i < points.size(); i++) {
        const gs::NpcSetPoint& point = points[i];
        bool end = false;
        mId = point.mId;
        if (infos[i].mPage >= 0) {
            mPage = infos[i].mPage;
            gs::EventScript* page;
            typename CharaOf<Manager>::Type* chara;
            for (chara = GetTop(manager); chara != 0; chara = chara->GetNext()) {
                if (point.mId == chara->GetScriptId()) {
                    break;
                }
            }
            if (chara == 0) {
                infos[i].mFlags &= ~EventPageInfo::FLAG_ACTIVATED;
                continue;
            }
            if (!chara->IsLoading() && !chara->IsFreezeTask()) {
                page = FindPage(point.mPages[infos[i].mPage]);
                if (page != 0) {
                    atn::Vector3 direction = chara->GetPosition() - player->GetPosition();
                    float distance = NormalizeSafe(direction);
                    bool start = false;
                    bool isNear;
                    switch (page->mTrigger) {
                case gs::EventScript::TRIGGER_KEY:
                    if ((infos[i].mFlags & EventPageInfo::FLAG_KEY) == EventPageInfo::FLAG_KEY &&
                        mKeyPageInfo == &infos[i] && (chara->GetCtrlMode() != CharaTask::CONTROL_MODE_PROGRAM ||
                                                      chara->GetCtrlModeSub() != CharaTask::CTRL_SUB_PUSHED_DOWN)) {
                        help.mHasPriority = 1;
                        help.mAction = GameUI::IconInfo::ICON_TALK;
                        switch (page->mKeyHelpKind) {
                        case gs::EventScript::KEY_HELP_OPEN:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_OPEN;
                            break;
                        case gs::EventScript::KEY_HELP_UP:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_UP;
                            break;
                        case gs::EventScript::KEY_HELP_DOWN:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_DOWN;
                            break;
                        case gs::EventScript::KEY_HELP_CHECK:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_CHECK;
                            break;
                        case gs::EventScript::KEY_HELP_OPERATE:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_OPERATE;
                            break;
                        case gs::EventScript::KEY_HELP_TALK:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_TALK;
                            break;
                        case gs::EventScript::KEY_HELP_SHOP:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_SHOP;
                            break;
                        case gs::EventScript::KEY_HELP_MAP:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_MAP;
                            break;
                        case gs::EventScript::KEY_HELP_WATCH:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_WATCH;
                            break;
                        case gs::EventScript::KEY_HELP_UPGRADE:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_UPGRADE;
                            break;
                        case gs::EventScript::KEY_HELP_COVERSLIP:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_COVERSLIP;
                            break;
                        default:
                            help.mGimmickAction = GameUI::IconInfo::ICON_SUB_TALK;
                            break;
                        }
                        GameUI::instance_->mButtonRHelp = help;
                        if (IsKeyPressed()) {
                            mKeyDisableFrames = 36;
                            start = true;
                            if (GameUI::instance_ != 0) {
                                GameUI::instance_->ClearButtonHelp();
                            }
                        }
                    }
                    break;
                case gs::EventScript::TRIGGER_ENTER:
                    isNear = distance < 100.0f;
                    if (isNear) {
                        if ((infos[i].mFlags & EventPageInfo::FLAG_ENTERED) != EventPageInfo::FLAG_ENTERED) {
                            start = true;
                        }
                        infos[i].mFlags |= EventPageInfo::FLAG_ENTERED;
                    } else {
                        infos[i].mFlags &= ~EventPageInfo::FLAG_ENTERED;
                    }
                    break;
                case gs::EventScript::TRIGGER_LEAVE:
                    isNear = distance < 100.0f;
                    if (isNear) {
                        infos[i].mFlags |= EventPageInfo::FLAG_INSIDE;
                    } else {
                        if ((infos[i].mFlags & EventPageInfo::FLAG_INSIDE) == EventPageInfo::FLAG_INSIDE) {
                            start = true;
                        }
                        infos[i].mFlags &= ~EventPageInfo::FLAG_INSIDE;
                    }
                    break;
                    case gs::EventScript::TRIGGER_OUTSIDE:
                        isNear = distance < 100.0f;
                        if (!isNear) {
                            start = true;
                        }
                        break;
                case gs::EventScript::TRIGGER_AUTO:
                    start = true;
                    break;
                    case gs::EventScript::TRIGGER_LOOK: {
                        atn::Segment line;
                        if (CanLook(&GameTask::instance_->GetCamera()) && IsLookedAt(chara, &line, 1, 80.0f)) {
                            start = true;
                        }
                        break;
                    }
                    case gs::EventScript::TRIGGER_LOOK_LONG:
                        if (mLookedPageId == page->mId) {
                            if (mLookPageId != page->mId) {
                                mLookFrames = 0;
                            }
                            mLookPageId = page->mId;
                            mLookFrames++;
                            int waitType = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_LOOK_WAIT_TYPE);
                            if (mLookFrames > sWaitTimes[waitType]) {
                                mLookFrames = 0;
                                start = true;
                                PlayEventSe(5, 1.0f);
                            }
                        }
                        break;
                    case gs::EventScript::TRIGGER_LOOK_MARK: {
                        GameCamera* camera = &GameTask::instance_->GetCamera();
                        if (CanLook(camera)) {
                            atn::Segment line;
                            bool isLockOn = IsLookedAt(chara, &line, 1, 1200.0f);
                            atn::Capsule shape = chara->GetColliCapsule()->GetShape();
                            float distance = shape.mEnd.GetDistance(camera->GetCamera().GetPosition());
                            atn::Vector3 corner0(-shape.mRadius, -shape.mRadius, 0.0f);
                            atn::Vector3 corner1(shape.mRadius, shape.mRadius, 0.0f);
                            atn::Matrix3x4 matrix = atn::GetRotationMatrix(camera->GetCamera().mInverseViewMtx);
                            corner0.Transform(matrix);
                            corner1.Transform(matrix);
                            atn::Vector3 screen0 = shape.mStart + corner0;
                            screen0 = atn::RenderManager::instance_->GetScreenPosition(screen0);
                            atn::Vector3 screen1 = shape.mEnd + corner1;
                            screen1 = atn::RenderManager::instance_->GetScreenPosition(screen1);
                            atn::Vector2 center(0.5f * (screen0.x + screen1.x), 0.5f * (screen0.y + screen1.y));
                            atn::Vector2 size(0.5f * atn::Abs(screen0.x - screen1.x),
                                              0.5f * atn::Abs(screen0.y - screen1.y));
                            size.x += 12.0f;
                            size.y += 12.0f;
                            if (isLockOn) {
                                GameUI::instance_->StartAspectEvent(shape.mStart + corner0, shape.mEnd + corner1);
                                start = true;
                                camera->TurnTo((shape.mStart + shape.mEnd) * 0.5f);
                                PlayEventSe(5, 1.0f);
                            }
                            if (!isLockOn && distance < 1200.0f) {
                                if (IsSightClear(line.mStart, shape.mEnd, shape.mRadius) ||
                                    (GameTask::instance_ != 0 &&
                                     GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SEEK_COLLISION_OFF) != 0)) {
                                    atn::Vector3 screen(center.x, center.y, screen0.z);
                                    GameUI::instance_->AddTargetLock((shape.mStart + shape.mEnd) * 0.5f, screen, size,
                                                distance);
                                }
                            }
                        }
                        break;
                    }
                    }
                    if (start) {
                        mChara = chara;
                        SetPageStarted(page);
                        if (!RunPage(page, page->GetCommands())) {
                            mIsRunning = 1;
                            end = true;
                        }
                    }
                }
                if (mIsRunning != 0) {
                    end = true;
                }
            }
        }
        if (end) {
            break;
        }
    }
}
