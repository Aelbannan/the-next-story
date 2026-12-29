#pragma once
#ifndef MP_MANAGER2_H
#define MP_MANAGER2_H

#include <string.h>
#include <types.h>
#include <wchar.h>

#include "CostumeEditParam.h"
#include "EventHookList.h"
#include "Inventory.h"
#include "MP/Table.h"
#include "MP/Text.h"
#include "MemoryTag.h"
#include "atn/Camera.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/SimpleArray.h"
#include "atn/SimpleVector.h"
#include "atn/SoundHandle.h"
#include "atn/Task.h"
#include "atn/net/FuncMessage.h"
#include "atn/net/Manager.h"
#include "atn/net/Packet.h"
#include "atn/net/PacketPack.h"
#include "atn/ptr_string.h"
#include "atn/static_string.h"
#include "atn/static_vector.h"
#include "db/CharaParam.h"
#include "std/list.h"
#include "std/vector.h"

class CharaTask;
class GameTask;
class PlayerTask;

namespace atn {
class FadeColor;
}  // namespace atn

class GimmickCommon;

namespace gmk {
struct ScriptParam;
}

namespace MP {

class Manager2;
class SaveLoad;

// The names of all structures, members and inline methods in this file are descriptive.
// Only MP::Manager2 itself is in the RTTI (0x80791710). Functions without a proven name keep their address.

enum GameMode {
    GAME_MODE_PLAYER = 0,  // everyone alone
    GAME_MODE_TEAM = 1,
    GAME_MODE_RAID = 2     // together against enemies
};

// Status that a player sends to his friends (Manager2::SendStatus). The list of the rooms shows the texts
// ID_FRIEND_LIST_MESSAGE_01 to _05 for the first five and _09 for the last one; the names follow them.
enum {
    FRIEND_STATUS_NONE = 0,        // "not connected": not in the friend rooms
    FRIEND_STATUS_RECRUITING = 1,  // the host of a room that others can join
    FRIEND_STATUS_JOINED = 2,      // a guest in a room
    FRIEND_STATUS_PLAYING = 3,     // the match has begun
    FRIEND_STATUS_STANDBY = 4,     // looks at the list of the rooms
    FRIEND_STATUS_CLOSED = 5       // the host of a room that takes nobody more
};

// Texts of Manager2::ShowNotice. Names from those of the texts, ID_INFO_BOSS_APPEAR to ID_INFO_PVP_POINTUP.
enum {
    NOTICE_BOSS_APPEAR = 0,
    NOTICE_BOSS_DISAPPEAR = 1,
    NOTICE_BOSS_TRANSFORM = 2,
    NOTICE_BOSS_ELEMENT_CHANGE = 3,
    NOTICE_BOSS_WEAK = 4,
    NOTICE_BOSS_WARNING = 5,
    NOTICE_PVP_POINTUP = 6
};

enum {
    PLAYER_MAX = 8,
    PLAYER_ID_NONE = 0xFF,
    TEAM_RED = 1,          // names descriptive, from the colors of the names; 0: not decided
    TEAM_BLUE = 2,         // also everybody in the other modes
    TEAM_NONE = 3,         // GetMyTeam without a player, GetWinnerTeam without a winner
    PENDING_MAX = 32
};

// Values of StateMachine::mState. The labels are in the string pool of the file (0x804FAF4C).
enum State {
    // The names up to 42 are the ones of the debug text (0x804F8468), which has no name for the others.
    STATE_INIT = 0,
    STATE_INIT3 = 3,
    STATE_WAIT_INIT = 5,
    STATE_OFFLINE = 7,
    STATE_REGISTER = 8,
    STATE_WAIT_REG = 9,
    STATE_MENU = 10,
    STATE_WAIT_JOIN = 11,
    STATE_LOBBY = 12,
    STATE_LOAD = 18,
    STATE_WAIT_LOAD = 19,
    STATE_WAIT_SYNC = 26,
    STATE_PLAY = 30,
    STATE_PLAY_END = 31,
    STATE_FINISH = 33,
    STATE_RANK_LOAD_TOPRANKING = 38,
    STATE_RANK_LOAD_NEARRANKING = 39,
    STATE_RANK_LOAD_FRIENDRANKING = 40,
    STATE_RANK_WAIT_LOAD_RANKING = 41,
    STATE_RANK_SHOW = 42,
    STATE_ERROR = 43
};

// Message that was sent and waits for its answer, sizeof 0x18.
struct PendingMessage {
    enum { WAIT = 0, ANSWERED = 1, FAILED = -1, UNKNOWN = -2 };

    PendingMessage() : mState(WAIT) {}

    int mUsed;                // +0x00
    int mState;               // +0x04
    int mTime;                // +0x08, frames that are left
    int mValues[2];           // +0x0C
    unsigned char mPlayer;    // +0x14
    unsigned char mSequence;  // +0x15
};

// Rules of a match, sizeof 0x5C.
// Member names without a source in their comment are descriptive.
struct MatchRule {
    MatchRule()
        : mStage(10), mPlayStage(0), mTimeLimit(300), mScoreLimit(50), mRandom(0), mHostId(-1), mPlayerNumber(6),
          mLifeRule(0), mIsDecided(0), mUseHealer(1), mCharaRule(0) {
        memset(mStartPoints, 0, sizeof(mStartPoints));
        memset(mItemIndices, 0, sizeof(mItemIndices));
        mComPlayerMax = 0;
    }

    // Bits of mCharaRule. Names from the texts that the lobby shows for them (0x804C08DC).
    enum { CHARA_RULE_WARRIORS = 4, CHARA_RULE_WIZARDS = 8 };

    // The numbers in the names are the offsets in Manager2.
    int mStage;                // +0x00
    int mPlayStage;            // +0x04
    int mTimeLimit;            // +0x08, "Time limit" in seconds, -1 for none
    int mScoreLimit;           // +0x0C, "Score limit"
    int mStartPoints[8];       // +0x10
    int mItemIndices[3];       // +0x30
    int mRandom;               // +0x3C
    int mHostId;               // +0x40
    int mPlayerNumber;         // +0x44, number of players, set by MESSAGE_RULE_PLAYER_NUMBER
    int mComPlayerMax;         // +0x48
    int mLifeRule;             // +0x4C, 1 to 5: 5 to 1 lives, 0: no limit; its last byte shows the levels on the screen
                               // (0x803D022C)
    int mIsDecided;            // +0x50
    int mUseHealer;            // +0x54
    unsigned char mCharaRule;  // +0x58, flags CHARA_RULE_ (0x804C08DC)
};

typedef atn::net::Ranking Ranking;

// sizeof 0x10
struct StateMachine {
    StateMachine() : mState(STATE_INIT), mPrevState(0) {}

