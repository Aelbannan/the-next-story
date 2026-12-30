#pragma once
#ifndef GAMEUI_H
#define GAMEUI_H

#include "atn/Color.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/D3AnimeInstance.h"
#include "atn/EffFile.h"
#include "atn/Matrix3x4.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Task.h"
#include "atn/Texture.h"
#include "atn/Vector2.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"
#include "std/basic_string.h"
#include "std/vector.h"
#include "atn/MathConstant.h"

class CharaTask;
class EnemyTask;
class GameMessageWindow;
class GameTextMessageWindow;
struct CharaParam;
struct GameMessage;
struct SkillEffect;

namespace db {
struct Item;
struct Skill;
struct SkillBase;
struct SkillGrowth;
}  // namespace db

// Battle screen task. Primary vtable 0x8078C58C (5 slots). Sizeof 0x28B0 (0x803CE910).
// The names of the nested types with a comment "RSO" are in LastWorld_tools.rso, and so are StartItemGet and Order;
// Order is assigned by elimination. The other names of types are descriptive.
// The names of the members are descriptive, except those with the word of a layout,
// csv file or debug label behind them.
class GameUI : public atn::Task {
public:
    // Indexes of mBattleNotices, also the type of StartCenterMessage. Names from the files of the layouts,
    // ui_in_coming_enemy.d2b and so on.
    enum { NOTICE_INCOMING_ENEMY = 0, NOTICE_STRONG_ENEMY = 1, NOTICE_TENSION_MAX = 2 };
    // Values of mEventIconAction. Names from the texts "RETURN?", "TARGET?" and "ORDER?".
    enum { ICON_ACTION_NONE = 0, ICON_ACTION_RETURN = 1, ICON_ACTION_TARGET = 2, ICON_ACTION_ORDER = 3 };
    // Bits of mSoundFlags, the indexes of sSoundNames. Names descriptive, from the places that set them.
    enum {
        SOUND_SEEK = 0x10, SOUND_BUTTON_R = 0x20, SOUND_SPELL_BREAK = 0x40, SOUND_CIRCLE_BREAK = 0x400,
        SOUND_TARGET = 0x2000
    };
    // Values of mNewMapType and mShownNewMapType: the signs for a new tutorial and for Gathering. Names descriptive.
    enum { NEW_MAP_NONE = 0, NEW_MAP_TUTORIAL = 1, NEW_MAP_GATHERING = 2 };
    // Values of mEventIconState. Names descriptive, from what each value does.
    enum { EVENT_ICON_CLOSED = 0, EVENT_ICON_OPENING = 1, EVENT_ICON_OPEN = 2, EVENT_ICON_CLOSING = 3 };
    // Values of mTownState: the pictures of the town. Names descriptive, from what each value does.
    enum { TOWN_CLOSED = 0, TOWN_OPENING = 1, TOWN_OPEN = 2, TOWN_CLOSING = 3 };
    // Button help of an action, sizeof 0x1C. Built and copied at 0x802ADCDC. The type name is in
    // LastWorld_tools.rso, whose debug symbols have it between the types of mHate and mSlashTargets.
    struct IconInfo {
        // Values of mGimmickAction, index in sGimmickActionIcons. Names from the ids of the texts there
        // (ID_ICON_SUB_NONE and so on).
        enum {
            ICON_SUB_NONE = 0,
            ICON_SUB_OPEN = 1,
            ICON_SUB_TALK = 2,
            ICON_SUB_LIFT = 3,
            ICON_SUB_UP = 6,
            ICON_SUB_DOWN = 7,
            ICON_SUB_CHECK = 8,
            ICON_SUB_OPERATE = 9,
            ICON_SUB_SHOP = 10,
            ICON_SUB_MAP = 11,
            ICON_SUB_BATTLE = 12,
            ICON_SUB_RESUME = 13,
            ICON_SUB_EQUIP = 14,
            ICON_SUB_SAVE = 15,
            ICON_SUB_ATTACK = 16,
            ICON_SUB_RIDE = 17,
            ICON_SUB_WATCH = 18,
            ICON_SUB_BUG = 19,
            ICON_SUB_REBOOT = 20,
            ICON_SUB_UPGRADE = 21,
            ICON_SUB_COVERSLIP = 22  // text ID_ICON_COVERSLIP
        };
        // Values of mAction, index in sActionIcons. Names from the ids of the texts there (ID_ICON_COVER and so on).
        enum {
            ICON_COVER = 0,
            ICON_COVER_CANCEL = 1,
            ICON_DIVE = 2,
            ICON_SWAT = 3,
            ICON_MOUNTLE = 4,
            ICON_COVERSLIP = 5,
            ICON_TALK = 6,            // all that the player does with a gimmick: mGimmickAction tells which action
            ICON_REVIVE = 9,
            ICON_SLASH = 10,
            ICON_BOWGUN = 11,
            ICON_RESTORE_STONE = 12,
            ICON_SEEK = 13,
            ICON_SLASH_LEVER = 14,
            ICON_SUMMON_ENEMY = 15,
            ICON_DASH = 16,
            ICON_OBJ_CHANCE = 17
        };
        // Inlined at 0x8045EE20 and 0x802C5FD0.
        IconInfo()
            : mAction(-1), mGimmickAction(-1), mItemNum(-1), mTarget(0), mItem(0), mHasPriority(0), mReactionIndex(0) {}
        IconInfo(int action, int gimmickAction)
            : mItemNum(-1), mTarget(0), mItem(0), mHasPriority(0), mReactionIndex(0) {
            mAction = action;
            mGimmickAction = gimmickAction;
        }
        explicit IconInfo(int action)    // inlined in BattleCharaTask::ControlButtons
            : mAction(action), mGimmickAction(-1), mItemNum(-1), mTarget(0), mItem(0), mHasPriority(0),
              mReactionIndex(0) {}

