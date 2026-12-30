#pragma once
#ifndef GAMETASK_H
#define GAMETASK_H

#include "GameActionCamera.h"
#include "GameCamera.h"
#include "GameSaveData.h"
#include "GameSaveLoadCommon.h"
#include "GameScene.h"
#include "GameMessage.h"
#include "GlobalFlag.h"
#include "Inventory.h"
#include "atn/Camera.h"
#include "atn/CompositeIntensityTintMulti.h"
#include "atn/LH_Binary.h"
#include "atn/LH_Xsca.h"
#include "atn/LoadMotionSet.h"
#include "atn/Matrix4x4.h"
#include "atn/MindowsScopePtr.h"
#include "atn/RenderConfig.h"
#include "atn/SimpleArray.h"
#include "atn/SimpleVector.h"
#include "atn/SoundHandle.h"
#include "atn/Task.h"
#include "atn/Vector3.h"
#include "atn/static_deque.h"
#include "atn/static_string.h"
#include "boost/scoped_ptr.hpp"

struct StrategyAi;
class CharaTask;
class GameEventScript;
class GamePauseTask;
class GameSaveBackground;
class GameUI;
class GimmickCommon;
class MapTask;
class NewCampTask;
class PlayerTask;
class ReplayBuffer;
class SelectMember;
class TutorialPopup;
class TutorialTask;
class PlayersFrameBuffer;

namespace db {
struct ChapterTable;
struct SkillBase;
}

namespace atn {
class FadeCapture;
class FadeColor;
}  // namespace atn

// sizeof 0x13560 (0x80365CC8). The name is from LastWorld_tools.rso.
struct ReplayBulletCommand;
// Member names without a source in their comment are descriptive.
struct GameSaveWriteBuffer {
    GameSaveWriteBuffer() { memset(this, 0, sizeof(*this)); }

    // Inlined; the names are in LastWorld_tools.rso.
    GameSaveData* GetGameSaveData() { return (GameSaveData*)mData; }
    GameSaveDataHeader* GetGameSaveDataHeader() { return (GameSaveDataHeader*)mHeader; }

    // Both in the layout of the host; tns::save makes the file.
    ALIGN(8) unsigned char mHeader[0xB8];       // +0x00
    unsigned char mData[sizeof(GameSaveData)];  // +0xB8, 0x80366454 frees the buffer without the destructor of the data
};

// Vtable 0x8078A3D0, constructor 0x803658B8, sizeof 0x5778 (0x80365708), instance pointer 0x8087F430 (cleared by the
// destructor 0x80366454). The layout follows the constructor and the destructor; ranges that neither they nor the
// users touch have the name mUnk.
// Member names without a source in their comment are descriptive.
class GameTask : public atn::Task {
public:
    // Values of mBattleState. Names descriptive, from what each value does.
    enum {
        BATTLE_RUNNING = 0,
        BATTLE_END = 1,          // with the result
        BATTLE_END_QUIET = 2,    // without the result
        BATTLE_END_LEVEL_UP = 3  // with the result and the level up
    };
    // Values of mFadeState. Names descriptive, from what each value does.
    enum {
        FADE_NONE = 0,
        FADE_COLOR = 1,  // to a color, which stays
        FADE_IN = 2
    };

    // Second argument of SetTask, copied to mOption. Named in LastWorld_tools.rso; the member names are descriptive.
    struct Option {
        Option()
            : mMapType(0), mMapId(0), mMapSubId(0), mChapterNo(0), mPointId(-1), mIsLoaded(0), mNoStartEquipment(0),
              mSaveData(0), mCallBack(0) {}
        Option(int mapType, int mapId, int mapSubId, int chapterNo = 0, int pointId = -1, int loaded = 0,
               void (*callBack)(GameTask*) = 0)  // 0x80572F48
            : mMapType(mapType), mMapId(mapId), mMapSubId(mapSubId), mChapterNo(chapterNo), mPointId(pointId),
              mIsLoaded(loaded), mNoStartEquipment(0), mSaveData(0), mCallBack(callBack) {}