    void SetState(int state);  // 0x804FB224, name descriptive: sets mState and keeps the old one in mPrevState
    // Assignment and conversion like a number; 0x804D16A0 and 0x804D5F08.
    StateMachine& operator=(int state) {
        SetState(state);
        return *this;
    }
    operator int() const { return mState; }
    int GetState() const { return mState; }  // 0x804D5FAC

    int mState;      // +0x00
    int mPrevState;  // +0x04
};

// The part of Equip that is sent with the MESSAGE_PLAYER_INFO_PROTECTOR, sizeof 0x4C.
struct EquipBase {
    EquipBase() : mNumber(-1), mHasColors(0), mOptions(-1) {}

    int mNumber;                      // +0x00, EquipParam::mNumber, or -1
    unsigned short mHasColors : 1;    // +0x04, has it colours
    unsigned short mIsHidden : 1;
    unsigned short mArmorEffect : 8;
    unsigned short mUnk04_003F : 6;  // never used
    unsigned int mOptions;            // +0x08, for CostumeEditParam::mOptions (0x80564FA8)
    CostumeEditParamEx mColors;        // +0x0C
};

// MESSAGE_PLAYER_INFO_PROTECTOR (0x804D8914): one piece of the equipment.
struct EquipData : atn::net::FuncMessagePayload {
    int mSlot;        // +0x00
    EquipBase mBase;  // +0x04
};

// MESSAGE_PLAYER_INFO_WEAPON (0x804D8914): one weapon.
struct WeaponData : atn::net::FuncMessagePayload {
    int mSlot;    // +0x00
    int mWeapon;  // +0x04
};

// One piece of the equipment of a character, sizeof 0x314.
struct Equip : EquipBase {
    CostumeEditParam mParam;  // +0x04C, colours
};

// What a player wears and carries, sizeof 0xC60.
// Descriptive name; the copies in std::swap show that it is a structure.
struct PlayerEquip {
    PlayerEquip() {
        for (int i = 0; i < 4; i++) {
            mWeapon[i] = -1;
        }
    }

    Equip mEquip0;   // +0x000, the slots 0 to 3; no array, their constructors are inlined in MP::PlayerInfo::PlayerInfo
    Equip mEquip1;   // +0x314
    Equip mEquip2;   // +0x628
    Equip mEquip3;   // +0x93C
    int mWeapon[4];  // +0xC50
};

// Status of a player that is sent to the others, sizeof 0x7C.
struct PlayerStatus {
    PlayerStatus() { memset(this, 0, sizeof(*this)); }

    int mUnk00;       // +0x00, never used
    int mUnk04;       // +0x04, never used
    float mUnk08;     // +0x08, never used
    float mUnk0C;     // +0x0C, never used
    float mUnk10;     // +0x10, never used
    float mUnk14;     // +0x14, never used
    float mUnk18;     // +0x18, never used
    float mUnk1C;     // +0x1C, never used
    int mUnk20;       // +0x20, never used
    int mUnk24[16];   // +0x24, never used
    int mUnk64[6];    // +0x64, never used
};

// sizeof 0x1C
struct PlayerSetting {
    int mChara;     // +0x00, number of the character
    int mUnk04[2];  // +0x04, never used
    int mUnk0C;     // +0x0C, never used
    int mUnk10[2];  // +0x10, never used
    int mUnk18;     // +0x18, never used
};

// Score of a player. It stays as it is while the end of a match is prepared (play steps 3 and 4).
struct PlayerScore {
    void SetScore(int value);  // 0x8050128C, name descriptive
    void Add(int value) {
        int score = mScore + value;
        SetScore(score > 0 ? score : 0);
    }

    int GetScore() const { return mScore; }  // 0x804D65A0

    int mScore;  // +0x00
};

// The flags of a player as they are sent.
union PlayerFlags {
    unsigned int mValue;
    struct {
        unsigned int mValid : 1;
        unsigned int mUnk0D0_40000000 : 1;  // never used
        unsigned int mUnk0D0_20000000 : 1;  // the receiver does not use it
        unsigned int mReady : 1;
        unsigned int mLoaded : 1;
        unsigned int mPlayEnd : 1;
        unsigned int mTeam : 4;
        unsigned int mUnk0D0_003FC000 : 8;  // never used
        unsigned int mUnk0D0_00002000 : 1;  // the receiver does not use it
        unsigned int mUnk0D0_00001000 : 1;  // the receiver does not use it
        unsigned int mLobbyState : 2;
        unsigned int mMapVote : 4;    // map wanted by the player (0x804BED2C)
        unsigned int mMapNumber : 4;  // map chosen by the host (0x804C2610)
        unsigned int mIsStartLocked : 1;
        unsigned int mUnk0D0_00000001 : 1;  // never used
    };
};

// What PlayerInfo and ListEntry have in common (0x805011D0 takes both).
struct CharaSlot {
    CharaSlot() : mChara(0) {}

    CharaTask* mChara;     // +0x00
    db::CharaIdTable mIdTable;  // +0x04
    PlayerStatus mStatus;  // +0x34
};

// One player, sizeof 0xD5C (0x802B592C), constructor 0x804D16FC, destructor 0x804D1FDC.
// Member names without a source in their comment are descriptive.
struct PlayerInfo : CharaSlot {
    // Values of mLobbyState. Names descriptive.
    enum {
        LOBBY_STARTS = 0,   // the host starts the match, see AnnounceStart
        LOBBY_CHOOSES = 1,  // chooses a character
        LOBBY_NONE = 2
    };
    PlayerInfo() {
        Clear();
    }

    int GetReady() const { return mReady; }  // inlined in MP::Manager2::AreAllReady, the name is descriptive
    // 0x804D1F70, name descriptive
    void Clear() {
        mId = PLAYER_ID_NONE;
        mScore.SetScore(0);
        mFlags = 0;
        mSetting.mChara = 0;
        mRespawnTime = 0;
        mProtectionTime = -1;
        mProtectionFlags = 0;
        mAnsweredMask = 0;
        mUnkD54 = -1;
        mSortScore = 0;
        mPrevChara = 0;
        mPrevFlags = 0;
    }