        // Inlined in GameUI::ClearButtonHelp; the name is descriptive.
        void Clear() {
            mAction = -1;
            mGimmickAction = -1;
            mItemNum = -1;
            mTarget = 0;
            mItem = 0;
            mHasPriority = 0;
            mReactionIndex = 0;
        }

        int mAction;  // +0x00, 6: mGimmickAction is the number of an action
        int mGimmickAction;  // +0x04, index in sGimmickActionIcons
        int mItemNum;  // +0x08, Inventory::GetItemNum of mItem
        CharaTask* mTarget;  // +0x0C
        const db::Item* mItem;   // +0x10, its name is shown
        int mHasPriority;  // +0x14, the action of the help comes before the others of the button
        int mReactionIndex;  // +0x18, index in mReactionOpen, mReactionLoop, mReactionArrow and mReactionShine
    };

    // Status of one character of the own side. RSO, sizeof 0x60.
    struct PlayerInfo {
        PlayerInfo()
            : mSlideFrame(0), mVisible(0), mHpmp(0), mTpShine(0), mLv(0), mIconHelpLoop(0), mLast(0), mHeal(0),
              mIconHateLoop(0), mWindShine(0), mLastHP(0), mLastMaxHP(0), mShownHP(0), mHPRate(0.0f), mLastLife(0),
              mTpRate(0.0f), mHPFrame(0), mLifeFrame(0), mIsHPFalling(0), mLastLevel(0), mLastMaxLevel(0),
              mLastLevelGuardCount(0) {}

        // Inlined in GameUI::ClearPlayerInfo; the name is descriptive.
        void Clear() {
            mLastHP = 0;
            mLastMaxHP = 0;
            mShownHP = 0;
            mHPRate = 0.0f;
            mLastLife = 0;
            mTpRate = 0.0f;
            mHPFrame = 0;
            mLifeFrame = 0;
            mLastLevel = 0;
            mLastMaxLevel = 0;
            mLastLevelGuardCount = 0;
        }

        int mSlideFrame;                       // +0x00, frames of the scrolling, 0 to 20
        int mVisible;                          // +0x04
        CharaTask* mChara;                     // +0x08
        atn::D2A_TaskInstance* mHpmp;          // +0x0C
        atn::D2A_TaskInstance* mTpShine;       // +0x10
        atn::D2A_TaskInstance* mLv;            // +0x14
        atn::D2A_TaskInstance* mIconHelpLoop;  // +0x18
        atn::D2A_TaskInstance* mLast;          // +0x1C
        atn::D2A_TaskInstance* mHeal;          // +0x20
        atn::D2A_TaskInstance* mIconHateLoop;  // +0x24, only the player
        atn::D2A_TaskInstance* mWindShine;     // +0x28, only the player
        atn::D2A_TaskInstance* mLvup;          // +0x2C
        int mLastHP;                           // +0x30, HP of the last frame
        int mLastMaxHP;                        // +0x34, maximum HP of the last frame
        int mShownHP;                          // +0x38, HP that are shown
        float mHPRate;                         // +0x3C, rate of the HP that are shown
        int mLastLife;                         // +0x40, lives of the last frame ("beforeLife")
        float mTpRate;                         // +0x44, value of "tpRate"
        int mHPFrame;                          // +0x48, frames
        int mLifeFrame;                        // +0x4C, frames
        int mIsHPFalling;                      // +0x50, 1 while the shown HP fall
        int mLastLevel;                        // +0x54, level of the last frame
        int mLastMaxLevel;                     // +0x58, maximum level of the last frame
        int mLastLevelGuardCount;              // +0x5C, CharaStatus::GetRestLevelGuardCount of the last frame
    };

    // RSO, sizeof 0x08.
    struct OneshotParam {
        // Names of the texts "ID_ONESHOT_..." of common_text_xx.u16, which the icons show.
        enum { TYPE_MAGICSTART = 0, TYPE_SPELLBREAK = 1, TYPE_SHOOT = 2, TYPE_HELP = 3, TYPE_DEFEAT = 4 };

        int mType;          // +0x00, index in OneshotData::mAnim
        CharaTask* mChara;  // +0x04
    };

    // Icon next to a character of the own side, sizeof 0x20. The name is in LastWorld_tools.rso, whose debug symbols
    // have it between the types of mOneshotParams and mEnemyHealPopups.
    struct OneshotData {
        OneshotData() : mMagStart(0), mDefault(0), mCurrent(-1) {}

        atn::D2A_TaskInstance* mAnim[5];   // +0x00, one of the next two or an own one
        atn::D2A_TaskInstance* mMagStart;  // +0x14
        atn::D2A_TaskInstance* mDefault;   // +0x18
        int mCurrent;                      // +0x1C, index in mAnim, -1 for none
    };

    // RSO, sizeof 0x0C.
    struct EnemyHealPopup {
        int mValue;         // +0x00
        int mFrame;         // +0x04
        CharaTask* mChara;  // +0x08
    };

    // RSO, sizeof 0x24.
    struct TargetLockInfo {
        atn::Vector3 mPosition;        // +0x00
        atn::Vector3 mScreenPosition;  // +0x0C
        atn::Vector2 mScale;           // +0x18
        float mDistance;               // +0x20
    };

    // RSO, sizeof 0x20.
    struct AccessPointAnime {
        AccessPointAnime() {}

        atn::D3AnimeInstance* mOpen;         // +0x00
        atn::D3AnimeInstance* mLoop;         // +0x04
        atn::D3AnimeInstance* mHostileOpen;  // +0x08
        atn::D3AnimeInstance* mHostileLoop;  // +0x0C
        atn::D3AnimeInstance* mLargeOpen;    // +0x10
        atn::D3AnimeInstance* mLargeLoop;    // +0x14
        atn::D3AnimeInstance* mEventOpen;    // +0x18
        atn::D3AnimeInstance* mEventLoop;    // +0x1C
    };