        int mMapType;                  // +0x00
        int mMapId;                    // +0x04
        int mMapSubId;                 // +0x08
        int mChapterNo;                // +0x0C
        int mPointId;                  // +0x10, start point in the scene
        int mIsLoaded;                 // +0x14, set to 1 when a save is loaded, never read
        int mNoStartEquipment;         // +0x18, Query does not give the characters weapons for the level of the chapter
        GameSaveData* mSaveData;            // +0x1C
        void (*mCallBack)(GameTask*);  // +0x20, called at the end of the constructor
    };

    // A game flag that the debug menu sets at the start, sizeof 0xC. The name is in LastWorld_tools.rso, assigned by
    // elimination: StageSelect has eight entries of its own type GameFlag, StageSelectData has eight of these.
    struct GameFlag {
        GameFlag() : mType(-1), mIndex(0), mValue(0) {}

        int mType;  // +0x00
        int mIndex;  // +0x04
        int mValue;  // +0x08
    };

    // Start values chosen in the debug menu of the title, sizeof 0x98 (0x80376AD4). Named in LastWorld_tools.rso;
    // the member names are descriptive.
    struct StageSelectData {
        StageSelectData() : mEnable(0), mLevelOffset(0), mEnemyLevelOffset(0), mIsDungeonFinished(0), mUnk34(0) {}

        int mEnable;      // +0x00, SetTask uses mOption instead of its argument (0x80365740)
        Option mOption;   // +0x04
        int mLevelOffset;  // +0x28
        int mEnemyLevelOffset;  // +0x2C
        int mIsDungeonFinished;  // +0x30
        int mUnk34;       // +0x34, only set by the constructor
        GameFlag mFlags[8];  // +0x38
    };

    // The next scene while it is loading, sizeof 0x50. Named in LastWorld_tools.rso; the member names are descriptive.
    struct NextSceneInfo {
        // Values of mStep. Names descriptive, from what GameTask::Execute does in each step.
        enum {
            STEP_NONE = 0, STEP_START = 1, STEP_FILE_LIST = 2, STEP_LEAVE_SCENE = 3, STEP_LOAD_COMMON = 4,
            STEP_WAIT_CHARAS = 5, STEP_LOAD_BATTLE = 6, STEP_WAIT_BATTLE = 7, STEP_CREATE_SCENE = 8, STEP_WAIT_SCENE = 9
        };
        NextSceneInfo() : mPointId(0), mScene(0), mStep(STEP_NONE), mSaveData(0), mPlayerStatusSave(0) {}
        int GetStep() const { return mStep; }          // inlined in GameTask::Execute, the name is descriptive
        bool HasStep() const { return mStep != STEP_NONE; }   // 0x803D7044, weak
        atn::LH_Binary mFile;            // +0x00, flist/%s.flist
        int mMapType;                    // +0x08
        int mMapId;                      // +0x0C
        int mMapSubId;                   // +0x10
        int mPointId;                    // +0x14
        int mPrevMapType;                // +0x18
        int mPrevMapId;                  // +0x1C
        int mPrevMapSubId;               // +0x20
        int mUnk24;                      // +0x24, never read
        GameScene* mScene;                 // +0x28, the new scene
        volatile int mStep;              // +0x2C, volatile shows in GameTask::Execute and Draw
        GameSaveData* mSaveData;             // +0x30
        PlayerStatusSaveData* mPlayerStatusSave;      // +0x34
        atn::SimpleVector<unsigned int> mSharedFiles;  // +0x38, CRCs of the names of the files that both scenes use
        // +0x44, counted textures of both scenes
        atn::SimpleVector<atn::CompositeIntensityTintMulti::Result*> mSharedTextures;
    };

    enum {
        GLOBAL_FLAG_LAST = 0xFFF,  // limit in GetGlobalFlag and SetGlobalFlag
        LOCAL_FLAG_LAST = 0xFF     // limit in GetLocalFlag and SetLocalFlag
    };