    unsigned char GetNextSequence() { return mSequence++; }  // 0x804D64B8

    PlayerSetting mSetting;       // +0x0B0
    unsigned char mId;            // +0x0CC, console in the low half, number of a computer player in the high half
    union {
        unsigned int mFlags;      // +0x0D0
        struct {
            unsigned int mValid : 1;
            unsigned int mIsOwn : 1;  // the player of this console
            unsigned int mUnk0D0_20000000 : 1;  // "C" of the debug text; only cleared
            unsigned int mReady : 1;
            unsigned int mLoaded : 1;
            unsigned int mPlayEnd : 1;
            unsigned int mTeam : 4;
            unsigned int mLevel : 8;  // the debug text calls it "Level"
            unsigned int mUnk0D0_00002000 : 1;  // always 0, only sent
            unsigned int mIsEndPhase : 1;  // the local flag 251 is 3: the own match has ended; only sent
            unsigned int mLobbyState : 2;  // LOBBY_
            unsigned int mMapVote : 4;    // map wanted by the player (0x804BED2C)
            unsigned int mMapNumber : 4;  // map chosen by the host (0x804C2610)
            unsigned int mIsStartLocked : 1;  // only used of the host: the match cannot be started
            unsigned int mUnk0D0_00000001 : 1;  // never used
        };
    };
    union {
        unsigned int mPrevFlags;  // +0x0D4
        struct {
            unsigned int mUnk0D4_FC000000 : 6;  // never used
            unsigned int mPrevTeam : 4;
            unsigned int mUnk0D4_003FFFFF : 22;  // never used
        };
    };
    int mPrevChara;               // +0x0D8
    PlayerScore mScore;           // +0x0DC
    int mDefeatNum;               // +0x0E0
    int mDeathNum;                // +0x0E4
    PlayerEquip mEquip;           // +0x0E8
    int mRespawnTime;             // +0xD48
    int mProtectionFlags;         // +0xD4C, 0xC00 while mProtectionTime runs
    short mProtectionTime;        // +0xD50
    unsigned char mSequence;      // +0xD52
    unsigned char mAnsweredMask;  // +0xD53
    int mUnkD54;                  // +0xD54, never read
    int mSortScore;               // +0xD58, sort key
};

// How a character is named in a message: nobody, a player by its id or an entry of the list by its index.
struct TargetId {
    enum { NONE = 1, PLAYER = 2, ENTRY = 3 };

    unsigned char mType;  // +0x00
    unsigned char mId;    // +0x01
};

// Enemy that all consoles know by its index, sizeof 0xB4.
struct ListEntry : CharaSlot {
    unsigned int mIsLocal : 1;      // +0xB0, "Local": this console moves it
    unsigned int mUnkB0_7FFFFFFF : 31;  // never used
};

// Result of a match, sizeof 0x6B34. The numbers in the names from +0x6AF0 on are the offsets in Manager2.
// Member names without a source in their comment are descriptive.
struct MatchResult {
    // Values of mResult. Names descriptive.
    enum { RESULT_NONE = 0, RESULT_END = 1, RESULT_RAID_WON = 3 };
    // Values of mOutcome. Names from the layouts arena_win_xx.d2a and so on, which D2AMpMenuResult shows for them.
    enum {
        OUTCOME_WIN = 0, OUTCOME_LOSE = 1, OUTCOME_DRAW = 2, OUTCOME_CLEAR = 3, OUTCOME_FAILED = 4, OUTCOME_NONE = 5
    };
    void Clear() {
        mResult = RESULT_NONE;
        mOutcome = OUTCOME_NONE;
        mPlayers.clear();
        mRank = -1;
        mPlaceKind = -1;
        mItemId = 0;
        mItemNum = 0;
        mExp = 0;
        mTotalExp = 0;
        mRankData = 0;
        mIsRankUp = 0;
        mRankItemId = 0;
        mRankItemNum = 0;
        memset(mPlayerItemIds, -1, sizeof(mPlayerItemIds));
    }

    int mResult;                                          // +0x0000, RESULT_
    int mOutcome;                                         // +0x0004
    atn::static_vector<PlayerInfo, PLAYER_MAX> mPlayers;  // +0x0008
    int mRank;                                            // +0x6AEC
    int mPlaceKind;                                       // +0x6AF0, which points of the table the player gets, 0 to 2
    int mItemId;                                          // +0x6AF4
    int mItemNum;                                         // +0x6AF8
    int mExp;                                             // +0x6AFC
    int mTotalExp;                                        // +0x6B00
    const SettingTable::Rank* mRankData;                    // +0x6B04
    int mIsRankUp;                                        // +0x6B08
    int mRankItemId;                                      // +0x6B0C, SettingTable::Rank::mItemId of the new rank
    int mRankItemNum;                                     // +0x6B10, SettingTable::Rank::mItemNum of the new rank
    int mPlayerItemIds[8];                                // +0x6B14
};

// Vtable 0x807916E8, constructor 0x804D0328, sizeof 0x9A88 (0x80572EDC).
// Member names without a source in their comment are descriptive.
class Manager2 : public atn::Task {
public:
    static Manager2* Instance();  // 0x800F7F90, weak function in the game
    // 0x804F1064, the number of support powers in the message of a hit. Its class is a guess: the game does not inline
    // it, as every static function that is called through Instance().
    static unsigned int GetWeaponSPNum() { return 6; }  // 0x804F1064, name descriptive
    // weak at 0x803FAEB4, name descriptive
    static bool IsHostInstance() { return Instance() != 0 && Instance()->IsHost() != 0; }
    static Manager2* SetTask(atn::Task* parent);  // 0x80572EDC, inline (it is among the weak functions there)

    static Manager2* instance_;  // 0x8087F610, name descriptive as in the sister classes

    explicit Manager2(atn::Task* parent);
    static void OnEvent(int type, void* target, void* param);  // 0x804EB938, name descriptive: EventHookList::Func
    static void OnProfilerTimer(void* listener, void* value);  // 0x804F60D8, name descriptive
    static void OnHostUpdateTimer(void* listener, void* value);  // 0x804F60DC, name descriptive
    static void OnHostPingTimer(void* listener, void* value);  // 0x804F60E0, name descriptive