    // RSO, sizeof 0x20.
    struct AccessPoint {
        // Values of mType. Names descriptive, from the layouts of AccessPointAnime that they use; 3 uses the same as
        // TYPE_EVENT.
        enum {
            TYPE_NONE = 0,     // no layout, only the help for a button
            TYPE_EVENT = 1,
            TYPE_HOSTILE = 2,
            TYPE_LARGE = 4,
            TYPE_NORMAL = 5
        };
        AccessPoint() : mType(TYPE_NONE), mPosition(0.0f, 0.0f, 0.0f), mIsSelected(0), mIsFar(0), mAlpha(0.0f) {}

        // Inlined in GameUI::ClearCurrentAccessPoint; the name is descriptive.
        void Clear() {
            mType = TYPE_NONE;
            mChara = 0;
            mPosition = atn::constant::VEC3_ZERO;
            mIsSelected = 0;
            mIsFar = 0;
            mAlpha = 0.0f;
        }

        int mType;               // +0x00
        atn::Vector3 mPosition;  // +0x04
        CharaTask* mChara;       // +0x10
        int mIsSelected;         // +0x14, the player's action starts it, comes before the others
        int mIsFar;              // +0x18, far away
        float mAlpha;            // +0x1C
    };

    // RSO, sizeof 0x20.
    struct InfoParam {
        // Values of mType. Names descriptive, from the members that are used.
        enum { TYPE_TEXT = 0, TYPE_SKILL = 1, TYPE_WEAK_POINT = 2 };
        InfoParam() : mIsShown(0), mType(TYPE_TEXT), mSkill(0), mHelpSkill(0), mChara(0) {}

        int mIsShown;                     // +0x00, the text of mInfoBar is set in this frame
        int mType;                        // +0x04, TYPE_; TYPE_WEAK_POINT is never set
        std::wstring mText;               // +0x08
        const db::SkillBase* mSkill;      // +0x14, its name is shown
        const db::SkillBase* mHelpSkill;  // +0x18, its help is shown
        CharaTask* mChara;                // +0x1C
    };

    // Effect between two characters on the tactics screen. RSO, sizeof 0x7C.
    struct TacViewEffParent {
        TacViewEffParent() : mMoveRate(0.0f) {}

        atn::Matrix3x4 mStart;  // +0x00
        atn::Matrix3x4 mEnd;    // +0x30
        atn::Vector3 mLastEnd;  // +0x60
        atn::Vector3 mUnk6C;    // +0x6C, never used
        float mMoveRate;        // +0x78, the end of the line moves from mLastEnd to its new place
    };

    // RSO, sizeof 0x0C.
    struct DiffuseParam {
        // Values of mType, the index in sDiffuseTexts. Names descriptive, after the color of the message; the number 2
        // marks the second text of a color.
        enum {
            TYPE_FLAME = 0, TYPE_FLAME2 = 1, TYPE_FREEZE = 2, TYPE_FREEZE2 = 3, TYPE_FOREST = 4, TYPE_FOREST2 = 5,
            TYPE_HOLY = 6, TYPE_HOLY2 = 7, TYPE_HEAL = 8, TYPE_HEAL2 = 9, TYPE_ENEMY_HEAL = 10
        };
        DiffuseParam() : mType(-1), mChara(0), mSkill(0) {}
        DiffuseParam(int type, CharaTask* chara, const db::SkillBase* skill)
            : mType(type), mChara(chara), mSkill(skill) {}

        int mType;               // +0x00
        CharaTask* mChara;       // +0x04
        const db::SkillBase* mSkill;  // +0x08
    };

    // Counter on an enemy. RSO, sizeof 0x10.
    struct BarrierParam {
        BarrierParam() : mChara(0), mCount(0), mMax(1), mUnk0C(0) {}
        BarrierParam(const CharaTask* chara, int count, int max, int a)
            : mChara(chara), mCount(count), mMax(max), mUnk0C(a) {}

        const CharaTask* mChara;  // +0x00
        int mCount;               // +0x04
        int mMax;                 // +0x08
        int mUnk0C;               // +0x0C, only set by the constructor
    };

    // RSO, sizeof 0x08.
    struct CharaSortParam {
        float mDistance;    // +0x00, squared
        CharaTask* mChara;  // +0x04
    };

    // Inlined in GameUI::AddAccessPoint, the name is descriptive.
    void SetAccessPoint(const AccessPoint& point) {
        mAccessPoint = point;
        mIsAccessPointUsed = 1;
    }

    // Inlined in GameUI::StopBattleLayouts and UpdateBattleLayouts, the name is descriptive.
    void FreezeMagicPoints() {
        mMagicPointNum = 0;
        for (int i = 0; i < 10; i++) {
            mMagicPoint[i]->FreezeTask();
            if (mMagicSpeed[i]->IsFreezeTask()) {
                mMagicSpeed[i]->SetTimer(0.0f);
            }
            mMagicSpeed[i]->FreezeTask();
            mMagicPointGiga[i]->FreezeTask();
        }
    }

    // Inlined in GameUI::UpdateFriends, the name is descriptive: the entry of the character, else the first free one.
    PlayerInfo* FindFriend(const CharaTask* chara) {
        for (int i = 0; i < 6; i++) {
            if (mFriends[i].mChara == chara) {
                return &mFriends[i];
            }
        }
        for (int i = 0; i < 6; i++) {
            if (mFriends[i].mChara == 0) {
                return &mFriends[i];
            }
        }
        return 0;
    }