    // Values of mState, names descriptive from the functions that set them. 2 is never set.
    enum {
        STATE_PLAY = 0,
        STATE_CAMP_MENU = 1,       // OpenCampMenu
        STATE_SHOP = 3,            // OpenShop, also OpenLibrary
        STATE_SAVE_LOAD = 4,       // OpenSaveLoadMenu
        STATE_SELECT_MEMBER = 5,   // OpenSelectMember
        STATE_GAME_OVER = 6,       // StartGameOver
        STATE_REPLAY = 7,          // StartReplay
        STATE_EVENT = 8,           // StartEvent
        STATE_LEARN_RESULT = 9,    // 0x80371790, the members that have learned something
        STATE_MP_RESULT = 10,      // StartMpResultCamera
        STATE_MP_RESULT_LATE = 11, // the same after 150 frames
        STATE_WARP = 12,           // 0x8036FB4C, black picture while the player is put to a point
        STATE_TUTORIAL = 13,       // StartTutorial
        STATE_BATTLE_VIEW = 14     // 0x80373FC4
    };

    GameTask(atn::Task* parent, const Option& option);                  // 0x803658B8
    static atn::Task* SetTask(atn::Task* parent, const Option& option);  // 0x80365708, return type in the RTTI string

    // Inlined in ChaseManager::SetTarget. The name is descriptive.
    const gs::WarpPoint* FindPoint(int id) { return mScene->FindPoint(id); }

    void SetShake(int frame, float x, float y) { mCamera.SetShake(frame, x, y); }

    void SetCameraTarget(CharaTask* chara) { mCamera.SetTargetChara(chara); }

    // Flags saved with the game. Out-of-range indexes are reported by name (strings in the four functions).
    int GetChapterNo() const { return mChapterNo; }        // 0x8052C650, name descriptive
    int GetGlobalFlag(int index) const;                    // 0x80370174
    void SetGlobalFlag(int index, int value, int skipEffects);  // 0x80370320, skipEffects != 0 skips the side effects
    int GetLocalFlag(int index) const;                     // 0x80370A78
    void SetLocalFlag(int index, int value);               // 0x80370AE4

    // 0x80367A40, name descriptive: gives the members the levels of the chapter or of the save data
    void SetMemberLevels(int correctLevels);

    // Map of the current scene, null while there is no scene. 76 callers.
    MapTask* GetCurrentMap();  // 0x80373148