    virtual ~Manager2();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();

    void SendLobbyData(PlayerInfo* player, int type);  // 0x804D8250, name descriptive: sends LobbyData of a player
    void SendFinalLobbyData();  // 0x804D8614, name descriptive: sends the last lobby data before the match
    void WaitFinalLobbyData();  // 0x804D87B4, name descriptive: waits for the last lobby data of all players
    void SendOwnEquip();  // 0x804D8914, name descriptive: sends the equipment of the own player
    void WaitEquipAnswers();  // 0x804D90E4, name descriptive: waits for the answers to the equipment
    void SendSync();  // 0x804D97F4, name descriptive: sends the sync message
    void WaitSync();  // 0x804D9970, name descriptive: waits for the sync message of all players
    // 0x804D9BF8, name descriptive: keeps the values of the new rank, which nobody reads, and sets mCountdown
    int StartRankUp(int totalExp, int rankItemId, int rankItemNum);
    unsigned int UpdateLobbyAnswers(PlayerInfo* player, int);  // 0x804D9C18, name descriptive
    bool UpdateCountdown(int updateAtEnd);  // 0x804DA2D4, name descriptive: counts mCountdown down
    void PlayStartSe();  // 0x804DA350, name descriptive: plays sStartSe
    void StopVoices();  // 0x804DA39C, name descriptive
    void PlayCheerSound();  // 0x804DA3F8, name descriptive: starts mCheerSound
    void SkipNotices();  // 0x804DA47C, name descriptive
    void ShowNotice(int no);  // 0x804DA490, name descriptive: shows a NOTICE_ in the cockpit
    // 0x804DA4A4, name descriptive: AI target table of the own computer players
    void SetComPlayerAiTargets(int enableAiTarget);
    void AddScore(CharaTask* chara, int score);  // 0x804DB1C8, name descriptive
    void GivePlaceItem();  // 0x804DA694, name descriptive: treasure box item by the present place, when a player gets up
    int StartMatching();  // 0x804DB478, name descriptive: sets the match keys and joins a session
    int GetPlayTime() const;  // 0x804DB3B8, name descriptive
    int GetRestTime() const;  // 0x804DB40C, name descriptive
    PlayerInfo* FindPlayerById(unsigned int id);  // 0x804DD15C, name descriptive
    // 0x804DBD0C, name descriptive: clears the players and calls LeaveSession of the network
    int LeaveSession(int kind);
    int SplitFields(char* text, char** fields);  // 0x804DBE28, name descriptive
    int GetFriendFields(int no, char* text, char** fields, int* state);  // 0x804DBECC, name descriptive
    int GetFriendStatus(int no);  // 0x804DC118, name descriptive: FRIEND_STATUS_ of a friend, or -1
    int SendRoomStatus();  // 0x804DC35C, name descriptive: RECRUITING as the server, else JOINED
    int UpdateServerStatus(int status);  // 0x804DC378, name descriptive: sends the status again if the own text differs
    int SendStatus(int status);  // 0x804DC454, name descriptive: FRIEND_STATUS_
    bool SendFirstStatus();  // 0x804DC688, name descriptive: sends FRIEND_STATUS_NONE once after the connection
    int GetFriendPlayerNum(int no);  // 0x804DC7C4, name descriptive
    int GetFriendPlayerMax(int no);  // 0x804DC810, name descriptive
    void UpdateFriendNames();  // 0x804DC85C, name descriptive: refreshes the names of the friends
    // 0x804DCA50, name descriptive: always 0. The callers ask for the modes 0, 1 and 2. They may be GAME_MODE_ values,
    // but D2AMpMenu::DrawGame has 2 beside the battle and 0 beside the raid. The signs "friend_online" of the menus
    // depend on it, so they are switched off, although the friends still send their mode (GetFriendStatus).
    int IsFriendInMode(int friendNo, int mode);
    void AddComPlayers();  // 0x804DCA58, name descriptive
    int GetSlotTeam(int id);  // 0x804DD1AC, name descriptive: team of a computer player
    int GetHealerChara(int mode);  // 0x804DD284, name descriptive: character of the healer
    void GetNextChara(int, int* chara);  // 0x804DD298, name descriptive: next character that can be chosen
    void GetPrevChara(int, int* chara);  // 0x804DD340, name descriptive: previous character that can be chosen
    CharaTask* GetHealerComPlayer();  // 0x804DD3F4, name descriptive
    int ChooseComChara(int id, int healer);  // 0x804DD578, name descriptive: chooses the character of a computer player
    int SetPlayerTeam(PlayerInfo* player, int team);  // 0x804DD9D0, name descriptive
    void ShuffleTeams();  // 0x804DDA08, name descriptive
    void SendEnterSetting();  // 0x804DDD54, name descriptive: the server sends MESSAGE_ENTER_SETTING
    int AnnounceStart(int mode);  // 0x804DDE38, name descriptive: the host clears its mLobbyState and sends it
    void ChooseRandomCharas();  // inlined in MP::Manager2::PrepareTeams, descriptive name
    int PrepareTeams();  // 0x804DE000, name descriptive
    int StartGame(int menuMode);  // 0x804DE2FC, name descriptive: starts it in the network; mode of D2AMpMenu
    int AreAllAnswered(int* num, unsigned char* found);  // 0x804DE564, name descriptive
    void RemoveLeftPlayers();  // 0x804E9364, name descriptive
    void AssignEnemies();  // 0x804E9C68, name descriptive: shares the enemies out to the consoles
    int CreateGameTask();  // 0x804DE888, name descriptive
    void DeleteGameTask(bool initSlots);  // 0x804DF120, name descriptive
    void InitSlots();  // 0x804DF314, name descriptive
    int IsGameTaskLoading();  // 0x804DF408, name descriptive: is the task or a player still loading
    void StoreResult();  // 0x804DF4BC, name descriptive
    void MakeResult();   // 0x804E4490, name descriptive
    void GiveResultItem();  // 0x804E49A8, name descriptive
    int GetSavedChapterNo();  // 0x804E4A24, name descriptive: chapter number of the save data
    // 0x804E4A64, name descriptive: 0 won, 1 good, 2 lost. Looks at mResult and not at player.
    int CalcPlaceKind(const PlayerInfo* player);
    int GetPlace(const PlayerInfo* player);  // 0x804E4B48, name descriptive: place of a player in the result
    int GetLastPlace();  // 0x804E4C38, name descriptive
    int GetWinnerTeam() const;  // 0x804E4C60, name descriptive: team that has won, 3 if none
    int GetGainedExp(const PlayerInfo* player);  // 0x804E4D74, name descriptive: experience that a player gets
    int RequestRanking(int type, bool isFirst);  // 0x804E4DD8, name descriptive
    void EndRanking();  // 0x804E4E78, name descriptive: ends the ranking request
    void UpdateRespawns();  // 0x804E4EB4, name descriptive: brings the defeated characters back
    void PlayRandomVoice();  // inlined in MP::Manager2::UpdatePlay, descriptive name
    void UpdatePlay();  // 0x804E5BC8, name descriptive: updates the match: time, score, end
    void UpdateSync();  // 0x804E651C, name descriptive: sends what sSendSchedule asks for in this frame
    void DecidePlayRule();  // 0x804E67A0, name descriptive: the host decides the rule of the match
    void SendStatusData();  // 0x804E6DD4, name descriptive
    void SendCharaData();  // 0x804E762C, name descriptive
    void SendMoveData();  // 0x804E7AC4, name descriptive
    int SayMessage(int no);  // 0x804E82C8, name descriptive: says a message of the message menu
    int SayMenuText(int no);  // 0x804E8A84, name descriptive: shows a text of the menu as a message
    int NotifyDefeat(const CharaTask* attacker, const CharaTask* target);  // 0x804E8BF8, name descriptive
    int ShowMessage(PlayerInfo* player, unsigned short chara, unsigned short no);  // 0x804F50E0, name descriptive
    int IsPlayState();  // 0x804EA524, name descriptive: the same test as IsPlaying
    void SetStage(int stage, int send);  // 0x804EA538, name descriptive
    int GetStageNum(int mode);  // 0x804EA5E0, name descriptive
    void SetTimeLimit(int seconds, int send);  // 0x804EA60C, name descriptive
    void SetPlayerNumber(signed char value, int send);  // 0x804EA6B4, name descriptive, after the message
    void SetScoreLimit(int score, int send);  // 0x804EA760, name descriptive
    void SetLifeRule(int lifeRule, int send);  // 0x804EA814, name descriptive: sets mLifeRule and sends it
    void EndOwnPlay(int pause);  // 0x804EA8BC, name descriptive: ends the match for the own player
    int GetConnectType();  // 0x804EAA54, name descriptive: GetConnectType of the network
    void SetConnectType(int value);  // 0x804EAA60, name descriptive: SetConnectType of the network
    void SetPlayerMax(int num);  // 0x804EAA6C, name descriptive: SetPlayerMax of the network
    // 0x804EAA88, name descriptive: puts a character on a start position
    void SetStartPosition(CharaTask* chara, int fixed, int random);
    TargetId GetTargetId(const CharaTask* chara);  // 0x804EAEE4, name descriptive
    int GetValidPlayerNum();  // 0x804EAFD4, name descriptive
    int IsOwnSide(const CharaTask* chara);  // 0x804EB014, name descriptive
    int IsHost();  // 0x804EB1B0, name descriptive
    int AreAllReady(int* num);  // 0x804EB270, name descriptive: are all players ready
    int AreTeamsFilled();  // 0x804EB2DC, name descriptive: has each team its players
    int IsComPlayerIndex(int index);  // 0x804EB3D0, name descriptive
    int IsComChara(const CharaTask* chara) const;  // 0x804EB404, name descriptive
    int IsComPlayer(const PlayerInfo* player) const;  // 0x804EB484, name descriptive
    int IsOwnComPlayer(const PlayerInfo* player) const;  // 0x804EB4B0, name descriptive
    // Inferred, no symbol shows it: MP::Manager2::OnEvent loads the manager like this, and IsComPlayerIndex is the same
    // for IsComPlayer. The name is descriptive.
    int IsOwnComPlayerIndex(int index) const { return IsOwnComPlayer(&mPlayers[index]); }
    int IsAllPlayersLoaded();  // 0x804EB5DC, name descriptive
    Equip* GetPlayerProtector(const CharaTask* chara, int slot);  // 0x804EB654, name descriptive
    int GetPlayerWeapon(const CharaTask* chara, int slot);  // 0x804EB754, name descriptive
    // 0x804EB7C8, name descriptive: player of a character, 0 if none
    PlayerInfo* FindPlayerByChara(const CharaTask* chara);
    // 0x804EB818, name descriptive: entry of the second list, 0 if none
    ListEntry* FindEntryByChara(const CharaTask* chara);
    PlayerInfo* GetMyPlayerInfo();                    // 0x804EB874, name descriptive: player of this console
    void fn_804F5A98();  // 0x804F5A98, empty; called after PacketPack::Update
    const wchar_t* GetStageText(int mode, int no);  // 0x804FA7CC, name descriptive
    const wchar_t* GetRankName(int exp);  // 0x804FA890, name descriptive: name of the rank with these points
    const wchar_t* GetRankNameByPoint(int exp);  // 0x804FA8EC, name descriptive: the same from other texts
    void SendChara(int chara, bool now);  // 0x804FA94C, name descriptive: sends the chosen character
    void SendPlayerState(bool now, PlayerInfo* player);  // 0x804FAA80, name descriptive
    bool SendTeam(int team, PlayerInfo* player, int* sequence, bool now);  // 0x804FAB44, name descriptive
    void ShowErrorMessage(int message);  // 0x804FAD4C, name descriptive
    const wchar_t* GetErrorReason(int* code, int value);  // 0x804FAF4C, name descriptive
    void DrawDebugInfo();  // 0x804F8468, name descriptive
    void PrepareMenu();  // 0x804FB678, name descriptive: picture and music of the menus
    bool IsCheating(PlayerTask* player) const;  // 0x804FB96C, name descriptive
    int IsStartLocked();  // 0x804FC014, name descriptive
    void SetStartLocked(int locked);  // 0x804FC0D8, name descriptive
    void SetError(int message, int nextState);  // 0x804FB474, name descriptive
    void OnDvdError();  // 0x804FB534, name descriptive: sets mConnectionLost
    void UpdateInputUsed();  // 0x804FB554, name descriptive: notes if a controller is used
    int GetComPlayerLimit(int mode);  // 0x804FB624, name descriptive: limit of computer players of a mode
    void ClearComPlayerMax();  // 0x804FB66C, name descriptive: clears mComPlayerMax