    static inline GameUI* Order();  // 0x80151210, weak: GameUIInline.h; name in LastWorld_tools.rso, assigned by elimination
    // Inlined in GameVoice::RemoveChara, the names are descriptive.
    CharaTask* GetSpeaker() const { return mSpeaker; }
    void SetSpeaker(CharaTask* speaker) { mSpeaker = speaker; }
    float GetRotateRingSize() const { return mRotateRingSize; }  // inlined in 0x803F53E0, name descriptive
    bool IsTownClosed() const { return mTownState == TOWN_CLOSED; }    // 0x803D6DE4, weak
    bool IsNewMap() const { return mNewMapType == NEW_MAP_TUTORIAL; }  // 0x803D71A8, name descriptive, weak
    // Weak functions in the game, emitted in GameTask.cpp. The names are descriptive.
    GameMessageWindow* GetMessageWindow() const { return mMessageWindow; }  // 0x8036E428, name descriptive
    GameTextMessageWindow* GetTextMessageWindow() const { return mTextMessageWindow; }  // 0x8036EE04, name descriptive

    // Forgets the character if the access point belongs to it. Inlined at 0x805B9DE4, the name is descriptive.
    void RemoveChara(CharaTask* chara) {
        if (mAccessPoint.mChara == chara) {
            mAccessPoint.Clear();
            mIsAccessPointUsed = 0;
        }
    }

    static GameUI* SetTask(atn::Task* parent);  // 0x803CE910, creates the instance when needed

    explicit GameUI(atn::Task* parent);  // 0x803CE980
    virtual ~GameUI();                   // slot 0 0x803CF79C
    virtual bool Query();                // slot 1 0x803CF8F0
    virtual void Execute();              // slot 2 0x803CF938
    virtual void Draw();                 // slot 3 0x803CFC74