    // The names of the methods below are not proven.
    void StartScene(int pointId);         // 0x8036CA60, name descriptive: starts the scene that was loaded
    void UpdateCamera();                  // 0x8036CC90, name descriptive: per-frame update of the camera
    // 0x8036CFA4, name descriptive: updates the camera, then hides or shows the ceiling of the map
    void UpdateCeiling();
    void StartActionCamera(CharaTask* chara);  // inlined in GameTask::UpdateSpecialAttackCamera, descriptive name
    void StartKagenuiCamera(CharaTask* chara);  // inlined in GameTask::UpdateSpecialAttackCamera, descriptive name
    void UpdateSpecialAttackCamera();  // 0x8036D2D0, name descriptive: starts and ends the camera of a special attack
    // 0x8036DAF4, name descriptive
    int FindHideWall(GameScene::HideWall* wall, const CharaTask* chara, int onlyFront, int pointNo);
    int FindNextHideWall(GameScene::HideWall* wall, const CharaTask* chara, int from, int to,
                         const atn::Vector3* move);  // 0x8036DB24, name descriptive: move is not used
    int FindHideWay(atn::Vector3* position, int* pointNo, CharaTask* chara);  // 0x8036DB3C, name descriptive
    // 0x8036DBC0, name descriptive: an interaction, else a door in front of chara
    int UseFrontObject(const atn::Vector3& position, const atn::Vector3& direction, CharaTask* chara);
    PlayerTask* FindFrontFriend();        // 0x8036DDD4, name descriptive: friend in front of the player, or 0
    GimmickCommon* FindUsableGimmick() const;  // 0x8036E098, name descriptive: gimmick that the player can use, or 0
    bool CanOpenMenu();                   // 0x8036E170, name descriptive: can a menu be opened
    void OpenFieldMenu(int page, int pageParam);  // 0x8036E430; the name is from LastWorld_tools.rso, inferred
    void OpenCampMenu();                  // 0x8036E494, name descriptive
    void CloseFieldMenu();                // 0x8036E624; the name is from LastWorld_tools.rso, inferred
    void OpenShop(int shopType, int shopNo, int town);  // 0x8036E6D4, name descriptive
    void CloseShop();                     // 0x8036E89C, name descriptive: closes it
    void OpenSaveLoadMenu(int unused);    // opens the MenuSaveTask
    void CloseSaveMenu();                 // 0x8036E964, name descriptive: closes it
    // 0x8036E994, name descriptive: opens the SelectMember
    void OpenSelectMember(int placeId, int isGlobalFlag, int flagNo);
    void OpenLibrary();                   // 0x8036EA04, name descriptive: opens the LibraryTask
    void CloseLibrary();                  // 0x8036EA3C, name descriptive: closes it
    void PauseGame(int state);            // 0x8036EA6C, name descriptive: stops the game and changes mState
    void ResumeGame();                    // 0x8036EE0C, name descriptive: continues the game with the state before
    // Changes to another map: the one of the save data if there is any.
    void ChangeMap(int mapType, int mapId, int mapSubId, int pointId, int arg5, GameSaveData* saveData, int fadeLayer,
                   int unused);  // 0x8036F268, name descriptive
    void StartWarp(int pointId);          // 0x8036FB4C, name descriptive: stops the game with a fade to black
    void EndWarp();                       // 0x8036FC58, name descriptive: continues it
    bool IsLoadingNextScene();            // 0x8036FD4C, name descriptive: is the next scene still loading
    // 0x8036FE74, name descriptive: where the player starts
    void GetStartPosition(atn::Vector3& position, atn::Vector3& rotation);
    // 0x80370094, name descriptive: sets mChapterNo; its messages call the number "chapter"
    void SetChapterNo(int no);
    // 0x80370B78, name descriptive: fades to a color
    void StartFadeColor(int color, int duration, int start, float depth);
    void StartFadeIn(int duration, int start, float depth);  // 0x80370BD0, name descriptive: fades in again
    bool IsFadeFinished() const;          // 0x80370C2C, name descriptive
    // 0x80370C6C, name descriptive: asks for the game over, except in multiplayer maps
    void RequestGameOver();
    void StartGameOver();                 // 0x80370CD0, name descriptive: starts the GameOverTask
    // 0x80370F8C, name descriptive: continues after a game over
    void ContinueGame(int retry, GameSaveData* saveData, int noMapChange);
    void ReturnToTown();           // 0x80371164, name descriptive: to a town, for the command 街に戻る
    void ReturnToTitle();                 // 0x803712BC, name descriptive: back to the title
    void StartEvent();                    // 0x80371334; the name is from LastWorld_tools.rso, inferred
    void EndEvent();                      // 0x80371674; the name is from LastWorld_tools.rso, inferred
    void DelayFade();                     // 0x80373118, name descriptive: one more frame before the fades start
    // 0x803729B4, name descriptive: shows the players of the result after a network battle
    void StartMpResultCamera(CharaTask* chara);
    void EndLevelUpView();                // 0x803727DC, name descriptive: ends the display of the members
    void StartReplay();                   // 0x803731E8, name descriptive
    void EndReplay();                     // 0x803737C0, name descriptive
    void UpdateReplay();                  // 0x80373AE8, name descriptive: moves the replay on
    // 0x80373F78, name in LastWorld_tools.rso, likely this one: starts it if it is possible
    void ForceReplay();
    void OpenBattleView();  // 0x80373FC4, name descriptive
    void CloseBattleView();               // 0x803743AC, name descriptive: ends the view of the battlefield at once
    void StartBirdView(int pointId);  // 0x80374710, name descriptive: bird view of the player or of a point
    void SetBattleState(int state);       // 0x80374964, name descriptive: 0 = a battle starts, else it ends
    void EndBirdView(int notifySound);  // 0x803748E0, name descriptive
    void StopMotionBlur();                 // inlined in GameTask::Execute, descriptive name
    // 0x80371790, name descriptive: calculates and shows the skills that the members have learned
    void StartLevelUpView();
    // 0x80374D64, name descriptive: tutorials for the skills that the members have learned
    void AddSkillTutorials();
    void SetStrategyAi(int no, int type, float length);  // 0x80375194, name descriptive
    // 0x8037529C; the name and the arguments are from LastWorld_tools.rso.
    void StartFadeCapture(unsigned int colorStart, unsigned int colorEnd, int start, int hold, int duration);
    // 0x803752F4, name descriptive: is the dungeon finished; true for other maps
    bool IsFinishedDungeonByName(const char* name);
    // 0x803754F0, name descriptive: is the current map a dungeon that was entered again
    bool IsRevisitedDungeon();
    bool IsFinishedDungeon(int mapType, int mapNo, int subNo);  // inlined; the name is descriptive
    void UpdateTasks(int num);  // inlined in GameTask::Execute, the name is descriptive
    void UpdateDungeonFinished() {
        mUnk5698 = mIsDungeonFinished = IsFinishedDungeon(mOption.mMapType, mOption.mMapId, mOption.mMapSubId);
    }
    // 0x8037587C, name descriptive: is the dungeon finished and can be entered again
    bool CanRevisitDungeon(int mapType, int mapNo, int subNo);
    // 0x80375B78, name descriptive: level that is set for the enemies of the dungeon, 0 if none
    int GetDungeonLevel(bool addMapLevel);
    int GetAdditionalLevel();        // 0x80375D0C, name descriptive: level that the difficulty and the map add
    // 0x803761A4, name descriptive: always 1; asked for the slash out of cover. It stands among the functions that test the
    // flags 4, 5 and 6. The event scripts set the flags 5, 6, 8 and 9 for 「飛び出しぎり封印」 (the slash out of cover is
    // sealed), but no code tests 8 or 9: it probably tested one of them before the seal was switched off.
    int IsSlashEnabled() const;
    void StartMotionBlur(int delay, int time);  // 0x80376254, name descriptive
    void EndTutorial();              // 0x80376568, name descriptive
    void StartAutoSave();            // 0x80376730, name descriptive: starts the automatic save
    bool IsTownMap() const;          // 0x8036823C, name descriptive: a town, or the square at the north gate
    // 0x80373164, name descriptive: passes a hit to mActionCamera
    void SetActionCameraHit(CharaTask* chara, const atn::Vector3& position, int hit);
    void SetGlobalFlagOnce(int index);  // 0x803750E4, name descriptive: sets a global flag to 1 if it is 0
    bool IsBattle() const;           // mBattleState == 0; 28 callers
    void SetGamePausePlayer(PlayerTask* player);  // 0x80371320, name descriptive: passes the value to the GamePauseTask
    // 0x8036DAA8, name descriptive: sets mActionCameraRequest if nothing else is running
    bool RequestActionCamera(CharaTask* chara);
    void ClearEventTime();           // 0x8037177C, name descriptive: clears mEventTimeStarted and mEventTime
    bool IsOpenCampMenu() const;     // 0x803754C4, name descriptive: the camp menu exists and is not frozen
    // 0x80376150, name descriptive: GLOBAL_FLAG_MARK_EFFECT_OFF is 0 and the map is no town
    bool IsMarkEffectEnabled() const;
    // 0x80375254, name descriptive: looks up mStrategyAiNo and mStrategyAiType, then 0 and mStrategyAiType
    const StrategyAi* GetStrategyAi() const;
    void SetMarkEffectEnabled(int enable);  // 0x80376194, name descriptive: GLOBAL_FLAG_MARK_EFFECT_OFF = !enable
    bool IsChargeEnabled() const;             // 0x803761AC, name descriptive: GLOBAL_FLAG_WIND_OFF is 0
    bool IsGatheringEnabled() const;  // 0x803761BC, name descriptive: GLOBAL_FLAG_GATHERING_OFF is 0
    bool IsBattleVoiceEnabled() const;             // 0x803761CC, name descriptive: GLOBAL_FLAG_BATTLE_VOICE_OFF is 0
    // 0x803761DC, name descriptive: GLOBAL_FLAG_FAVORABILITY_LEVEL, made from ..._POINTS: a tenth, or -1 from -10 on
    int GetFavorabilityLevel() const;
    void SetTimerActive(int value);  // 0x803761E4, name descriptive: GLOBAL_FLAG_TIMER_ACTIVE
    int GetTimerTime() const;        // 0x803761EC, name descriptive: GLOBAL_FLAG_TIMER_TIME
    void SetTimerTime(int value);    // 0x803761F4, name descriptive: GLOBAL_FLAG_TIMER_TIME
    bool IsBattleBgmEnabled() const;             // 0x803761FC, name descriptive: GLOBAL_FLAG_BATTLE_BGM is not 0
    bool IsShootAreaEnabled() const;             // 0x80376210, name descriptive: GLOBAL_FLAG_SHOOT_AREA is not 0
    // 0x80376224, name descriptive: GLOBAL_FLAG_STRONG_WIND is not 0, SwingObject takes its second line
    bool IsStrongWind() const;
    bool IsEnableTension() const;              // 0x80376238, name in LastWorld_tools.rso: GLOBAL_FLAG_TENSION is not 0
    void SetEnableTension(bool enable);          // 0x8037624C, name in LastWorld_tools.rso: GLOBAL_FLAG_TENSION
    void StartTutorial(int no);      // 0x80376324, name descriptive: starts or queues a tutorial
    void ClearTutorialPopup();       // 0x803766E4, name descriptive: deletes the tutorial popup and empties its queue