    // Inlined in CharaTask::DrawRegister, name descriptive.
    bool IsPlayRunning() const { return mState == STATE_PLAY && GetPlayStep() < 5; }  // 0x803D6DF4, name descriptive
    // Nothing calls it now, see MP::IsVersusBattle. The name is descriptive.
    bool IsVersusMode() const { return GetMode() == GAME_MODE_PLAYER || GetMode() == GAME_MODE_TEAM; }
    // MP::IsVersusBattle tests the same and the instance; through this one its users differ.
    PlayMessageTable& GetMessages() { return mMessages; }
    // Player on a console, 0 if none. Inlined in the menus (0x804BC4BC).
    PlayerInfo* FindPlayer(unsigned char id) {
        for (int i = 0; i < (int)mPlayers.size(); i++) {
            PlayerInfo* player = &mPlayers[i];
            if (player->mValid == 1 && id == player->mId) {
                return player;
            }
        }
        return 0;
    }
    // The same for reading only. Inlined in MP::D2AMpMenuLobby::ShowLayouts and Execute, whose
    // registers need the const.
    const PlayerInfo* FindMember(unsigned char id) const {
        for (int i = 0; i < (int)mPlayers.size(); i++) {
            const PlayerInfo* player = &mPlayers[i];
            if (player->mValid == 1 && id == player->mId) {
                return player;
            }
        }
        return 0;
    }
    // The const version is inferred from IsComChara, which only reads.
    const PlayerInfo* FindPlayerByChara(const CharaTask* chara) const {
        for (int i = 0; i < (int)mPlayers.size(); i++) {
            const PlayerInfo* player = &mPlayers[i];
            if (player->mValid == 1 && player->mChara == chara) {
                return player;
            }
        }
        return 0;
    }
    short GetLobbyTimer() const { return mLobbyTimer; }