    // Weak at 0x803CF740, name descriptive: removes the marks of the access points.
    void ClearAccessPoints() { mAccessPoints.clear(); }
    // Weak at 0x803CF74C, name descriptive: no access point.
    void ClearCurrentAccessPoint() {
        mAccessPoint.Clear();
        mIsAccessPointUsed = 0;
    }
    void InitMindows();       // 0x803CFC78, name descriptive, fills the debug folder
    void LoadCommonLayouts();  // 0x803D022C, name descriptive, loads the layouts that are always there
    void LoadBattleLayouts();  // 0x803D0B20, name descriptive
    bool HasBattleLayouts() const { return mIsBattleLoaded != 0; }  // of the port
    // Of the port: what stays in its place when hud_scale changes the size of these layouts
    void SetCommonHudAnchors();
    void SetPartyHudAnchors(int friends);  // whenever their number changes
    void SetBattleHudAnchors();
    void ReleaseBattleLayouts();  // 0x803D11B4, name descriptive, releases them
    int IsLoadingLayouts();   // 0x803D1574, name descriptive, is something still loading
    void StopCommonLayouts();  // 0x803D164C, name descriptive, stops the layouts of LoadCommonLayouts
    void StopBattleLayouts();  // 0x803D2194, name descriptive, the same for LoadBattleLayouts
    void UpdateScreen();  // 0x803D2A6C, name descriptive, updates the screen
    // Line between two characters on the tactics screen.
    void DrawTacViewLine(CharaTask* from, CharaTask* to, int index, int targetChanged);  // 0x803D7850, name descriptive
    void ClearTacViewLines();  // 0x803D8344, name descriptive, removes the lines
    void UpdateBattleLayouts();  // 0x803D83A8, name descriptive, updates the layouts of LoadBattleLayouts
    void UpdateTacViewCursor(int visible, int hideNames);  // 0x803DAB4C, name descriptive, updates its cursor
    void UpdateEnemyNames();  // 0x803DBD44, name descriptive, updates the names of the enemies
    // 0x803DCA84, name descriptive, draws the ring of an enemy
    void DrawEnemyRing(CharaTask* chara, float* scale);
    // 0x803DCD34, name descriptive, writes the name of an enemy
    void SetEnemyName(CharaTask* chara, int index, int isTacView, int isTarget);
    // 0x803DD160, name descriptive, icons of job and attribute
    static void SetJobAttrIcons(atn::D2A_Task* task, const CharaParam* param);
    // 0x803DD90C, name descriptive, icon of the job
    static void SetJobIcon(atn::D2A_Task* task, int job);
    // Icons of SetIcon. Names from the labels of their colors in the debug menu, "Job_Soldier" to "Attr_Holy".
    enum {
        COMMAND_ICON_SOLDIER = 0,
        COMMAND_ICON_ARCHER = 1,
        COMMAND_ICON_GUARD = 2,
        COMMAND_ICON_HEALER = 3,
        COMMAND_ICON_REVERSER = 4,
        COMMAND_ICON_FIRE = 5,
        COMMAND_ICON_ICE = 6,
        COMMAND_ICON_FOREST = 7,
        COMMAND_ICON_WIND = 8,
        COMMAND_ICON_HOLY = 9
    };
    // 0x803DDD54, name descriptive, icon of a job or an attribute, a COMMAND_ICON_
    static void SetIcon(atn::D2A_TaskInstance* task, int icon);
    // 0x803DE648, name descriptive, names of the areas of the skills
    void UpdateSkillAreaNames();
    void SetSkillAreaName(SkillEffect* effect, int index);             // 0x803DE89C, name descriptive, one of them
    // 0x803DEE24, name descriptive
    void GetSkillAreaColors(const SkillEffect* effect, atn::Color* color, atn::Color* back);
    atn::Color GetSkillAreaColor(const SkillEffect* effect);           // 0x803DF138, name descriptive
    // 0x803DF2DC, name descriptive, what it does with a character
    const wchar_t* GetSkillAreaText(const SkillEffect* effect);
    // 0x803DF5B4, name descriptive, looks for the own side again
    void ResetFriends();
    // 0x803DF648, name descriptive, finds the characters of the own side
    void UpdateFriends(int unused);
    // 0x803E0D4C, name descriptive, clears the status of the player
    void ClearPlayerInfo();
    void ClearIcons();                                                 // 0x803E0D84, name descriptive, stops the icons
    // 0x803E0E10, name descriptive, writes the status of a character
    static void SetPlayerInfo(CharaTask* chara, PlayerInfo* info, int index);
    // 0x803E2110, name descriptive, plays an icon next to a character
    void PlayOneshotIcon(int type, CharaTask* chara);
    // 0x80151204, name descriptive
    void PlaySpellBreakIcon(CharaTask* chara) { PlayOneshotIcon(OneshotParam::TYPE_SPELLBREAK, chara); }
    // 0x803E2410, name descriptive, count down of the skill or the condition of a character
    void DrawSkillCount(CharaTask* chara);
    // 0x803E2A30, name descriptive, draws them
    void DrawCountDown(int type, int time, atn::Vector3 position, int count, int isPowerful);
    // 0x803E3050, name descriptive: adds a mark for a target.
    void AddTargetLock(atn::Vector3 position, atn::Vector3 screenPosition, const atn::Vector2& scale, float distance);
    // 0x803E32EC, name descriptive, keeps the help of the last frame
    void UpdateButtonHelp();
    // 0x803E3384, name descriptive, the action is carried out: the help shines up and is cleared
    void ClearButtonHelp();
    // 0x803E3468, name descriptive: writes a button help.
    void SetButtonHelp(atn::D2A_Task* task, atn::D2A_Task* arrow, IconInfo* help, int isReaction);
    // 0x803E3BE8, name descriptive, opens the window for texts
    void OpenMessage(const GameMessage* message, int time, float priority);
    void AddAccessPoint(const AccessPoint& point);                     // 0x803E3C78, name descriptive, adds a mark
    // 0x803E4100, name descriptive, clears the help of a reaction
    void ClearReaction();
    // 0x803E41AC, name descriptive, starts the message of a new level
    void StartLevelUp(CharaTask* chara);
    // 0x803E43A4, name descriptive, are there new skills
    bool HasNewSkill() const;
    void ShowNewMap(int show, int no);  // 0x803E43B8, name descriptive
    void ShowNewMapGathering(int show, int);                                  // 0x803E4434, name descriptive
    void HideNewMap();                                                 // 0x803E4478, name descriptive
    // 0x803E44C4, name descriptive, name of the place
    void ShowPlaceName(int show, int place, int time);
    void HidePlaceName();                                              // 0x803E4510, name descriptive, hides it
    // 0x803E454C, name descriptive, clears everything
    void ClearAll();
    // 0x803E4950, name descriptive, hides the text of mInfoBar
    void HideInfo();
    void ShowInfo(const wchar_t* text);                                // 0x803E4978, name descriptive, shows a message
    // 0x803E4A20, name descriptive, shows the name of the first and the help of the second
    void ShowSkillInfo(const db::SkillBase* skill, const db::SkillBase* helpSkill);
    float GetInfoBarRate() const;  // 0x803E4A48, name descriptive
    // 0x803E4A5C, name descriptive: the enemies of the filter by their distance to the player, the farthest first.
    void SortEnemies(atn::static_vector<CharaSortParam, 32>* list, bool (*filter)(CharaTask*));
    // 0x803E4DD4, name descriptive, has it one of the conditions that CharaStatus::GetSlowStage counts
    static bool IsSlowed(CharaTask* chara);
    // 0x803E4E58, name descriptive after the file ui_hate_slow2: one of the marks over an enemy that is slowed.
    void SetHateMark(atn::D3AnimeInstance* anime, CharaTask* chara, atn::Vector3* offset, int isWhite);
    // 0x803E5200, name descriptive: puts the mark over the head and turns it to the camera
    void SetHateMarkPosition(atn::D3AnimeInstance* anime, CharaTask* chara, const atn::Vector3* offset);
    void StartMusicName();                                             // 0x803E58CC, name descriptive, starts ui_music
    // 0x803E58E4, name descriptive, starts arena_clear_xx
    void StartArenaClear();
    // 0x803E5940, name descriptive, is it still there
    bool IsArenaClear() const;
    // 0x803E598C, name descriptive, starts a message in the middle
    void StartCenterMessage(int type, int time, int skillId);
    // 0x803E5C60, name descriptive, starts ui_magic_3
    void StartRestChantTime(CharaTask* chara);
    void StartItemGet(int itemId, int num, int showName);              // 0x803E5E64, message for a found item
    // 0x803E627C, name descriptive, loads the pictures of a town
    void LoadTownPictures(int town);
    void ReleaseTownPictures();                                        // 0x803E63D0, name descriptive, releases them
    // 0x803E644C, name descriptive, are they still loading
    int IsLoadingTownPictures();
    void StopTownPictures();                                           // 0x803E64F0, name descriptive, stops them
    void OpenTownPictures();                                           // 0x803E656C, name descriptive, opens them
    void CloseTownPictures();                                          // 0x803E65F8, name descriptive, closes them
    void UpdateTownPictures();                                         // 0x803E668C, name descriptive, updates them
    // 0x803E6850, name descriptive, adds a counter
    void AddBarrierCount(const CharaTask* chara, int count, int max, int a);
    // 0x803E6890, name descriptive, adds the message of a skill
    void AddDiffuseMessage(CharaTask* chara, const db::SkillBase* skill);
    // 0x803E6ADC, name descriptive, starts ui_aspect_event
    void StartAspectEvent(const atn::Vector3& hitPoint1, const atn::Vector3& hitPoint2);
    // 0x803E6BB4, name descriptive, stores the target of the player
    void SetPlayerTarget(CharaTask* chara);
    // 0x803E6BF0, name descriptive, adds the number of a healing
    void AddEnemyHeal(CharaTask* chara, int value);
    bool HasEnemyHeal(const CharaTask* chara) const;                   // 0x803E6C88, name descriptive, is there one