    static StageSelectData stageSelectData_;  // 0x807C8458
    // Inline; large functions call the weak copies at 0x80121F00 and 0x8013C504. The names are descriptive.
    static GameTask* Order() { return instance_; }  // name in LastWorld_tools.rso, assigned by elimination
    // Inlined in GameSoundControl::Execute, the names are descriptive.
    atn::FadeColor* GetFadeColor() { return mFadeColor; }
    atn::FadeCapture* GetFadeCapture() { return mFadeCapture; }
    const Option& GetOption() const { return mOption; }  // inlined in 0x80228AF8, the name is descriptive
    int IsDungeonFinished() const { return mIsDungeonFinished; }  // inlined in 0x80422084, name is descriptive
    // Is an event running? Inlined in CharaTask.cpp and gmk/DropItem.cpp, whose code needs the int;
    // the name is descriptive.
    static int IsEvent() { return instance_ != 0 && instance_->GetState() == STATE_EVENT; }
    int GetState() const { return mState; }                                   // 0x803D6E24, weak
    const NextSceneInfo& GetNextSceneInfo() const { return mNextSceneInfo; }  // 0x803D7058, weak
    GameScene* GetCurrentScene() { return mScene; }  // 0x8013C504, name in LastWorld_tools.rso
    unsigned int GetPlayTime() const { return mPlayTime; }  // inlined in 0x803BB584, the name is descriptive
    void SetFadeCaptureLayer(int value) { mFadeCaptureLayer = value; }  // 0x805BB598, name descriptive
    GameCamera& GetCamera() { return mCamera; }  // 0x80122550