    // Inlined in the menus.
    unsigned int CheckLocalPlayer(int unused) { return UpdateLobbyAnswers(GetMyPlayerInfo(), unused); }
    void SendLocalPlayer(int type) { SendLobbyData(GetMyPlayerInfo(), type); }

    unsigned char GetLifeRule() const { return mRule.mLifeRule; }
    int GetPlayStep() const { return mPlayStep; }             // 0x803D6E1C
    void SetPlayStep(int value) { mPlayStep = value; }        // 0x804D6010
    void CountDownTimeout() { mTimeout--; }                        // 0x804D5F6C, name descriptive
    void SetTimeoutTime(int time) { mTimeout = time; }        // 0x804D6388
    bool IsTimeoutOver() const { return mTimeout <= 0; }      // 0x804D6394
    void SetOwnDamage(unsigned char isOwnDamage) { mIsOwnDamage = isOwnDamage; }  // 0x804D6040
    void fn_804D605C() { mUnk99A4.clear(); }                  // 0x804D605C; the list is never read
    void SetUseHealer(int useHealer) { mRule.mUseHealer = useHealer; }  // 0x804D620C
    int GetTimeLimit() const { return mRule.mTimeLimit; }     // 0x804E5BC8
    int GetMode() const { return mGameMode; }                 // 0x804D63D4
    bool IsJoinWaiting() const { return mJoinWait > 0; }        // 0x804D6650, name descriptive
    int GetStartLife() const {                                 // 0x804D6424, name descriptive
        switch (GetLifeRule()) {
        case 1:
            return 5;
        case 2:
            return 4;
        case 3:
            return 3;
        case 4:
            return 2;
        case 5:
            return 1;
        }
        return 5;
    }
    bool IsLastMinute() const { return GetRestTime() >= 0 && GetRestTime() < 60; }

    // Team of the own player and of the others, 3 for none.
    unsigned int GetMyTeam() {
        PlayerInfo* player = GetMyPlayerInfo();
        return player != 0 ? player->mTeam : 3;
    }
    unsigned int GetOtherTeam() {
        if (mGameMode != GAME_MODE_TEAM) {
            return GetMyTeam();
        }
        PlayerInfo* own = GetMyPlayerInfo();
        if (own != 0) {
            for (int i = 0; i < (int)mPlayers.size(); i++) {
                PlayerInfo* player = &mPlayers[i];
                if (player->mValid == 1 && player->mChara != 0 && player->mTeam != own->mTeam) {
                    return player->mTeam;
                }
            }
        }
        return 3;
    }
    int GetTeamNum(unsigned int team) {
        int num = 0;
        for (int i = 0; i < (int)mPlayers.size(); i++) {
            PlayerInfo* player = &mPlayers[i];
            if (player->mValid && player->mChara != 0 && player->mTeam == team) {
                num++;
            }
        }
        return num;
    }
    int GetTeamScore(int team) const {
        int scores[3];
        memset(scores, 0, sizeof(scores));
        for (unsigned int i = 0; i < mResult.mPlayers.size(); i++) {
            const PlayerInfo& player = mResult.mPlayers[i];
            scores[player.mTeam] += player.mScore.mScore;
        }
        return scores[team];
    }

    int GetRespawnTime() const {
        if (mGameMode == GAME_MODE_RAID) {
            return mRespawnTime;
        }
        return mRespawnTime / 3;
    }

    // 0x804D5F10, inlined in Em204MulueMp::ShootStings.
    PlayerInfo* GetPlayer(int index) {
        if (index >= 0 && index < GetPlayerNum()) {
            return &mPlayers[index];
        }
        return 0;
    }
    int GetPlayerNum() const { return mPlayers.size(); }  // 0x804D5F3C
    void SetState(int state) { mState.SetState(state); }  // 0x804D6030
    void SetComPlayerMax(int value) {
        mRule.mComPlayerMax = value;
        if (value > 6) {
            mRule.mComPlayerMax = 6;
        }
    }

    CharaTask* GetTarget(const TargetId& target);  // inlined in 0x804CF640, the opposite of 0x804EAEE4
    int GetEntryIndex(const CharaTask* chara);
    // Descriptive name. The place of vector<ListEntry>::operator[] among the weak functions shows that a function of
    // this class uses it alone, without size().
    ListEntry* GetEntry(int index) { return &mEntries[index]; }