    // Index in ReplayAnime::mAnimes, layouts of the view of the battlefield. The names follow the files.
    enum {
        REPLAY_OPEN,
        REPLAY_WAIT,
        REPLAY_SHAKE_OPEN,
        REPLAY_SHAKE_WAIT,
        REPLAY_ON,
        REPLAY_LOOP,
        REPLAY_LOOP_OPEN,
        REPLAY_REMAIN,
        REPLAY_REMAIN_LIST,  // and the next three
        REPLAY_MAX = 12
    };
    // The name is in LastWorld_tools.rso, whose debug symbols have it directly before AccessPointAnime.
    struct ReplayAnime {
        atn::D2A_Task* mAnimes[REPLAY_MAX];  // +0x00, one array: 0x8036AB18 and 0x803731E8 loop over parts of it
    };

    static GameUI* instance_;  // 0x8087F490

    float mDamageEffFrame;                                    // +0x0048, frame 0..60 of the wave of the damage effect
    float mDamageEffRate;                                     // +0x004C, strength of the effect for damage
    PlayerInfo mPlayer;                                       // +0x0050
    PlayerInfo mFriends[6];                                   // +0x00B0
    atn::static_vector<PlayerInfo*, 6> mSortedFriends;        // +0x02F0
    std::vector<OneshotParam> mOneshotParams;                 // +0x030C
    OneshotData mOneshotDatas[6];                             // +0x0318
    atn::D2A_Task* mBossFrame;                                // +0x03D8
    atn::D2A_TaskInstance* mBossHp[4];                        // +0x03DC
    atn::D2A_Task* mHpHeal;                                   // +0x03EC
    atn::static_vector<EnemyHealPopup, 32> mEnemyHealPopups;  // +0x03F0
    atn::D2A_TaskInstance* mHp[8];                            // +0x0574
    atn::D2A_TaskInstance* mHpShine[8];                       // +0x0594
    int mUnk5B4;                                              // +0x05B4, never used
    atn::D2A_Task* mPlayerHp;                                 // +0x05B8, ui_hp
    atn::D3AnimeInstance* mHate[16][5];                       // +0x05BC
    atn::D2A_TaskInstance* mPointDown[6];                     // +0x06FC
    atn::D2A_Task* mLeverOpen[2];                             // +0x0714
    atn::D2A_Task* mLeverLoop[2];                             // +0x071C
    int mLeverFrame;                                          // +0x0724, counts while mLeverOpen/mLeverLoop are shown
    int mIsLeverShown;                                        // +0x0728, set each frame while
                                                              // a gmk::Trap holds the player
    atn::D2A_Task* mEventButtonLoop;                          // +0x072C
    atn::D2A_Task* mEventButton;                              // +0x0730
    int mEventButtonFrame;                                    // +0x0734, counts while mEventButton is shown
    int mIsEventButtonShown;                                  // +0x0738, set each frame by chr::ControlBreakOpen
    atn::D2A_Task* mButtonROpen;                              // +0x073C
    atn::D2A_Task* mButtonRClose;                             // +0x0740
    atn::D2A_Task* mButtonArrow;                              // +0x0744
    IconInfo mLastButtonRHelp;                                // +0x0748, mButtonRHelp of the last frame
    IconInfo mButtonRHelp;                                    // +0x0764, drawn with
                                                              // mButtonROpen (ui file of the R button)
    IconInfo mButtonRCloseHelp;                               // +0x0780, the help that disappears, drawn with
                                                              // mButtonRClose
    IconInfo mReactionShineHelp;                              // +0x079C, drawn with mReactionShine
    atn::D2A_Task* mButtonLOpen;                              // +0x07B8
    atn::D2A_Task* mButtonLClose;                             // +0x07BC
    IconInfo mButtonLHelp;                                    // +0x07C0, drawn with mButtonLOpen
    IconInfo mButtonLCloseHelp;                               // +0x07DC, the help that disappears, drawn with
                                                              // mButtonLClose
    IconInfo mLastButtonLHelp;                                // +0x07F8, mButtonLHelp of the last frame
    atn::D2A_Task* mReactionOpen[2];                          // +0x0814
    atn::D2A_Task* mReactionLoop[2];                          // +0x081C
    atn::D2A_Task* mReactionShine[2];                         // +0x0824
    atn::D2A_Task* mReactionArrow[2];                         // +0x082C
    int mIsReactionShineShown;                                // +0x0834, 1 until mReactionShine is finished
    int mSeekShineWaitFrame;                                  // +0x0838, counts down from 90,
                                                              // then mSeekShineOpen starts anew
    atn::D2A_Task* mSeekShineOpen;                            // +0x083C
    atn::D2A_Task* mSeekShine;                                // +0x0840
    atn::D2A_Task* mSlashShine;                               // +0x0844
    atn::D2A_Task* mPointSlash;                               // +0x0848
    atn::D2A_TaskInstance* mPointSlashes[4];                  // +0x084C
    atn::static_vector<CharaTask*, 4> mSlashTargets;          // +0x085C, enemies that get the slash action
    atn::D2A_Task* mLeverRotate;                              // +0x0870
    atn::D2A_Task* mPointWallSlash;                           // +0x0874, ui_point_slash
    atn::D2A_TaskInstance* mPointWallSlashes[4];              // +0x0878, ui_point_slash
    atn::Vector3 mObjectLockHitPoint1;                        // +0x0888, one of the two corners of mObjectLockHit
    atn::Vector3 mObjectLockHitPoint2;                        // +0x0894, one of the two corners of mObjectLockHit
    atn::D2A_TaskInstance* mObjectLock[12];                   // +0x08A0
    atn::static_vector<TargetLockInfo, 12> mTargetLockInfos;  // +0x08D0
    atn::D2A_Task* mAspectEvent;                              // +0x0A84
    atn::D2A_Task* mObjectLockHit;                            // +0x0A88
    int mMagicPointNum;                                       // +0x0A8C, used elements of the next three
    atn::D2A_TaskInstance* mMagicPoint[10];                   // +0x0A90
    atn::D2A_TaskInstanceLittle* mMagicSpeed[10];                           // +0x0AB8
    atn::D2A_TaskInstanceLittle* mMagicPointGiga[10];                       // +0x0AE0
    ReplayAnime mReplay;                                      // +0x0B08
    AccessPointAnime mAccessPointAnimes[8];                   // +0x0B38
    atn::static_vector<AccessPoint, 8> mAccessPoints;         // +0x0C38, cleared before the event scripts add theirs
                                                              // (0x80398F98)
    int mIsAccessPointUsed;                                   // +0x0D3C, is mAccessPoint used
    AccessPoint mAccessPoint;                                 // +0x0D40
    atn::Vector3 mAccessPointScreenPosition;                  // +0x0D60, its place on the screen
    int mNearAccessPointNum;                                  // +0x0D6C, number of mAccessPoints that are not far
    atn::D2A_Task* mNewMapOpen;                               // +0x0D70
    atn::D2A_Task* mNewMapLoop;                               // +0x0D74
    int mNewFlashCount;                                       // +0x0D78, debug label "NewFlashCount"
    int mNewFlashCountMax;                                    // +0x0D7C, debug label "NewFlashCountMax"
    int mNewFlashInfinity;                                    // +0x0D80, debug label "NewFlashInfinity"
    int mIsNewMapShown;                                       // +0x0D84, 1 while mNewMapOpen/mNewMapLoop run
    int mShownNewMapType;                                     // +0x0D88, copy of mNewMapType when the message starts
    int mNewMapType;                                          // +0x0D8C, NEW_MAP_GATHERING: the button of Gathering
                                                              // removes the sign (0x8036CC90)
    InfoParam mInfo;                                          // +0x0D90
    int mInfoBarFrame;                                        // +0x0DB0, frames that mInfoBar stays without a text
    atn::D2A_Task* mInfoBar;                                  // +0x0DB4
    atn::D2A_Task* mItemPop;                                  // +0x0DB8
    atn::D2A_Task* mItemAtari;                                // +0x0DBC
    atn::D2A_Task* mMusic;                                    // +0x0DC0
    atn::D2A_Task* mArenaClear;                               // +0x0DC4
    int mIsBattleLoaded;                                      // +0x0DC8, are the layouts of a battle there
    int mOverlookWaitFrame;                                   // +0x0DCC, frames
    float mCursorAngle;                                       // +0x0DD0
    atn::Texture mIconMark2;                                  // +0x0DD4
    atn::Texture mIconMark2Shine;                             // +0x0E04
    atn::Texture mIconMark;                                   // +0x0E34
    atn::Texture mIconMarkShine;                              // +0x0E64
    float mRingScales[32];                                    // +0x0E94, added to the size of the rings
    atn::D2A_TaskInstanceFBig* mOverlookInfo[32];                        // +0x0F14
    CharaTask* mOverlookCharas[32];                           // +0x0F94, the characters of mOverlookInfo
    int mOverlookOrder[32];                                   // +0x1014, order of the next frame
    float mUnk1094[8];                                        // +0x1094, only cleared
    atn::D2A_TaskInstance* mOverlookSkill[8];                 // +0x10B4
    SkillEffect* mOverlookEffects[8];                         // +0x10D4, the skill effects of mOverlookSkill
    atn::D2A_Task* mCursor;                                   // +0x10F4
    atn::D2A_Task* mRotateRing;                               // +0x10F8
    int mIsRotateRingShown;                                   // +0x10FC, mRotateRing is shown in this frame
    // Not in the game, where the camera reads GLOBAL_FLAG_ROTATE_RING_SHOWN: that is only for the first player.
    int mWasRotateRingShown;
    // Half height on the screen of the picture that AutomaticDoor draws in mRotateRing.
    float mRotateRingSize;                                    // +0x1100
    atn::D2A_Task* mResultLvUp;                               // +0x1104
    atn::D2A_Task* mResultNewSkill;                           // +0x1108
    CharaTask* mResultChara;                                  // +0x110C, character of mResultParamOpen
    atn::D2A_Task* mResultParamOpen;                          // +0x1110
    atn::D2A_Task* mResultParamLoop;                          // +0x1114
    int mResultFrame;                                         // +0x1118, counts frames of
                                                              // mResultParamOpen/mResultParamLoop
    int mIsResultParamDrawn;                                  // +0x111C, mResultParamLoop was drawn once
    int mIsNewSkillListed;                                    // +0x1120, mNewSkills is filled
    int mNewSkillIndex;                                       // +0x1124, index in mNewSkills
    int mNewSkillFrame;                                       // +0x1128, frames of mResultNewSkill
    int mIsResultKept;                                        // +0x112C, holds mResultFrame before its end; set each
                                                              // frame by GameActionCamera
    atn::static_vector<const db::SkillGrowth*, 3> mNewSkills;     // +0x1130
    atn::D2A_Task* mWeakpointOpen;                            // +0x1140
    atn::D2A_Task* mWeakpointLoop;                            // +0x1144
    atn::D2A_Task* mWeakpointText;                            // +0x1148
    CharaTask* mWeakpointTarget;                              // +0x114C, character of mWeakpointOpen
    int mIsWeakpointTextShown;                                // +0x1150, mWeakpointText is open
    int mWeakpointTextFrame;                                  // +0x1154, frames of mWeakpointText, closes at 150
    atn::EffFile mAreaStartEff;                               // +0x1158, ef_ui006e
    atn::EffFile mAreaEndEff;                                 // +0x1164, ef_ui006d
    SkillEffect* mAreaEffect;                                  // +0x1170, skill effect of the area that is marked
    TacViewEffParent mAreaEffParents[8];                      // +0x1174, matrixes of mAreaStartEff and mAreaEndEff
    atn::EffFile mTacViewStartEffs[4];                        // +0x1554, ef_ui014e to ef_ui017e
    atn::EffFile mTacViewEndEffs[4];                          // +0x1584, ef_ui014d to ef_ui017d
    CharaTask* mTacViewTarget;                                // +0x15B4, target of the lines of mTacViewStartEffs
    int mIsTacViewEffShown;                                   // +0x15B8, 1 while the lines of mTacViewStartEffs exist
    TacViewEffParent mTacViewEffParents[32];                  // +0x15BC, matrixes of mTacViewStartEffs and
                                                              // mTacViewEndEffs
    int mEventIconAction;                                     // +0x253C, ICON_ACTION_, text of
                                                              // mEventIconNewMapOpen
    int mEventIconState;                                      // +0x2540, EVENT_ICON_
    atn::D2A_Task* mEventIconNewMapOpen;                      // +0x2544, ui_event_icon_new_map_opcl
    atn::D2A_Task* mEventIconNewMapLoop;                      // +0x2548, ui_event_icon_new_map_loop
    atn::D2A_Task* mMagic3;                                   // +0x254C
    atn::D2A_Task* mBattleNotices[3];                         // +0x2550, ui_in_coming_enemy, ui_strong_enemy,
                                                              // ui_tension_max
    int mBattleNoticeType;                                    // +0x255C, index in mBattleNotices
    float mBattleNoticeFrame;                                 // +0x2560, frames
    atn::D2A_Task* mCircleBreak;                              // +0x2564
    atn::static_vector<DiffuseParam, 8> mDiffuseParams;       // +0x2568
    atn::static_vector<BarrierParam, 4> mBarrierParams;       // +0x25CC
    atn::D2A_TaskInstanceLittle* mShield[4];                                // +0x2610
    CharaTask* mLockOnTarget;                                 // +0x2620, target of the player
    CharaTask* mLastLockOnTarget;                             // +0x2624, the target before it
    atn::D2A_Task* mLockOn;                                   // +0x2628
    atn::D2A_Task* mTownOpen;                                 // +0x262C, ui_shop_town%02d_op
    atn::D2A_Task* mTownOpen2;                                // +0x2630, the same
    atn::D2A_Task* mTownLoop;                                 // +0x2634, ui_shop_town%02d_loop
    int mTownState;                                           // +0x2638 (GameEventScript::WaitComShop)
    GameMessageWindow* mMessageWindow;  // +0x263C, messages and answers of the event scripts
    // +0x2640, texts of the event scripts; if set, event texts also go to GameUI::OpenMessage
    GameTextMessageWindow* mTextMessageWindow;
    int mIsMapNameShown;                                      // +0x2644, mMapName is shown
    int mMapNameId;                                           // +0x2648, id of the place in mMapName
    int mMapNameTime;                                         // +0x264C, frames that mMapName stays
    int mMapNameFrame;                                        // +0x2650, frames that mMapName is open
    atn::D2A_Task* mMapName;                                  // +0x2654
    CharaTask* mSpeaker;                                      // +0x2658, speaker of the text of
                                                              // GameVoice::OpenVoiceMessage
    int mSeekSoundStep;                                       // +0x265C, counts the half turns of mSeekShine,
                                                              // a sound at 0
    unsigned int mSoundFlags;                                 // +0x2660, sounds to play, one bit for each
    atn::MindowsScopePtr mMindowsFolder;                      // +0x2664
    // The next names are the labels of the debug folder.
    float mAccessIconSizeMin;                                 // +0x2668
    float mAccessIconSizeMax;                                 // +0x266C
    float mAccessIconDistMin;                                 // +0x2670
    float mAccessIconDistMax;                                 // +0x2674
    atn::Color mCommandF;                                     // +0x2678
    atn::Color mCommandB;                                     // +0x2688
    atn::Color mWindF;                                        // +0x2698
    atn::Color mWindB;                                        // +0x26A8
    atn::Color mEnHealF;                                      // +0x26B8
    atn::Color mEnHealB;                                      // +0x26C8
    atn::Color mFrHealB;                                      // +0x26D8
    atn::Color mFrFlameB;                                     // +0x26E8
    atn::Color mFrFreezeB;                                    // +0x26F8
    atn::Color mFrForestB;                                    // +0x2708
    atn::Color mFrHolyB;                                      // +0x2718
    atn::Color mCountDownColor0;                              // +0x2728, colours of DrawCountDown, by its type
    atn::Color mCountDownColor1;                              // +0x2738
    atn::Color mCountDownColor2;                              // +0x2748
    atn::Color mCountDownColor3;                              // +0x2758
    atn::Color mCountDownColor2Alt;                           // +0x2768
    atn::Color mCountDownColor4;                              // +0x2778
    atn::static_vector<CharaSortParam, 32> mCharaSortParams;  // +0x2788
    atn::Color mOnCursor;                                     // +0x288C, debug label "OnCursor"
    atn::Color mOnCursorShadow;                               // +0x289C, debug label "OnCursorShadow"
    int mPartyHudFriends = -1;                                // of the port, see SetPartyHudAnchors
};

#endif  // GAMEUI_H