    // Inlined three times in SetGlobalFlag; the name is descriptive.
    void ShowLearnedSkill(PlayerTask* player, int no);

    // Inlined in Draw; the name is descriptive.
    void DrawBattleViewButton(GameUI* ui, int type);

    // The displays of the player. Inlined in Draw; the name is descriptive.
    void UpdatePlayerUI();
    void DrawPlayerUI();  // not in the game: those of the second player, see CoopPlayers::DrawSecond

    static GameTask* instance_;               // 0x8087F430

    virtual ~GameTask();         // 0x80366454
    virtual bool Query();        // 0x80366E54
    virtual void Execute();  // 0x80368280
    virtual void Draw();         // 0x8036B7F4

    Option mOption;                         // +0x0048
    GameCamera mCamera;                     // +0x006C
    GameActionCamera mActionCamera;         // +0x0D18
    // +0x10D0, act * 100000 + chapter * 1000 and a step in it, so 405000 is the chapter 5 of the act 4; may only grow
    // (0x80366190). "Chapter" in the debug text and 「チャプター」 in the tables; the name is descriptive.
    int mChapterNo;
    const db::ChapterTable* mChapterTable;  // +0x10D4, entry found by area and map (db::GetChapterTable)
    GameScene* mScene;                        // +0x10D8, current scene
    int mQueryStep;                         // +0x10DC
    GamePauseTask* mGamePauseTask;          // +0x10E0, null in multiplayer maps
    int mGlobalFlag[GLOBAL_FLAG_LAST + 1];      // +0x10E4
    int mLocalFlag[LOCAL_FLAG_LAST + 1];       // +0x50E4
    int mState;                             // +0x54E4, STATE_ value
    int mLastState;                         // +0x54E8, 15
    int mStateFrame;                        // +0x54EC
    int mFadeState;                         // +0x54F0, FADE_
    GameMessageList mSystemMessages;        // +0x54F4
    NextSceneInfo mNextSceneInfo;           // +0x550C
    int mUnk555C;                           // +0x555C, only set by the constructor
    int mUnk5560;                           // +0x5560, only set by the constructor
    int mUnk5564;                           // +0x5564, only set by the constructor
    int mUnk5568;                           // +0x5568, only set by the constructor
    atn::static_string<32, char> mUnk556C;  // +0x556C, never used
    boost::scoped_ptr<PlayersFrameBuffer> mPlayersFrameBuffer;  // +0x558C
    ReplayBuffer* mReplayBuffer;            // +0x5590, owned
    int mReplayReady;                       // +0x5594
    int mReplayFrame;                       // +0x5598
    int mRewindFrame;                       // +0x559C
    int mRewindWait;                        // +0x55A0
    int mReplayReadyTime;                   // +0x55A4
    atn::SoundHandle mRewindSe;             // +0x55A8
    int mReplayEnded;                       // +0x55AC, counter (0x80373EE0)
    int mUnk55B0;                           // +0x55B0, only cleared
    const db::SkillBase* mReplaySkill;      // +0x55B4, skill whose sound is played (0x80373E30)
    int mBattleViewButtonTime;              // +0x55B8
    int mUnk55BC;                           // +0x55BC, counted down in each frame; nothing starts it
    float mSavedFrameStep;                  // +0x55C0, not set by the constructor
    atn::RenderConfig::ColorMatrix mSavedColorMatrix;  // +0x55C4, saved value of atn::RenderConfig (0x803731E8)
    int mReplayHitFrame;                      // +0x5614, not set by the constructor
    int mHateArrowMode;                       // +0x5618, 2; written to BattleTask::mDrawHateArrow (0x803748E0)
    int mBirdViewHateArrowMode;               // +0x561C, 2; written to BattleTask::mDrawHateArrow (0x80374710)
    atn::FadeColor* mFadeColor;               // +0x5620, created by atn::FadeColor::SetTask
    atn::FadeCapture* mFadeCapture;           // +0x5624, created by atn::FadeCapture::SetTask
    PlayerStatusSaveData* mPlayerStatusSave;  // +0x5628, owned
    boost::scoped_ptr<GameSaveWriteBuffer> mSaveBuffer;  // +0x562C
    int mIsUnsaved;                         // +0x5630, 0 after a save was loaded or written, else 1
    GameSaveBackground* mGameSaveBackground;  // +0x5634
    int mBattleState;                       // +0x5638, 1
    int mFadeCaptureLayer;                   // +0x563C, -1
    int mStrategyAiType;                    // +0x5640, StrategyAi::mType of the current strategy
    int mStrategyAiNo;                      // +0x5644, StrategyAi::mNo of the current strategy
    int mUnk5648;                           // +0x5648, only set by the constructor
    int mPlayerUnlockTime;                  // +0x564C, frames until the player can be controlled again
    int mEventFrame;                        // +0x5650
    int mEventSkipTime;                     // +0x5654
    float mEventDelay;                      // +0x5658
    int mEventSkipRequest;                  // +0x565C
    int mIsChased;                          // +0x5660, set when a guard finds a player (ChaseManager::FoundPlayer)
    int mUpdateCamera;                      // +0x5664, 1
    int mIsTownReturn;                     // +0x5668, set by ReturnToTown: Kanan is placed at the point 9020
    int mGameOverRequest;                   // +0x566C
    int mUnk5670;                           // +0x5670, value of the global flag 12 after a change of the map, always 0
    int mChargeEnabled;                     // +0x5674, 1
    unsigned char mUnk5678[4];              // +0x5678, never used
    NewCampTask* mCampTask;                 // +0x567C, created by NewCampTask::SetTask
    int mPrevState;                         // +0x5680
    int mOpenMenuRequest;                   // +0x5684
    int mMenuPage;                          // +0x5688, -1
    int mMenuPageParam;                     // +0x568C, -1
    atn::MotionSetRefHolder mPreload;       // +0x5690, preload/game_start_dg.pk (load 0x8047043C)
    int mIsDungeonFinished;                 // +0x5694
    int mUnk5698;                           // +0x5698, never read
    int mMotionBlurDelay;                   // +0x569C
    int mUnk56A0;                           // +0x56A0, only set by the constructor
    int mMotionBlurTime;                    // +0x56A4
    atn::RenderConfig::MBlur mSavedMotionBlur;  // +0x56A8, copy of the member of atn::RenderConfig (0x80376254)
    float mSavedBlurFrameStep;              // +0x56CC, copy of mFrameSpeed of atn::RenderConfig
    int mSpecialAttackCameraWait;           // +0x56D0
    CharaTask* mActionCameraChara;          // +0x56D4 (GameTask::SetActionCameraHit)
    CharaTask* mActionCameraRequest;  // +0x56D8, set by RequestActionCamera
    atn::LH_Xsca mBattleCameraFile;         // +0x56DC, /camera/battle/cm000_lv000_00.xsca
    int mWarpFrame;                         // +0x56E4
    int mWarpPointId;                       // +0x56E8, -1
    TutorialTask* mTutorialTask;            // +0x56EC, created by TutorialTask::SetTask
    TutorialPopup* mTutorialPopup;          // +0x56F0, created by TutorialPopup::SetTask
    atn::static_deque<int, 8> mTutorialTaskQueue;  // +0x56F4
    atn::static_deque<int, 8> mTutorialPopupQueue;  // +0x571C, numbers that wait for mTutorialPopup
    unsigned int mPlayTime;                 // +0x5744, time played in frames; also times the sounds of MarketTask
    int mSaveWait;                          // +0x5748, 5 after a save was loaded
    int mRetryCount;                        // +0x574C
    SelectMember* mSelectMember;            // +0x5750, created by SelectMember::SetTask
    int mSelectFlagType;                    // +0x5754
    int mSelectFlagIndex;                   // +0x5758
    atn::FadeColor* mTrialFade;             // +0x575C, fade at the end of the trial time (0x8036A248)
    int mControlLockTime;                   // +0x5760, counter (0x80373138)
    int mPreloadCount;                      // +0x5764
    int mEventTimeStarted;                  // +0x5768
    unsigned char mUnk576C[4];              // +0x576C, never used
    s64 mEventTime;                         // +0x5770, time of the last frame of an event in milliseconds
};

// The names are descriptive.
extern int gHasSaveData;  // a slot can be loaded: one with data was found or written
extern int gHasCheckPoint;  // slot 0, the check point, can be loaded
extern int gIsCheckPointBroken;  // 1 after loading slot 0 has failed, 0 after a save

#endif  // GAMETASK_H