    void SetSyncFlag(unsigned char id, int flag) { mSyncFlags[id] = flag; }
    void SetReadyFlag(unsigned char id, int flag) { mReadyFlags[id] = flag; }
    int GetState() const;  // state, 0x804EE034, name descriptive
    void SetLobbyTimerWait(short frames);  // 0x804EE03C, name descriptive: frames that the lobby timer waits
    PlayerInfo* FindComputerPlayer(const unsigned char id) {
        if ((id & 0xF0) != 0) {
            for (int i = 0; i < mPlayers.size(); i++) {
                PlayerInfo* player = &mPlayers[i];
                if (id == player->mId) {
                    return player;
                }
            }
        }
        return 0;
    }
    // Is a player in another team than the own one.
    bool IsEnemy(const PlayerInfo* player) {
        bool enemy = false;
        if (mGameMode != GAME_MODE_RAID) {
            enemy = GetMyPlayerInfo() != 0 && player != 0 && GetMyPlayerInfo()->mTeam != player->mTeam;
        }
        return enemy;
    }
    // Number of characters in the team of a character.
    int GetTeamNum(const CharaTask* chara) {
        if (mGameMode == GAME_MODE_PLAYER) {
            return 1;
        }
        PlayerInfo* player = FindPlayerByChara(chara);
        if (player == 0) {
            return 0;
        }
        return GetTeamNum(player->mTeam);
    }
    void SetLobbySequence(int id, int sequence) { mLobbySequences[id] = sequence; }
    const char* GetModeText();
    bool CheckFriendKey(int no);
    // Messages that wait for their answer.
    // 0x804F5A9C, name descriptive: adds one, 0 if there is no place
    unsigned int AddPending(unsigned char player, int time, unsigned char sequence);
    int* GetPendingData(unsigned char sequence);  // 0x804F5B0C, name descriptive: data that came with the answer
    int ReleasePending(unsigned char sequence);   // 0x804F5CA0, name descriptive: releases one
    int GetPendingState(unsigned char sequence);  // 0x804F5E3C, name descriptive: PendingMessage::mState
    void UpdatePending();                         // 0x804F5FD0, name descriptive: counts the time down
    PendingMessage* FindPending(unsigned char sequence) {
        for (int i = 0; i < PENDING_MAX; i++) {
            if (mPending[i].mUsed != 0 && mPending[i].mSequence == sequence) {
                return &mPending[i];
            }
        }
        return 0;
    }
    PendingMessage* FindFreePending() {
        for (int i = 0; i < PENDING_MAX; i++) {
            if (mPending[i].mUsed == 0) {
                return &mPending[i];
            }
        }
        return 0;
    }

    // Weak functions in the game, emitted in GameUI.cpp. The names are descriptive.
    // 0x803D7060, name descriptive; IsPlayState is a second function with this test
    int IsPlaying() const { return mState == STATE_PLAY; }
    void ClearResult() { mResult.Clear(); }
    MatchResult* GetResult() { return &mResult; }  // 0x8037308C

    // Points between the title that is reached and the next one. Inlined in MP::D2AMpMenuResult::SetOwnResult,
    // the name is descriptive.
    int GetTitleRange(int exp) const {
        return mSettingTable.FindReachedRank(exp) != 0 ? mSettingTable.FindReachedRank(exp)->mRange
                                                       : mSettingTable.GetRank(0).mPoint;
    }

    PendingMessage mPending[PENDING_MAX];     // +0x0048
    int mRankUpTotalExp;                      // +0x0348, never read, like the next two; see StartRankUp
    int mRankUpItemId;                        // +0x034C
    int mRankUpItemNum;                       // +0x0350
    atn::static_vector<atn::net::Manager::Player, PLAYER_MAX> mResultConsoles;  // +0x0354
    int mUnk4F8;                              // +0x04F8, only cleared
    StateMachine mState;                      // +0x04FC, passed by value with 8 bytes in MP::OnEnemyUpdateLoc
    int mLastMemberNum;                       // +0x0504
    short mLobbyTimer;                        // +0x0508, time until the start in the lobby, -1 for none (0x804BE40C)
    short mLobbyTimerWait;                    // +0x050A
    int mPlayStep;                            // +0x050C
    atn::MindowsScopePtr mMindows;            // +0x0510, "Multiplayer"
    SaveLoad* mSaveLoad;                      // +0x0514
    int mGameInfo;                            // +0x0518, "Game info"
    int mDebugInfo;                           // +0x051C, "Debug info"
    int mClientsInfo;                         // +0x0520, "Clients info"
    int mPlayersInfo;                         // +0x0524, "Players info"
    int mControlInfo;                         // +0x0528, "Control info"
    int mPropagateSetting;                    // +0x052C, "Propagate Setting"
    int mUnk530;                              // +0x0530, never read
    int mIsTimeUp;                            // +0x0534
    int mUnk538;                              // +0x0538, only cleared
    int mLobbyLocked;                         // +0x053C
    int mGameMode;                            // +0x0540, GameMode
    int mPlayedMode;                          // +0x0544
    int mPrevMode;                            // +0x0548
    int mMatchGroup;                          // +0x054C, "MatchGroup"
    int mPlayerLevel;                         // +0x0550
    int mUnk554;                              // +0x0554, only cleared
    int mStartWait;                           // +0x0558
    MatchRule mRule;                          // +0x055C
    s64 mStartTime;                           // +0x05B8, OSGetTime at the start of the match
    int mUnk5C0;                              // +0x05C0, always 1, only in a debug text
    int mRespawnTime;                         // +0x05C4, "Respawn time"
    float GetCharaSpeedInterpK() const { return mCharaSpeedInterpK; }  // the name is descriptive
    float mCharaSpeedInterpK;                 // +0x05C8, "CharaSpeedInterpK"
    int mFrame;                               // +0x05CC
    int mLobbyUpdateTimer;                    // +0x05D0, "Lobby update timer"
    int mVisualUpdateTimer;                   // +0x05D4, "Visual update timer"
    int mStatusUpdateTimer;                   // +0x05D8, "Status update timer"
    int mSyncUpdateTimer;                     // +0x05DC, "Sync update timer"
    GameTask* mGameTask;                      // +0x05E0
    std::vector<PlayerInfo> mPlayers;         // +0x05E4
    std::vector<ListEntry> mEntries;          // +0x05F0
    PlayerInfo* mSetupPlayer;                 // +0x05FC
    int mUnk600;                              // +0x0600, never read
    int mMustSetLevels;                       // +0x0604
    int mLastStartPoint;                      // +0x0608
    int mUnk60C;                              // +0x060C, only cleared
    SettingTable mSettingTable;               // +0x0610
    ItemTable mItemTable;                     // +0x069C
    PlayMessageTable mMessages;               // +0x2A50
    atn::LH_Binary mSettingFile;              // +0x2B50
    atn::LH_Binary mWaveTableFile;            // +0x2B58
    atn::LH_Binary mItemTableFile;            // +0x2B60
    atn::LH_Binary mVoiceTableFile;           // +0x2B68
    atn::SoundHandle mMessageVoice;           // +0x2B70
    atn::SoundHandle mCommentVoice;           // +0x2B74
    atn::SoundHandle mCheerSound;             // +0x2B78, one of the sounds of 0x807910A8
    atn::FadeColor* mFadeColor;               // +0x2B7C
    MatchResult mResult;                      // +0x2B80
    atn::EfpFile mMs001eEfp;                  // +0x96B4, "ef_ms001e.efp", only loaded
    atn::EffFile mMw003fEff;                  // +0x96C0, "ef_mw003f_01.eff", only loaded
    int mUnk96CC[8];                          // +0x96CC, never read
    int mUnk96EC[8];                          // +0x96EC, never read
    int mUnk970C[8];                          // +0x970C, never read
    int mUnk972C[8];                          // +0x972C, never read
    int mRankingCategory;                     // +0x974C
    int mErrorTextNo;                         // +0x9750
    int mErrorMessage;                        // +0x9754, number for MP::Text, -1 for none
    int mErrorNextState;                      // +0x9758
    int mLobbyTimeout;                        // +0x975C
    int mRetryWithoutFriends;                 // +0x9760
    int mRaidHelpPending;                     // +0x9764
    int mIsLastMinuteBgm;                     // +0x9768
    int mConnectionLost;                      // +0x976C, ID_CHECK_MESSAGE_01 follows
    atn::Task* mBackgroundMap;                                         // +0x9770
    atn::Camera mCamera;                      // +0x9774
    atn::EfpFile mMenuEfp;                    // +0x9968
    atn::Task* mUnk9974;                                               // +0x9974, deleted with the menus; never created
    unsigned char mStatusTextSent;            // +0x9978, the status text was sent after the connection was made
    unsigned char mLobbyHostId;               // +0x9979, the host that was seen last in the lobby;
                                              // ID_ERROR_MESSAGE_10000 if it changes
    unsigned char mHostId;                    // +0x997A
    int mMustMakeResult;                      // +0x997C
    int mResultPrepared;                      // +0x9980
    unsigned char mSlotIds[8];                // +0x9984, like PlayerInfo::mId
    unsigned char mSlotCharas[8];                                // +0x998C
    unsigned char mSlotTeams[8];              // +0x9994
    unsigned char mIsGameStarting;            // +0x999C, the messages of the lobby are not read any more
    unsigned char mLobbyDataSent;             // +0x999D
    int mCountdown;                           // +0x99A0
    std::list<int> mUnk99A4;                  // +0x99A4, never read
    unsigned char mFlushRequest;              // +0x99B0, an answer was sent
    unsigned char mFlushId;                   // +0x99B1, to this player
    int mFlushReliable;                       // +0x99B4
    int mTimeout;                             // +0x99B8, frames until the host counts as lost
    unsigned char mIsOwnDamage;               // +0x99BC, the damage counts on this console
    atn::net::Manager::Callbacks mCallbacks;  // +0x99C0
    unsigned char mReturnToLobby;             // +0x99E8
    int mJoinWait;                            // +0x99EC
    unsigned char mButtonUsed;                // +0x99F0
    unsigned char mStickUsed;                 // +0x99F1
    unsigned char mStickMoved;                // +0x99F2
    unsigned char mCheatDetected;             // +0x99F3
    int mLoadSequences[8];                    // +0x99F4, by id: number of the message, -2 or -3 when done
    int mSyncFlags[8];                        // +0x9A14, by id
    int mReadyFlags[8];                       // +0x9A34
    int mLobbySequences[8];                   // +0x9A54, like mLoadSequences
    unsigned char mStepDone[3];               // +0x9A74, steps before the match that are done
    unsigned char mClockSynced;               // +0x9A77
    s64 mClockRequestTime;                    // +0x9A78, OSGetTime when the MESSAGE_REQUEST_TIME was sent
    unsigned char mClockSequence;             // +0x9A80, number of that message
};

// Collects the start positions of the scene for the mode and the team. The game has the function (0x804FC7E4) between
// the weak functions of the file and those of std::vector, where only the members of class templates are, in the
// reverse order of the templates: this one is declared behind <vector> and before MP::Chara. The names are descriptive.
template <typename Points>
class StartPointCollector {
public:
    static int Collect(Manager2* manager, Points& points, int team);
};

}  // namespace MP

// Both are defined in unk/unk_805010C4.cpp.
// 0x805010C4, name descriptive: kills the character of a slot without the event hooks
void KillSlotChara(MP::CharaSlot* slot);
void ReviveSlotChara(MP::CharaSlot* slot);  // 0x805011D0, name descriptive: brings the character back

inline MP::Manager2* MP::Manager2::Instance() { return instance_; }

inline MP::Manager2* MP::Manager2::SetTask(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) Manager2(parent);
    }
    return instance_;
}

namespace MP {

// Is a battle between players or teams running? Inlined in BattleTask::FindLockOnPoint, CharaStatus.cpp, CharaTask.cpp
// and chr/ControlCharge.cpp; the name and the place are descriptive. Through IsVersusMode the code differs.
inline bool IsVersusBattle() {
    return Manager2::instance_ != 0 &&
           (Manager2::instance_->GetMode() == GAME_MODE_PLAYER || Manager2::instance_->GetMode() == GAME_MODE_TEAM);
}

}  // namespace MP

#endif  // MP_MANAGER2_H
