#include "GameTask.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


#include "CoopPlayers.h"
#include "AIManager.h"
#include "ApplySkill.h"
#include "ArenaTask.h"
#include "Arms.h"
#include "AttackInfo.h"
#include "BattleResult.h"
#include "BattleTask.h"
#include "ChaseManager.h"
#include "ColliAttrManager.h"
#include "Config.h"
#include "CrossbowMenuTask.h"
#include "EnemyManager.h"
#include "EnvSeManager.h"
#include "ErrorManager.h"
#include "BattleEffSe.h"
#include "Event/Manager.h"
#include "Event/Sequence.h"
#include "FriendManager.h"
#include "GameBgm.h"
#include "GameEventScript.h"
#include "GameLoadTask.h"
#include "GameOverTask.h"
#include "GameMessageWindow.h"
#include "GamePauseTask.h"
#include "GameSaveBackground.h"
#include "GameSaveBanner.h"
#include "GameSoundControl.h"
#include "GameTextMessageWindow.h"
#include "GameTimer.h"
#include "GameUI.h"
#include "GameUIInline.h"
#include "GameVoice.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "HomeButtonMenu.h"
#include "Inventory.h"
#include "LibraryTask.h"
#include "LogMessageTask.h"
#include "MP/Manager2.h"
#include "MapManager.h"
#include "MapTask.h"
#include "MarketTask.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "MenuSaveTask.h"
#include "MiniMapTask.h"
#include "NewCampTask.h"
#include "NpcManager.h"
#include "PlayerManager.h"
#include "ReplayBuffer.h"
#include "PopupTask.h"
#include "SelectMember.h"
#include "Sequence.h"
#include "SetConfig.h"
#include "ShopBuySell.h"
#include "ShopColor.h"
#include "ShopIdentify.h"
#include "ShopUpGrade.h"
#include "SkillEffectManager.h"
#include "SongManager.h"
#include "TacView.h"
#include "TownTask.h"
#include "TutorialPopup.h"
#include "TutorialTask.h"
#include "atn/CalenderTime.h"
#include "SystemProfiler.h"
#include "atn/AudioDevice.h"
#include "atn/EffectManager.h"
#include "atn/ErrorMessage.h"
#include "atn/File.h"
#include "atn/FadeCapture.h"
#include "atn/FadeColor.h"
#include "atn/DrawHelper.h"
#include "atn/Font.h"
#include "atn/IRenderLayer.h"
#include "atn/Keyboard.h"
#include "atn/Loader.h"
#include "atn/MatrixUtil.h"
#include "atn/NandManager.h"
#include "atn/Pad.h"
#include "atn/PostFxManager.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"
#include "atn/MemoryManager.h"
#include "atn/SE.h"
#include "atn/Scene.h"
#include "atn/SoundManager.h"
#include "atn/StringUtil.h"
#include "atn/WiiPad.h"
#include "atn/ColliBase.h"
#include "atn/CompositedTexture.h"
#include "atn/EffSystem.h"
#include "chr/ControlBase.h"
#include "chr/ControlWall.h"
#include "db/TutorialInfo.h"
#include "db/CharaParam.h"
#include "db/EventTable.h"
#include "db/Growth.h"
#include "db/Item.h"
#include "db/LevelEquip.h"
#include "db/MapLink.h"
#include "db/MotionCommandCommon.h"
#include "db/MapTable.h"
#include "db/MotionTable.h"
#include "db/Skill.h"
#include "db/StrategyAiTable.h"
#include "gmk/ScriptParam.h"
#include "gmk/ItemSlot.h"
#include "std/algorithm_more.h"
#include "std/vector.h"

#include <revolution/os/OSTime.h>
#include <revolution/vi/vi.h>

// Results of the last save, see GameSaveLoadCommon.
int gHasSaveData = 1;  // a slot can be loaded: one with data was found or written
int gHasCheckPoint = 1;  // slot 0, the check point, can be loaded

GameTask::StageSelectData GameTask::stageSelectData_;
GameTask* GameTask::instance_;
int gIsCheckPointBroken;  // 1 after loading slot 0 has failed, 0 after a save

// Sounds of the debug menu.
static const char* const s_soundNames[] = {
    "SE_UI001_002", "SE_UI001_007", "SE_UI001_016", "SE_UICOM_003", "SE_UICOM_001", "SE_UI001_012", "SE_UI001_013",
};

// Flag that tells how far a dungeon is finished. The type name is descriptive.
struct DungeonFlag {
    int mNo;     // +0x00, number from GetDungeonNo
    int mFlag;   // +0x04, global flag
    int mValue;  // +0x08, the dungeon is finished from this value on
};

// Global flag with the level of the enemies of a dungeon. The type name is descriptive.
struct DungeonLevelFlag {
    int mNo;    // +0x00, number from GetDungeonNo
    int mFlag;  // +0x04, global flag
};

// The functions below are inlined everywhere; their names are descriptive.

// Number of a dungeon: "dg04_00" is 400. Dungeon 9 has different numbers for its parts.
static int GetDungeonNo(const char* name) {
    int no = -1;
    if (strncmp(name, "dg", 2) == 0) {
        int mapNo = atoi(name + 2);
        no = mapNo * 100;
        if (mapNo == db::DUNGEON_ARENA && strlen(name) >= 8) {
            no += atoi(name + 6);
        }
    }
    return no;
}

inline const DungeonFlag* FindDungeonFlag(const char* name) {
    static const DungeonFlag s_flags[] = {
        {902, 15, 100},  {912, 15, 100},  {1000, 16, 100}, {7100, 16, 100}, {1700, 17, 100}, {1800, 18, 100},
        {1100, 19, 100}, {700, 20, 100},  {300, 21, 100},  {2300, 22, 100}, {905, 23, 100},  {915, 23, 100},
        {906, 24, 100},  {916, 24, 100},  {4200, 25, 100}, {100, 26, 100},  {-1, -1, -1},
    };
    int no = GetDungeonNo(name);
    for (int i = 0; s_flags[i].mNo > 0; i++) {
        if (no == s_flags[i].mNo) {
            return &s_flags[i];
        }
    }
    return 0;
}

// Dungeons that can be entered again.
inline bool IsOpenDungeon(const char* name) {
    static const int s_dungeons[] = {
        400,  800, 902,  912,  1000, 7100, 4800, 600, 1700, 1800, 1900, 1100, 700,  300, 2000,
        2200, 2300, 905, 915,  3200, 6300, 2500, 2600, 906, 916,  4200, 6700, 100,  -1,
    };
    int no = GetDungeonNo(name);
    for (int i = 0; s_dungeons[i] > 0; i++) {
        if (no == s_dungeons[i]) {
            return true;
        }
    }
    return false;
}

// Dungeons that cannot be entered again when they are finished.
inline bool IsClosedDungeon(const char* name) {
    static const int s_dungeons[] = {800, 4800, 600, 300, 3200, -1};
    int no = GetDungeonNo(name);
    for (int i = 0; s_dungeons[i] > 0; i++) {
        if (no == s_dungeons[i]) {
            return true;
        }
    }
    return false;
}

inline int FindDungeonLevelFlag(const char* name) {
    static const DungeonLevelFlag s_flags[] = {
        {902, 203}, {912, 203}, {905, 204}, {915, 204}, {906, 205}, {916, 205}, {-1, -1},
    };
    int no = GetDungeonNo(name);
    for (int i = 0; s_flags[i].mNo > 0; i++) {
        if (no == s_flags[i].mNo) {
            return s_flags[i].mFlag;
        }
    }
    return -1;
}

// 0x8036555C, name descriptive. Areas without the user interface of the battles:
// the towns and some parts of the dungeons.
static bool HasNoBattleUI(int mapType, int mapId, int mapSubId) {
    if (mapType == MapTask::MAP_TYPE_TOWN) {
        return true;
    }
    if (mapType == MapTask::MAP_TYPE_DUNGEON) {
        switch (mapId) {
        case db::DUNGEON_GURG_SHIP_2:
            return mapSubId != 3;
        case db::DUNGEON_TRISTA_SHIP:
            return mapSubId == 1 || mapSubId == 2;
        case db::DUNGEON_ARIEL_TAVERN_DAY:
        case db::DUNGEON_ARIEL_TAVERN_NIGHT:
            if (mapSubId == 1) {
                return true;
            }
            return false;
        case db::DUNGEON_CASTLE_2:
        case db::DUNGEON_CASTLE_MOVING:
        case db::DUNGEON_CASTLE_VICTORY:
        case db::DUNGEON_CASTLE_BEFORE_WEDDING:
        case db::DUNGEON_CASTLE_POST_WAR:
        case db::DUNGEON_CASTLE_TO_WATCHTOWER:
            return mapSubId != 5 && mapSubId != 3;
        case db::DUNGEON_NORTH_GATE_SQUARE:
            if (mapSubId == 1) {
                return true;
            }
            return false;
        case db::DUNGEON_CASTLE_12_TEMP:
            if (mapSubId == 1) {
                return true;
            }
            return false;
        case db::DUNGEON_STAR_TOWER_1:
        case db::DUNGEON_STAR_TOWER_2:
        case db::DUNGEON_STAR_TOWER_3:
        case db::DUNGEON_STAR_TOWER_ENDING:
            if (mapSubId == 1) {
                return true;
            }
            return false;
        }
    }
    return false;
}

// 0x8036562C, name descriptive. Areas where the NpcManager loads its characters.
static bool UsesNpcManager(int mapType, int mapId, int mapSubId, int chapterNo) {
    if (mapType == MapTask::MAP_TYPE_TOWN) {
        return true;
    }
    if (mapType == MapTask::MAP_TYPE_DUNGEON) {
        switch (mapId) {
        case db::DUNGEON_ARIEL_TAVERN_DAY:
        case db::DUNGEON_ARIEL_TAVERN_NIGHT:
            if (mapSubId == 1) {
                return true;
            }
            return false;
        case db::DUNGEON_NORTH_GATE_SQUARE:
            if (mapSubId == 1) {
                return true;
            }
            return false;
        case db::DUNGEON_STAR_TOWER_1:
            if (mapSubId == 1) {
                return true;
            }
            return false;
        case db::DUNGEON_CASTLE_2:
        case db::DUNGEON_CASTLE_MOVING:
        case db::DUNGEON_CASTLE_VICTORY:
        case db::DUNGEON_CASTLE_BEFORE_WEDDING:
        case db::DUNGEON_CASTLE_POST_WAR:
        case db::DUNGEON_CASTLE_TO_WATCHTOWER:
            return mapSubId == 2 || mapSubId == 4 || mapSubId == 11;
        default:
            if (chapterNo >= 104000 && mapId == db::DUNGEON_TOWN_ROAD) {
                if (mapSubId == 1) {
                return true;
            }
            return false;
            }
            if (mapId == db::DUNGEON_BANDIT_STOREHOUSE_SLUICE) {
                if (mapSubId == 1) {
                return true;
            }
            return false;
            }
            break;
        }
    }
    return false;
}

// Inlined in the constructor; the name is descriptive. The same test as GameTask::IsTownMap.
static bool IsTown(int mapType, int mapId, int mapSubId) {
    if (mapType == MapTask::MAP_TYPE_TOWN) {
        return true;
    }
    if (mapType == MapTask::MAP_TYPE_DUNGEON && mapId == db::DUNGEON_NORTH_GATE_SQUARE) {
        return mapSubId == 1;
    }
    return false;
}

// 0x80365708
atn::Task* GameTask::SetTask(atn::Task* parent, const Option& option) {
    if (parent != 0 && instance_ == 0) {
        if (stageSelectData_.mEnable != 0) {
            instance_ = new (MEMORY_TAG_1, "", "", 0) GameTask(parent, stageSelectData_.mOption);
        } else if (GameLoadTask::GetSaveData() != 0) {
            const GameSceneSaveData::MapInfo& mapInfo = GameLoadTask::GetSaveData()->mMap.mMapInfo;
            Option saveOption(mapInfo.mType, mapInfo.mId, mapInfo.mSubId);
            saveOption.mSaveData = GameLoadTask::GetSaveData();
            instance_ = new (MEMORY_TAG_1, "", "", 0) GameTask(parent, saveOption);
            if (GameLoadTask::saveData_ != 0) {
                delete GameLoadTask::saveData_;
                GameLoadTask::saveData_ = 0;
            }
        } else {
            instance_ = new (MEMORY_TAG_1, "", "", 0) GameTask(parent, option);
        }
    }
    return instance_;
}

// 0x803658B8
GameTask::GameTask(atn::Task* parent, const Option& option)
    : atn::Task(parent), mOption(option), mChapterNo(0), mChapterTable(0), mScene(0), mQueryStep(0), mGamePauseTask(0),
      mState(STATE_PLAY), mLastState(15), mStateFrame(0), mFadeState(FADE_NONE), mUnk555C(0), mUnk5560(0), mUnk5564(0),
      mUnk5568(0), mPlayersFrameBuffer(new (MEMORY_TAG_1, "", "", 0) PlayersFrameBuffer), mReplayBuffer(0),
      mReplayReady(0), mReplayFrame(0), mUnk55B0(0), mReplaySkill(0), mBattleViewButtonTime(0), mUnk55BC(0),
      mHateArrowMode(2), mBirdViewHateArrowMode(2), mFadeColor(0), mFadeCapture(0),
      mPlayerStatusSave(new (MEMORY_TAG_1, "", "", 0) PlayerStatusSaveData), mBattleState(BATTLE_END),
      mFadeCaptureLayer(-1), mStrategyAiType(0), mStrategyAiNo(0), mUnk5648(0), mPlayerUnlockTime(0), mEventFrame(0),
      mEventSkipTime(0), mEventDelay(0.0f), mEventSkipRequest(0), mIsChased(0), mUpdateCamera(1), mIsTownReturn(0),
      mGameOverRequest(0), mUnk5670(0), mChargeEnabled(1), mCampTask(0), mPrevState(STATE_PLAY), mOpenMenuRequest(0),
      mMenuPage(-1), mMenuPageParam(-1), mIsDungeonFinished(0), mUnk5698(0), mMotionBlurDelay(0), mUnk56A0(0),
      mMotionBlurTime(0), mSpecialAttackCameraWait(0), mActionCameraChara(0), mActionCameraRequest(0), mWarpFrame(0),
      mWarpPointId(-1), mTutorialTask(0), mTutorialPopup(0), mPlayTime(0), mSaveWait(0), mRetryCount(0),
      mSelectMember(0), mSelectFlagType(0), mSelectFlagIndex(0), mTrialFade(0), mControlLockTime(0), mPreloadCount(0) {
    if (ErrorManager::instance_ != 0) {
        ErrorManager::instance_->SetLoading(1);
    }
    mPreload.Load("preload/game_start_dg.pk", 0, 0);
    if (ErrorManager::instance_ != 0) {
        ErrorManager::instance_->SetLoading(0);
    }
    if (atn::ColliList::instance_ != 0) {
        atn::ColliList::instance_->SetOffline(MP::Manager2::instance_ == 0);
    }
    mSaveBuffer.reset(new (MEMORY_TAG_1, "", "", 0) GameSaveWriteBuffer);
    if (mOption.mSaveData != 0) {
        memcpy(mSaveBuffer->mData, mOption.mSaveData, sizeof(GameSaveData));
        mOption.mSaveData = mSaveBuffer->GetGameSaveData();
        mOption.mChapterNo = mOption.mSaveData->mMap.mChapterNo;
        mOption.mMapType = mOption.mSaveData->mMap.mMapInfo.mType;
        mOption.mMapId = mOption.mSaveData->mMap.mMapInfo.mId;
        mOption.mMapSubId = mOption.mSaveData->mMap.mMapInfo.mSubId;
        mOption.mIsLoaded = 1;
        mIsUnsaved = 0;
        mSaveWait = 5;
    } else {
        mIsUnsaved = 1;
    }
    mGameSaveBackground = GameSaveBackground::SetTask(this);
    if (MP::Manager2::instance_ == 0) {
        if (mOption.mMapType == MapTask::MAP_TYPE_DUNGEON && mOption.mMapId == db::DUNGEON_ARENA) {
            mChapterTable = db::GetChapterTableInSubId(mOption.mMapType, mOption.mMapId, mOption.mMapSubId);
        } else {
            mChapterTable = db::GetChapterTable(mOption.mMapType, mOption.mMapId);
        }
    }
    if (MP::Manager2::instance_ == 0) {
        SetConfig::instance_->SetDefault();
    }
    ReleaseUpgradeItemAll();
    atn::EffectManager::SetTask(parent, 0x240, 0x480, 8, 0x180);
    atn::EffectManager::instance_->CreateTrails(option.mMapType == MapTask::MAP_TYPE_TOWN ? 0x80 : 0x120);
    atn::EffectManager::instance_->mInGame = 1;
    if (option.mMapType != MapTask::MAP_TYPE_MP_COOP && option.mMapType != MapTask::MAP_TYPE_MP_PVP) {
        mGamePauseTask = GamePauseTask::SetTask(parent, this, GetCamera());
    }
    MapManager::SetTask(this);
    PlayerManager::SetTask(this);
    EnemyManager::SetTask(this);
    NpcManager::SetTask(this);
    FriendManager::SetTask(this);
    BattleTask::SetTask(this);
    AIManager::SetTask(this);
    ChaseManager::SetTask(this);
    Event::Manager::Create(this);
    GameUI::SetTask(this);
    BattleResult::SetTask(this);
    CrossbowMenuTask::SetTask(this);
    GimmickManager::SetTask(this);
    ColliAttrManager::SetTask(this);
    Inventory::Initialize();
    EnvSeManager::SetTask(this);
    GameBgm::SetTask(this);
    GameVoice::SetTask(this);
    GameTimer::SetTask(this);
    GameSoundControl::SetTask(this);
    TacView::SetTask(this);
    MarketTask::SetTask(this);
    db::MotionCommandCommon::SetTask(this);
    atn::SoundManager::instance_->Start();
    atn::SoundManager::instance_->mNextScope = atn::SoundManager::SCOPE_GAME;
    memset(mGlobalFlag, 0, sizeof(mGlobalFlag));
    memset(mLocalFlag, 0, sizeof(mLocalFlag));
    mSystemMessages.LoadRequest("/game_message/system_xx.u16");
    MenuCommonTask::CreateInstance(this);
    if (MP::Manager2::instance_ == 0) {
        mCampTask = NewCampTask::SetTask(this);
    }
    if (atn::AudioDevice::Order() != 0) {
        if (IsTownLikeMap(option.mMapType, option.mMapId, option.mMapSubId)) {
            atn::AudioDevice::Order()->SetSoundHeap(GameSoundControl::GetSoundHeapSizeTown());
        } else {
            atn::AudioDevice::Order()->SetSoundHeap(GameSoundControl::GetSoundHeapSizeDungeon());
        }
    }
    if (!HasNoBattleUI(option.mMapType, option.mMapId, option.mMapSubId)) {
        BattleTask::instance_->LoadBattleResource();
        PopupTask::GetInstance()->LoadLayouts();
    }
    atn::PostFxManager::instance_->GetMotionBlur()->CreateFrames(IsTown(option.mMapType, option.mMapId,
                                                                        option.mMapSubId) ? 4 : 2);
    CreateBattleEffSe(option.mMapType, option.mMapId);
    if (atn::AudioDevice::Order() != 0 && MP::Manager2::instance_ == 0) {
        const char* names[] = {"GROUP_SYSTEM", "GROUP_PC001"};
        atn::AudioDevice::Order()->LoadBankStatic(names, 2);
    }
    GameUI::instance_->LoadCommonLayouts();
    if (!HasNoBattleUI(option.mMapType, option.mMapId, option.mMapSubId)) {
        GameUI::instance_->LoadBattleLayouts();
    }
    mFadeColor = atn::FadeColor::SetTask(this, 10, 0xFF000000, 0);
    mFadeCapture = atn::FadeCapture::SetTask(this, 30, 0xFFFFFFFF, 0xFF000000, 0);
    mActionCamera.mGameCamera = &mCamera;
    // Whose half of a split screen has them (CoopPlayers)
    GameUI::instance_->SetViews(TASK_FLAG_VIEW_FIRST);
    CrossbowMenuTask::instance_->SetViews(TASK_FLAG_VIEW_FIRST);
    BattleResult::instance_->SetViews(TASK_FLAG_VIEWS);
    MenuCommonTask::instance_->SetViews(TASK_FLAG_VIEWS);
    mFadeColor->SetViews(TASK_FLAG_VIEWS);
    mFadeCapture->SetViews(TASK_FLAG_VIEWS);
    mFadeColor->mTime = 0;
    mFadeColor->mStart = 0;
    mFadeColor->mDuration = 1;
    mFadeColor->SetHold(999999999);
    mFadeColor->mColorStart = 0xFF000000;
    mFadeColor->mColorEnd = 0xFF000000;
    mFadeColor->mDepth = 0.0f;
    mFadeColor->mActive = 1;
    SetChapterNo(mOption.mChapterNo);
    mGlobalFlag[0] = 1;
    mGlobalFlag[GLOBAL_FLAG_TENSION] = 1;
    Config::instance_->mCurrentLevel = Config::LEVEL_NORMAL;
    SetConfig::instance_->mEventUI.mShowTutorial = 1;
    if (Config::instance_->mIsDemo != 0) {
        mGlobalFlag[GLOBAL_FLAG_DEMO] = 1;
    }
    mGlobalFlag[30] = 1;
    if (mOption.mCallBack != 0) {
        mOption.mCallBack(this);
    }
    PlayerManager::instance_->SetTaskPause(1);
    EnemyManager::instance_->SetTaskPause(1);
    NpcManager::instance_->SetTaskPause(1);
    FriendManager::instance_->SetTaskPause(1);
    MenuCommonTask::instance_->SetTaskPause(1);
    if (mCampTask != 0) {
        mCampTask->SetTaskPause(1);
    }
    CrossbowMenuTask::instance_->SetTaskPause(1);
    mBattleCameraFile.LoadRequest("/camera/battle/cm000_lv000_00.xsca");
    HomeButtonMenu::instance_->mIsEnabled = 0;
    if (MP::Manager2::instance_ == 0) {
        ErrorManager::instance_->mCheckPad = 1;
        if (atn::WiiPad::instance_ != 0) {
            atn::WiiPad::instance_->mRequireFreestyle[0] = 1;
        }
    }
    ClearEventTime();
}

// 0x80366454
GameTask::~GameTask() {
    CoopPlayers::Leave();
    instance_ = 0;
    if (mGamePauseTask != 0) {
        mGamePauseTask->DeleteTask();
    }
    if (atn::EffectManager::instance_ != 0) {
        atn::EffectManager::instance_->mInGame = 0;
        atn::EffectManager::instance_->mCallback = 0;
    }
    if (atn::ColliList::instance_ != 0) {
        atn::ColliList::instance_->SetOffline(1);
    }
    if (mReplayBuffer != 0) {
        delete mReplayBuffer;
    }
    if (mPlayerStatusSave != 0) {
        delete mPlayerStatusSave;
    }
    unsigned int* files = (unsigned int*)mNextSceneInfo.mFile.GetBuffer();
    unsigned int num = mNextSceneInfo.mFile.GetSize() / 4;
    if (files != 0) {
        atn::Loader::sInstance->ReleaseRefs(files, num);
        mNextSceneInfo.mFile.Release();
    }
    DeleteBattleEffSe();
    Inventory::Destroy();
    if (atn::AudioDevice::Order() != 0 && MP::Manager2::instance_ == 0) {
        atn::AudioDevice::Order()->ReleaseBankStatic();
    }
    if (atn::AudioDevice::Order() != 0) {
        atn::AudioDevice::Order()->ReleaseBankAll();
        atn::AudioDevice::Order()->ReleaseOneFile();
    }
    atn::SoundManager::instance_->End();
    atn::SoundManager::instance_->mNextScope = atn::SoundManager::SCOPE_NONE;
    atn::SoundManager::instance_->mOutputMode = nw4r::snd::OUTPUT_MODE_STEREO;
    if (atn::EffectManager::instance_ != 0) {
        atn::EffectManager::instance_->DeleteTask();
    }
    if (stageSelectData_.mEnable != 0) {
        stageSelectData_.mEnable = 0;
    }
    GameLoadTask::saveData_ = 0;
    atn::RenderManager::instance_->GetMainScene()->SetCloudMap(0);
    atn::RenderManager::instance_->GetMainScene()->SetCloudTexture(0);
    atn::RenderManager::Order()->mUseCameraPosition = 0;

    atn::RenderConfig::Order()->ResetEffects();
    atn::RenderConfig::Order()->ResetShadow();
    atn::RenderConfig::DamageEffect param = atn::RenderConfig::instance_->GetDamage();
    param.mEnabled = 0;
    atn::RenderConfig::instance_->SetDamage(param);
    atn::RenderConfig::instance_->SetMotionBlurEnabled(0);
    atn::RenderConfig::instance_->SetFrameStep(1.0f);

    if (MP::Manager2::instance_ == 0 && HomeButtonMenu::instance_ != 0) {
        HomeButtonMenu::instance_->mIsEnabled = 1;
    }
    if (atn::Pad::instance_ != 0) {
        atn::Pad::instance_->SetAutoSleepTime(5);
    }
    VIEnableDimming(1);
    VISetTimeToDimming(0);
    if (MP::Manager2::instance_ == 0) {
        SetConfig::instance_->SetDefault();
        ErrorManager::instance_->mCheckPad = 0;
        if (atn::WiiPad::instance_ != 0) {
            atn::WiiPad::instance_->mRequireFreestyle[0] = 0;
        }
    }
    atn::PostFxManager::instance_->GetMotionBlur()->CreateFrames(2);
}

// Inlined in GameTask::Query; the name is descriptive. Parameters of a member of the party, 0 if there is none.
static const CharaParam* GetPlayerParam(int playerType) {
    const db::CharaIdTable* table = db::GetCharaIdTableFromCharaId(db::GetCharaIdFromPlayerType(playerType));
    if (table != 0) {
        return db::GetCharaParam(table->mParamName);
    }
    return 0;
}

// 0x80366E54
bool GameTask::Query() {
    static int isStarted = 0;  // 0x8087F438, the time of the start is stored
    if (isStarted == 0) {
        isStarted = 1;
        gSystemProfiler->StartLoad();
    }
    atn::Loader::sInstance->SetNowLoading(1);
    if (mQueryStep == 0) {
        if (IsChildTaskAllQueried() && !Inventory::instance_->IsLoading() && GameSaveBanner::instance_ == 0) {
            mQueryStep++;
            if (mOption.mSaveData != 0) {
                mOption.mSaveData->LoadCommon();
            } else if (mOption.mNoStartEquipment == 0) {
                int level = 4;
                if (mChapterTable != 0) {
                    level = mChapterTable->mLevel;
                }
                if (stageSelectData_.mEnable != 0) {
                    level += stageSelectData_.mLevelOffset;
                }
                for (int i = 0; i < 7; i++) {
                    const CharaParam* param = GetPlayerParam(i);
                    if (param != 0) {
                        int kind = 0;
                        int jobType = param->mJobType;
                        if (jobType == CharaParam::JOB_TYPE_ATTACK_MAGIC ||
                            jobType == CharaParam::JOB_TYPE_HEAL_MAGIC) {
                            kind = 1;
                        }
                        int weaponId = db::GetLevelWeaponIdByLevel(level + param->mLv - 4, kind);
                        Inventory::instance_->EquipWeaponByPlayerType(0, weaponId, 0, i);
                        if (jobType == CharaParam::JOB_TYPE_DOUBLE_SWORD) {
                            Inventory::instance_->EquipWeaponByPlayerType(1, weaponId, 0, i);
                        }
                        if (jobType == CharaParam::JOB_TYPE_ARCHER) {
                            Inventory::instance_->EquipWeaponByPlayerType(
                                1, db::GetLevelCrossbowIdByLevel(level + param->mLv - 4, kind), 0, i);
                        }
                        int armorId = db::GetLevelArmorIdByLevel(level + param->mLv - 4, kind, mOption.mMapId + i);
                        for (int j = 0; j < 4; j++) {
                            Inventory::instance_->EquipProtectorByPlayerType(j, armorId, -1, i);
                        }
                    }
                }
            }
            if (stageSelectData_.mEnable != 0) {
                mUnk5698 = mIsDungeonFinished = stageSelectData_.mIsDungeonFinished;
                for (int i = 0; i < 8; i++) {
                    const GameFlag& flag = stageSelectData_.mFlags[i];
                    if (flag.mType != -1) {
                        if (flag.mType == GameEventScript::FLAG_GLOBAL) {
                            SetGlobalFlag(flag.mIndex, flag.mValue, 1);
                        } else {
                            SetLocalFlag(flag.mIndex, flag.mValue);
                        }
                    }
                }
            } else if (mIsDungeonFinished != 0) {
                mUnk5698 = mIsDungeonFinished;
            } else {
                UpdateDungeonFinished();
            }
            SelectMapMotions(mOption.mMapType, mOption.mMapId, mOption.mMapSubId);
            PlayerManager::instance_->CreatePlayer(mOption.mMapType);
            if (UsesNpcManager(mOption.mMapType, mOption.mMapId, mOption.mMapSubId, mChapterNo)) {
                NpcManager::instance_->CreateNpcs();
            }
            atn::Font::instance_->LoadNormalFiles(mOption.mMapType == MapTask::MAP_TYPE_TOWN);
            if (EnvSeManager::instance_ != 0) {
                EnvSeManager::instance_->LoadLoadingSe(mOption.mMapType, mOption.mMapId, mOption.mMapSubId,
                            mOption.mPointId, mOption.mSaveData);
            }
        }
    } else if (mQueryStep == 1) {
        if (EnvSeManager::instance_ == 0 || !EnvSeManager::instance_->StartLoadingSe()) {
            mQueryStep++;
        }
    } else if (mQueryStep == 2) {
        if (PlayerManager::instance_->GetCharaTop()->IsQueriedTask() && !NpcManager::instance_->IsNpcsLoading()) {
            mPreload.Release();
            mQueryStep++;
            mScene = GameScene::SetTask(this, mOption.mMapType, mOption.mMapId, mOption.mMapSubId);
            if (mOption.mSaveData != 0) {
                mScene->mSaveData = mOption.mSaveData;
            }
            mScene->SetTaskPause(1);
        }
    } else {
        bool ready = true;
        if (mBattleCameraFile.IsLoading()) {
            ready = false;
        }
        if (mSystemMessages.IsLoading()) {
            ready = false;
        }
        if (!IsChildTaskAllQueried()) {
            ready = false;
        }
        if (!PlayerManager::instance_->IsChildTaskAllQueried()) {
            ready = false;
        }
        if (!EnemyManager::instance_->IsChildTaskAllQueried()) {
            ready = false;
        }
        if (!NpcManager::instance_->IsChildTaskAllQueried()) {
            ready = false;
        }
        if (GameUI::instance_->IsLoadingLayouts()) {
            ready = false;
        }
        if (atn::Font::instance_->IsLoading()) {
            ready = false;
        }
        if (ready) {
            PlayerManager::instance_->SetTaskPause(0);
            EnemyManager::instance_->SetTaskPause(0);
            NpcManager::instance_->SetTaskPause(0);
            FriendManager::instance_->SetTaskPause(0);
            MenuCommonTask::instance_->SetTaskPause(0);
            MenuCommonTask::instance_->FreezeTask();
            if (mCampTask != 0) {
                mCampTask->SetTaskPause(0);
                mCampTask->FreezeTask();
            }
            CrossbowMenuTask::instance_->SetTaskPause(0);
            if (mOption.mSaveData != 0) {
                mOption.mSaveData->LoadMap();
            }
            StartScene(mOption.mPointId);
            if (mOption.mSaveData != 0) {
                mOption.mSaveData->LoadCharas();
                mCamera.StartRollBack(1, 1, -1.0f);
            }
            SetMemberLevels(1);
            if (Config::instance_->GetEnableMindows() != 0 &&
                PlayerManager::instance_->FindByCharaId(db::CHARA_ID_ELZA) != 0) {
                PlayerManager::instance_->SetMindows(1);
            }
            if (mOption.mSaveData == 0 && 100000 <= mChapterNo && mChapterNo < 403000) {
                SetGlobalFlag(GLOBAL_FLAG_GUARD_COUNTER_OFF, 1, 0);
            }
            GameUI::instance_->StopCommonLayouts();
            GameUI::instance_->StopBattleLayouts();
            mFadeColor->mTime = 0;
            mFadeColor->mStart = 3;
            mFadeColor->mDuration = 10;
            mFadeColor->SetHold(0);
            mFadeColor->mColorStart = 0xFF000000;
            mFadeColor->mColorEnd = 0;
            mFadeColor->mDepth = 0.0f;
            mFadeColor->mActive = 1;
            mFadeState = FADE_IN;
            mControlLockTime = 4;
            gSystemProfiler->EndLoad();
            isStarted = 0;
            if (stageSelectData_.mEnable != 0) {
                stageSelectData_.mEnable = 0;
            }
            if (MP::Manager2::instance_ == 0) {
                HomeButtonMenu::instance_->mIsEnabled = 1;
            }
            if (IsFinishedDungeon(mOption.mMapType, mOption.mMapId, mOption.mMapSubId)) {
                CharaTask* player = PlayerManager::instance_->GetCharaTop();
                if (player != 0) {
                    const db::MapIDTable* table =
                        db::GetMapIdTableFromId(mOption.mMapType, mOption.mMapId, mOption.mMapSubId);
                    int level = player->GetStatus()->mBaseParam.mLv;
                    const db::ChapterTable* chapter = db::GetChapterTable(mOption.mMapType, mOption.mMapId);
                    if (chapter != 0 && table != 0) {
                        mGlobalFlag[GLOBAL_FLAG_REVISIT_LEVEL] =
                            table->mRevisitLevelAdd + (int)(level * table->mRevisitLevelRate) - chapter->mLevel;
                    }
                }
                for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
                    if ((enemy->mPointFlags & 0x40) != 0x40) {
                        enemy->GetStatus()->CalcNakedParam();
                        enemy->GetStatus()->CalcBaseParam();
                    }
                }
            }
            GameLoadTask::saveDataVersion_ = 15;
            return true;
        }
    }
    return false;
}

// 0x80367A40
void GameTask::SetMemberLevels(int correctLevels) {
    bool changed = false;
    if (correctLevels != 0) {
        if (Config::instance_->GetPlayerConfig().mLevelCorrection != 0 && mOption.mSaveData == 0 &&
            mChapterTable != 0) {
            for (int i = 0; i < 7; i++) {
                db::GetCharaParam(db::GetCharaIdTableFromCharaId(db::GetCharaIdFromPlayerType(i))->mParamName);
                Inventory::instance_->GetPlayerStatusInfo(i).mGrowth.mLv = mChapterTable->mLevel - 4;
            }
            if (stageSelectData_.mEnable != 0) {
                for (int i = 0; i < 7; i++) {
                    db::GetCharaParam(db::GetCharaIdTableFromCharaId(db::GetCharaIdFromPlayerType(i))->mParamName);
                    Inventory::instance_->GetPlayerStatusInfo(i).mGrowth.mLv += stageSelectData_.mLevelOffset;
                }
                for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
                    if (db::GetGrowthCurve(enemy->GetParam()->mGrowthCurveId) != 0) {
                        enemy->GetStatus()->mGrowth.mLv += stageSelectData_.mEnemyLevelOffset;
                        enemy->GetStatus()->CalcNakedParam();
                        enemy->GetStatus()->CalcBaseParam();
                        enemy->GetStatus()->ResetHpMp();
                    }
                }
            }
            changed = true;
        }
    } else if (mNextSceneInfo.mPlayerStatusSave != 0) {
        mNextSceneInfo.mPlayerStatusSave->LoadSceneMembers();
        if (mChapterTable != 0) {
            changed = true;
        }
    }
    if (changed) {
        if (correctLevels != 0) {
            for (int i = 0; i < 7; i++) {
                const CharaParam* param =
                    db::GetCharaParam(db::GetCharaIdTableFromCharaId(db::GetCharaIdFromPlayerType(i))->mParamName);
                CharaGrowth& growth = Inventory::instance_->GetPlayerStatusInfo(i).mGrowth;
                int level = (int)growth.mLv + param->mLv;
                db::GrowthCurve* curve = db::GetGrowthCurve(100);
                if (curve != 0) {
                    growth.mMaxHP = curve->mMaxHP.Calculate(level) / 2.0f;
                    growth.mAtk = curve->mAtk.Calculate(level) / 2.0f;
                    growth.mMAtk = curve->mMAtk.Calculate(level) / 2.0f;
                    growth.mDef = curve->mDef.Calculate(level) / 2.0f;
                    growth.mMDef = curve->mMDef.Calculate(level) / 2.0f;
                }
            }
        }
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            int type = db::GetPlayerTypeFromCharaId(player->GetCharaId());
            if (0 <= type && type < 7) {
                player->GetStatus()->mGrowth = Inventory::instance_->GetPlayerStatusInfo(type).mGrowth;
                player->GetStatus()->CalcNakedParam();
                player->GetStatus()->CalcBaseParam();
                player->GetStatus()->ResetHpMp();
                Inventory::instance_->mStatus[type] = player->mStatus;
                Inventory::instance_->GetPlayerStatusInfo(type).SetOwner(0);
                Inventory::instance_->GetPlayerStatusInfo(type).mBuffSPs.clear();
            }
        }
    }
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        int type = db::GetPlayerTypeFromCharaId(player->GetCharaId());
        if ((type < 0 || 7 <= type) && type != db::PLAYER_TYPE_AL && type != db::PLAYER_TYPE_KANAN_TORN_DRESS &&
            type != db::PLAYER_TYPE_KANAN_BALL_DRESS) {
            if (mChapterTable != 0 && player->GetParam()->mGrowthCurveId >= 0) {
                if (mGlobalFlag[GLOBAL_FLAG_SECOND_PLAYTHROUGH] > 0) {
                    const Config::DifficultyInfo& difficulty =
                        Config::instance_->mDifficulty[Config::instance_->mCurrentLevel];
                    int level = (int)(mChapterTable->mAddLevel * difficulty.mLevelMul + 0.2f);
                    level += difficulty.mLevelAdd;
                    player->GetStatus()->mGrowth.mLv += (level + 4 < 60 ? 60 : level + 4) - 4;
                } else {
                    player->GetStatus()->mGrowth.mLv += mChapterTable->mLevel - 4;
                }
            }
            player->GetStatus()->CalcNakedParam();
            player->GetStatus()->CalcBaseParam();
            player->GetStatus()->ResetHpMp();
        }
    }
}

// 0x8036823C
bool GameTask::IsTownMap() const {
    if (mOption.mMapType == MapTask::MAP_TYPE_TOWN) {
        return true;
    }
    if (mOption.mMapType == MapTask::MAP_TYPE_DUNGEON && mOption.mMapId == db::DUNGEON_NORTH_GATE_SQUARE &&
        mOption.mMapSubId == 1) {
        return true;
    }
    return false;
}

// The functions below are inlined in Execute; their names are descriptive.

// Can the characters of the next map be loaded before the scene ends.
static bool CanPreload(int oldMapType, int mapType, int mapId, int mapSubId) {
    if (mapId == db::DUNGEON_NORTH_GATE_SQUARE && mapSubId == 1) {
        return true;
    }
    if (mapId == db::DUNGEON_MANSION && mapSubId == 1) {
        return true;
    }
    if (mapType != oldMapType) {
        return false;
    }
    if (mapId == db::DUNGEON_ARIEL_TAVERN_DAY || mapId == db::DUNGEON_ARIEL_TAVERN_NIGHT) {
        return false;
    }
    return true;
}

// Inlined in GameTask::Execute; the name is descriptive.
static bool IsFadeOver(const atn::FadeCommon* fade) {
    return fade->mTime >= fade->mDuration;
}

static bool IsFadeEnd(const atn::FadeCommon* fade) {
    return fade->mTime >= fade->mStart + fade->mDuration;
}

inline void GameTask::StopMotionBlur() {
    atn::RenderConfig::MBlur param = atn::RenderConfig::instance_->GetMotionBlur();
    param.mEnabled = 0;
    atn::RenderConfig::instance_->SetMotionBlur(param);
}

// Advances the game without drawing it; the tasks see bit 4 of mFlags in this time.
inline void GameTask::UpdateTasks(int num) {
    mFlags |= TASK_FLAG_ROOT;
    int pause = mFlags & TASK_FLAG_PAUSE;
    SetTaskPause(0);
    while (num > 0) {
        LoopExecute();
        atn::EffectManager::instance_->UpdateEfpInfo(0, 0, -1);
        atn::EffectManager::instance_->UpdateEff();
        num--;
    }
    mFlags &= ~TASK_FLAG_ROOT;
    SetTaskPause(pause);
}

// 0x80368280
void GameTask::Execute() {
    mPlayTime++;
    mPlayTime = mPlayTime < 107999970 ? mPlayTime : 107999970;  // 999:59:59
    if (mSaveWait != 0) {
        mSaveWait--;
    }
    mGlobalFlag[GLOBAL_FLAG_PLAY_MINUTES] = mPlayTime / 30 / 60;

    if (mNextSceneInfo.GetStep() != NextSceneInfo::STEP_NONE) {
        switch (mNextSceneInfo.GetStep()) {
        case NextSceneInfo::STEP_START: {
            if (mFadeCapture->mActive == 0) {
                mFadeCapture->mActive = 1;
            }
            gSystemProfiler->StartLoad();
            char name[0x100];
            MapTask::GetMapNameFromId(name, mNextSceneInfo.mMapType, mNextSceneInfo.mMapId, mNextSceneInfo.mMapSubId);
            char path[0x100];
            sprintf(path, "flist/%s.flist", name);
            if (CanPreload(mNextSceneInfo.mPrevMapType, mNextSceneInfo.mMapType, mNextSceneInfo.mMapId,
                           mNextSceneInfo.mMapSubId) &&
                mNextSceneInfo.mSaveData == 0 && mPreloadCount < 20 && Config::instance_->mFileListCache != 0 &&
                atn::FileExist(path)) {
                mPreloadCount++;
                mNextSceneInfo.mFile.LoadRequest(path);
                mNextSceneInfo.mStep = NextSceneInfo::STEP_FILE_LIST;
                const db::MapIDTable* table = db::GetMapIdTableFromId(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId,
                                                                  mNextSceneInfo.mMapSubId);
                if (table != 0 && table->mCharaIds != 0) {
                    int charaId;
                    for (int i = 0; (charaId = table->mCharaIds[i]) >= 0; i++) {
                        if (charaId >= db::CHARA_ID_PARTY_FIRST && charaId <= db::CHARA_ID_PARTY_LAST) {
                            charaId = db::GetCharaIdFromPlayerType(Inventory::instance_->GetPlayerOrder(charaId % 100));
                        }
                        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0;
                             player = player->GetNext()) {
                            if (charaId == player->GetCharaId()) {
                                player->AddUsedFiles(mNextSceneInfo.mSharedFiles, mNextSceneInfo.mSharedTextures);
                            }
                        }
                        for (NpcTask* npc = NpcManager::instance_->GetCharaTop(); npc != 0; npc = npc->GetNext()) {
                            if (charaId == npc->GetCharaId()) {
                                npc->AddUsedFiles(mNextSceneInfo.mSharedFiles, mNextSceneInfo.mSharedTextures);
                            }
                        }
                        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0;
                             enemy = enemy->GetNext()) {
                            if (charaId == enemy->GetCharaId()) {
                                enemy->AddUsedFiles(mNextSceneInfo.mSharedFiles, mNextSceneInfo.mSharedTextures);
                            }
                        }
                    }
                    std::sort(mNextSceneInfo.mSharedFiles.begin(), mNextSceneInfo.mSharedFiles.end());
                    mNextSceneInfo.mSharedFiles.erase(
                        std::unique(mNextSceneInfo.mSharedFiles.begin(), mNextSceneInfo.mSharedFiles.end()),
                        mNextSceneInfo.mSharedFiles.end());
                    std::sort(mNextSceneInfo.mSharedTextures.begin(), mNextSceneInfo.mSharedTextures.end());
                    mNextSceneInfo.mSharedTextures.erase(
                        std::unique(mNextSceneInfo.mSharedTextures.begin(), mNextSceneInfo.mSharedTextures.end()),
                        mNextSceneInfo.mSharedTextures.end());
                    if (!mNextSceneInfo.mSharedFiles.empty()) {
                        atn::Loader::sInstance->AddRefs(&mNextSceneInfo.mSharedFiles[0],
                                                        mNextSceneInfo.mSharedFiles.size());
                    }
                    for (unsigned int i = 0; i < mNextSceneInfo.mSharedTextures.size(); i++) {
                        mNextSceneInfo.mSharedTextures[i]->AddReference();
                    }
                }
            } else {
                mPreloadCount = 0;
                mNextSceneInfo.mStep = NextSceneInfo::STEP_LEAVE_SCENE;
            }
            if (GameBgm::instance_ != 0 && mScene->GetMap() != 0) {
                GameBgm::instance_->StopTownBgm(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId,
                                                mNextSceneInfo.mMapSubId);
            }
            if (EnvSeManager::instance_ != 0) {
                EnvSeManager::instance_->FadeOutAll();
            }
            break;
        }
        case NextSceneInfo::STEP_FILE_LIST:
            if (!mNextSceneInfo.mFile.IsLoading()) {
                {
                    unsigned int* files = (unsigned int*)mNextSceneInfo.mFile.GetBuffer();
                    unsigned int num = mNextSceneInfo.mFile.GetSize() / 4;
                    if (files != 0) {
                        atn::Loader::sInstance->AddRefs(files, num);
                    }
                }
                mNextSceneInfo.mStep = NextSceneInfo::STEP_LEAVE_SCENE;
            }
            break;
        case NextSceneInfo::STEP_LEAVE_SCENE: {
            if (GameBgm::instance_ != 0 && GameBgm::instance_->IsChanging() && !GameBgm::instance_->IsPaused()) {
                break;
            }
            if (mState == STATE_BATTLE_VIEW) {
                TacView::instance_->Close();
                instance_->CloseBattleView();
                mCamera.mBirdViewCheckCollision = 0;
                mCamera.SetMode(GameCamera::MODE_DEFAULT);
            }
            BattleTask::instance_->SetTaskPause(1);
            AIManager::instance_->FreezeTask();
            AIManager::instance_->ResetTargets();
            MapManager::instance_->FreezeTask();
            PlayerManager::instance_->SetLeader(PlayerManager::instance_->GetFirstPlayer(), 0);
            PlayerManager::instance_->GetCharaTop()->ResetState();
            SelectMapMotions(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId, mNextSceneInfo.mMapSubId);
            if (mNextSceneInfo.mMapType != mNextSceneInfo.mPrevMapType) {
                atn::Font::instance_->LoadNormalFiles(mNextSceneInfo.mMapType == MapTask::MAP_TYPE_TOWN);
            }
            atn::EffectManager::instance_->StopAll(1);
            atn::EffectManager::instance_->SetTaskPause(1);
            PlayerManager::instance_->SetTaskPause(1);
            EnemyManager::instance_->SetTaskPause(1);
            NpcManager::instance_->SetTaskPause(1);
            SkillEffectManager::instance_->FinishAll(1);
            SkillEffectManager::instance_->FreezeTask();
            BattleTask::instance_->ClearBattle();
            BattleResult::instance_->ClearTreasures();
            PopupTask::instance_->ClearTexts();
            LogMessageTask::instance_->mMessages.clear();
            if (mNextSceneInfo.mSaveData != 0) {
                PlayerManager::instance_->DeleteAll();
                NpcManager::instance_->DeleteNpcs();
            } else {
                PlayerManager::instance_->DeleteMembers();
                if (!UsesNpcManager(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId, mNextSceneInfo.mMapSubId,
                                    mChapterNo)) {
                    NpcManager::instance_->DeleteNpcs();
                }
            }
            EnemyManager::instance_->DeleteAll();
            NpcManager::instance_->DeleteOtherNpcs();
            mScene->EndStoppedEvent();
            if (Event::Manager::s_Instance != 0) {
                Event::Manager::s_Instance->DeleteSequences();
                Event::Manager::s_Instance->RestoreBackup(0, 0);
                Event::Manager::s_Instance->Clear();
            }
            BattleResult::instance_->Hide();
            mCamera.StopEffects();
            if (ChaseManager::sInstance != 0) {
                ChaseManager::sInstance->SetDirectionDraw(0);
                ChaseManager::sInstance->End();
            }
            mIsChased = 0;
            mScene->DeleteTask();
            mScene = 0;
            mReplayReady = 0;
            mReplayReadyTime = 0;
            if (mReplayBuffer != 0) {
                delete mReplayBuffer;
                mReplayBuffer = 0;
                atn::EffectManager::instance_->mCallback = 0;
            }
            mSpecialAttackCameraWait = 0;
            mActionCameraChara = 0;
            mActionCameraRequest = 0;
            if (HasNoBattleUI(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId, mNextSceneInfo.mMapSubId)) {
                BattleTask::instance_->ReleaseBattleResource();
                PopupTask::instance_->DeleteLayouts();
                GameUI::instance_->ReleaseBattleLayouts();
                CoopPlayers::ReleaseBattleLayouts();
            }
            GameUI::instance_->ClearAll();
            GameUI::instance_->SetTaskPause(1);
            if (CrossbowMenuTask::instance_ != 0) {
                CrossbowMenuTask::instance_->ResetCursor();
            }
            atn::RenderConfig::Order()->SetFrameStep(1.0f);
            atn::RenderConfig::Order()->SetMotionBlurEnabled(0);
            if (mNextSceneInfo.mMapType == MapTask::MAP_TYPE_DUNGEON && mNextSceneInfo.mMapId == db::DUNGEON_ARENA) {
                mChapterTable = db::GetChapterTableInSubId(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId,
                                                           mNextSceneInfo.mMapSubId);
            } else {
                mChapterTable = db::GetChapterTable(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId);
            }
            mNextSceneInfo.mStep = NextSceneInfo::STEP_LOAD_COMMON;
            if (mState == STATE_GAME_OVER) {
                mState = STATE_PLAY;
            }
            break;
        }
        case NextSceneInfo::STEP_LOAD_COMMON: {
            if (atn::AudioDevice::Order() != 0) {
                int oldHeap =
                    IsTownLikeMap(mNextSceneInfo.mPrevMapType, mNextSceneInfo.mPrevMapId, mNextSceneInfo.mPrevMapSubId);
                int newHeap = IsTownLikeMap(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId, mNextSceneInfo.mMapSubId);
                if (oldHeap != newHeap) {
                    if (newHeap != 0) {
                        atn::AudioDevice::Order()->SetSoundHeap(GameSoundControl::GetSoundHeapSizeTown());
                    } else {
                        atn::AudioDevice::Order()->SetSoundHeap(GameSoundControl::GetSoundHeapSizeDungeon());
                    }
                }
            }
            if (mNextSceneInfo.mSaveData != 0) {
                mNextSceneInfo.mSaveData->LoadCommon();
            }
            atn::EffectManager::instance_->CreateTrails(mNextSceneInfo.mMapType == MapTask::MAP_TYPE_TOWN
                                                        ? 0x80 : 0x120);
            if (UsesNpcManager(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId, mNextSceneInfo.mMapSubId, mChapterNo) &&
                (mNextSceneInfo.mSaveData != 0 ||
                 !UsesNpcManager(mNextSceneInfo.mPrevMapType, mNextSceneInfo.mPrevMapId, mNextSceneInfo.mPrevMapSubId,
                                 mChapterNo))) {
                mPreload.Load("preload/change_dg_cache.pk", 0, 0, 1);
            } else if (mNextSceneInfo.mMapType != MapTask::MAP_TYPE_TOWN &&
                       mNextSceneInfo.mPrevMapType == MapTask::MAP_TYPE_TOWN) {
                mPreload.Load("preload/change_dg.pk", 0, 0, 1);
            } else if (!HasNoBattleUI(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId, mNextSceneInfo.mMapSubId) &&
                       HasNoBattleUI(mNextSceneInfo.mPrevMapType, mNextSceneInfo.mPrevMapId,
                                     mNextSceneInfo.mPrevMapSubId)) {
                mPreload.Load("preload/change_dg.pk", 0, 0, 1);
            }
            PlayerTask* player = PlayerManager::instance_->GetCharaTop();
            if (player != 0) {
                int mapType = mNextSceneInfo.mMapType;
                if (mNextSceneInfo.mMapId == db::DUNGEON_NORTH_GATE_SQUARE && mNextSceneInfo.mMapSubId == 1) {
                    mapType = MapTask::MAP_TYPE_TOWN;
                }
                player->LoadSceneMotions(mapType, mNextSceneInfo.mPrevMapType);
            } else {
                PlayerManager::instance_->CreatePlayer(mNextSceneInfo.mMapType);
            }
            if (UsesNpcManager(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId, mNextSceneInfo.mMapSubId, mChapterNo)) {
                NpcManager::instance_->CreateNpcs();
            }
            if (EnvSeManager::instance_ != 0) {
                EnvSeManager::instance_->LoadLoadingSe(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId,
                            mNextSceneInfo.mMapSubId, mNextSceneInfo.mPointId, mNextSceneInfo.mSaveData);
            }
            mNextSceneInfo.mStep = NextSceneInfo::STEP_WAIT_CHARAS;
            break;
        }
        case NextSceneInfo::STEP_WAIT_CHARAS:
            if (IsFadeEnd(mFadeCapture) || (mFadeState == FADE_COLOR && IsFadeEnd(mFadeColor))) {
                if ((EnvSeManager::instance_ == 0 || !EnvSeManager::instance_->StartLoadingSe()) &&
                    PlayerManager::instance_->GetCharaTop()->IsQueriedTask() &&
                    !PlayerManager::instance_->GetCharaTop()->IsLoadingSceneMotions() &&
                    !NpcManager::instance_->IsNpcsLoading()) {
                    if (IsFinishedDungeon(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId, mNextSceneInfo.mMapSubId)) {
                        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
                        if (player != 0) {
                            const db::MapIDTable* table =
                                db::GetMapIdTableFromId(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId,
                                                        mNextSceneInfo.mMapSubId);
                            int level = player->GetStatus()->mBaseParam.mLv;
                            const db::ChapterTable* chapter =
                                db::GetChapterTable(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId);
                            if (chapter != 0 && table != 0) {
                                mGlobalFlag[GLOBAL_FLAG_REVISIT_LEVEL] =
                                    table->mRevisitLevelAdd + (int)(level * table->mRevisitLevelRate) - chapter->mLevel;
                            }
                        }
                    }
                    mNextSceneInfo.mStep = NextSceneInfo::STEP_LOAD_BATTLE;
                }
                atn::Loader::sInstance->SetNowLoading(1);
            }
            break;
        case NextSceneInfo::STEP_LOAD_BATTLE:
            atn::PostFxManager::instance_->GetMotionBlur()->CreateFrames(
                        IsTown(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId, mNextSceneInfo.mMapSubId) ? 4 : 2);
            ChangeBattleEffSeMap(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId);
            if (!HasNoBattleUI(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId, mNextSceneInfo.mMapSubId)) {
                BattleTask::instance_->LoadBattleResource();
                PopupTask::instance_->LoadLayouts();
                GameUI::instance_->LoadBattleLayouts();
            }
            mNextSceneInfo.mStep = NextSceneInfo::STEP_WAIT_BATTLE;
            atn::Loader::sInstance->SetNowLoading(1);
            break;
        case NextSceneInfo::STEP_WAIT_BATTLE:
            atn::Loader::sInstance->SetNowLoading(1);
            if (!BattleTask::instance_->IsLoadingBattleResource() && !GameUI::instance_->IsLoadingLayouts() &&
                PopupTask::instance_->IsChildTaskAllQueried()) {
                mPreload.Release();
                mNextSceneInfo.mStep = NextSceneInfo::STEP_CREATE_SCENE;
            }
            break;
        case NextSceneInfo::STEP_CREATE_SCENE:
            atn::Loader::sInstance->SetNowLoading(1);
            if (mNextSceneInfo.mSaveData != 0) {
                UpdateDungeonFinished();
            }
            mNextSceneInfo.mScene = GameScene::SetTask(this, mNextSceneInfo.mMapType, mNextSceneInfo.mMapId,
                                                       mNextSceneInfo.mMapSubId);
            if (mNextSceneInfo.mSaveData != 0) {
                mNextSceneInfo.mScene->mSaveData = mNextSceneInfo.mSaveData;
            }
            mNextSceneInfo.mScene->SetTaskPause(1);
            mNextSceneInfo.mStep = NextSceneInfo::STEP_WAIT_SCENE;
            mScene = mNextSceneInfo.mScene;
            break;
        case NextSceneInfo::STEP_WAIT_SCENE: {
            if (IsLoadingNextScene() || PlayerManager::instance_->GetCharaTop()->IsLoadingSceneMotions()) {
                break;
            }
            BattleTask::instance_->SetTaskPause(0);
            AIManager::instance_->MeltTask();
            MapManager::instance_->MeltTask();
            SkillEffectManager::instance_->MeltTask();
            atn::EffectManager::instance_->SetTaskPause(0);
            PlayerManager::instance_->SetTaskPause(0);
            EnemyManager::instance_->SetTaskPause(0);
            NpcManager::instance_->SetTaskPause(0);
            mScene = mNextSceneInfo.mScene;
            if (mNextSceneInfo.mSaveData != 0) {
                mNextSceneInfo.mSaveData->LoadMap();
            } else {
                memset(mLocalFlag, 0, sizeof(mLocalFlag));
                memset(&mGlobalFlag[2200], 0, 0x400);
                memset(&mGlobalFlag[2500], 0, 0x400);
            }
            StartScene(mNextSceneInfo.mPointId);
            if (mNextSceneInfo.mSaveData != 0) {
                mNextSceneInfo.mSaveData->LoadCharas();
                mCamera.StartRollBack(1, 1, -1.0f);
                mSaveWait = 5;
            }
            SetMemberLevels(0);
            GameUI::instance_->StopCommonLayouts();
            GameUI::instance_->StopBattleLayouts();
            GameUI::instance_->UpdateButtonHelp();
            GameUI::instance_->SetTaskPause(0);
            if (mRetryCount > 0) {
                mGlobalFlag[GLOBAL_FLAG_RETRY] = 1;
                mGlobalFlag[GLOBAL_FLAG_RETRY_NUM] = mRetryCount;
            }
            mRetryCount = 0;
            Inventory::instance_->ClearMemberExps();
            if (mNextSceneInfo.mSaveData == 0 && TownTask::instance_ != 0 && mChapterNo >= 600000) {
                PlayerTask* friendTask = PlayerManager::instance_->GetPlayerByType(db::PLAYER_TYPE_KANAN);
                atn::Vector3 rotation = PlayerManager::instance_->GetCharaTop()->GetRotation();
                atn::Vector3 position = PlayerManager::instance_->GetCharaTop()->GetPosition();
                if (friendTask != 0 && (friendTask->GetPosition() - position).GetLength() > 20.0f) {
                    atn::Vector3 offset(-5.0f, 0.0f, -5.0f);
                    offset.Transform(atn::RotMatrixY(rotation.y));
                    atn::Vector3 target = position + offset;
                    int point = mScene->FindMovePoint(target, 0x80000000, 0, 0, -1.0f, 1);
                    if (point != 0) {
                        friendTask->SetPosition(mScene->GetMovePointByNo(point)->mPosition);
                        friendTask->SetRotation(atn::Vector3(0.0f, rotation.y, 0.0f));
                        friendTask->ResetControl(0, 0, 0);
                    }
                }
            }
            if (IsFinishedDungeon(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId, mNextSceneInfo.mMapSubId)) {
                CharaTask* player = PlayerManager::instance_->GetCharaTop();
                if (player != 0) {
                    const db::MapIDTable* table =
                        db::GetMapIdTableFromId(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId,
                                                mNextSceneInfo.mMapSubId);
                    int level = player->GetStatus()->mBaseParam.mLv;
                    const db::ChapterTable* chapter =
                        db::GetChapterTable(mNextSceneInfo.mMapType, mNextSceneInfo.mMapId);
                    if (chapter != 0 && table != 0) {
                        mGlobalFlag[GLOBAL_FLAG_REVISIT_LEVEL] =
                            table->mRevisitLevelAdd + (int)(level * table->mRevisitLevelRate) - chapter->mLevel;
                    }
                }
            }
            mCamera.SetMode(mCamera.mMapMode);
            mCamera.mBirdViewWideRange = 0;
            PlayerManager::instance_->GetCharaTop()->ClearFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
            BattleTask::instance_->mDrawHateArrow = mHateArrowMode;
            mNextSceneInfo.mScene = 0;
            mNextSceneInfo.mStep = NextSceneInfo::STEP_NONE;
            mNextSceneInfo.mSaveData = 0;
            mNextSceneInfo.mPointId = 0;
            mNextSceneInfo.mPlayerStatusSave = 0;
            if (GameLoadTask::saveData_ != 0) {
                delete GameLoadTask::saveData_;
                GameLoadTask::saveData_ = 0;
            }
            mFadeCapture->mTime = 0;
            mFadeCapture->SetHold(0);
            mFadeCapture->mStart = 2;
            mFadeCapture->mColorStart = 0xFF000000;
            mFadeCapture->mColorEnd = 0;
            if (mFadeState == FADE_COLOR) {
                StartFadeIn(30, 2, 0.00001f);
            }
            mControlLockTime = 4;
            mBattleState = BATTLE_END;
            SetGlobalFlag(12, mUnk5670, 0);
            mIsUnsaved = 1;
            if (mIsTownReturn != 0 && TownTask::instance_ != 0 && mScene != 0 && mChapterNo >= 600000) {
                PlayerTask* friendTask = PlayerManager::instance_->GetPlayerByType(db::PLAYER_TYPE_KANAN);
                if (friendTask != 0) {
                    const gs::WarpPoint* point = mScene->FindPoint(9020);
                    if (point != 0) {
                        friendTask->SetPosition(point->mPosition);
                        friendTask->SetRotation(atn::Vector3(0.0f, point->mRotationY, 0.0f));
                        friendTask->ResetControl(0, 0, 0);
                    }
                }
            }
            mIsTownReturn = 0;
            if (IsRevisitedDungeon() && mGlobalFlag[TUTORIAL_REVISIT] == 0) {
                SetGlobalFlag(TUTORIAL_REVISIT, 1, 0);
            }
            mStateFrame = 0;
            if (!mNextSceneInfo.mSharedFiles.empty()) {
                atn::Loader::sInstance->ReleaseRefs(&mNextSceneInfo.mSharedFiles[0],
                                                    mNextSceneInfo.mSharedFiles.size());
            }
            for (unsigned int i = 0; i < mNextSceneInfo.mSharedTextures.size(); i++) {
                mNextSceneInfo.mSharedTextures[i]->Release();
            }
            mNextSceneInfo.mSharedFiles.clear();
            mNextSceneInfo.mSharedTextures.clear();
            {
                unsigned int* files = (unsigned int*)mNextSceneInfo.mFile.GetBuffer();
                unsigned int num = mNextSceneInfo.mFile.GetSize() / 4;
                if (files != 0) {
                    atn::Loader::sInstance->ReleaseRefs(files, num);
                    mNextSceneInfo.mFile.Release();
                }
            }
            if (GameBgm::instance_ != 0 && GameBgm::instance_->GetNumber() > 0 &&
                GameBgm::instance_->IsPaused()) {
                GameBgm::instance_->SetPause(0, atn::SoundManager::PAUSE_SCENE_CHANGE, 45);
            }
            HomeButtonMenu::instance_->mIsEnabled = 1;
            gSystemProfiler->EndLoad();
            break;
        }
        }
        return;
    }

    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    if (mState == STATE_PLAY && (player->IsHidingAtSide() || player->GetCrouch())) {
        atn::RenderManager::instance_->mUseCameraPosition = 1;
    } else {
        atn::RenderManager::instance_->mUseCameraPosition = 0;
    }
    if (mChargeEnabled == 0 && !Config::instance_->GetKeyInput().On(CharaPadData::ACTION_CHARGE)) {
        mChargeEnabled = 1;
    }
    if (mGameOverRequest != 0) {
        mGameOverRequest = 0;
        StartGameOver();
        return;
    }
    if (Config::instance_->mIsDemo != 0) {
        if (mState == STATE_EVENT) {
            mPlayTime--;
        }
        if (mPlayTime >= 21600) {
            if (mState == STATE_GAME_OVER) {
                if (mTrialFade != 0) {
                    mTrialFade->DeleteTask();
                    mTrialFade = 0;
                }
            } else if (mTrialFade == 0) {
                if (mState != STATE_EVENT || Event::Manager::s_Instance->GetCurrentSequence() == 0) {
                    mTrialFade = atn::FadeColor::SetTask(this, 60, 0, 0xFF000000);
                    mTrialFade->mDepth = -10000000.0f;
                    mTrialFade->SetHold(100000);
                    mTrialFade->mActive = 1;
                    if (atn::SoundManager::instance_ != 0) {
                        atn::SoundManager::instance_->SetPlayerVolume(atn::SoundManager::PLAYER_BGM, 0.0f, 60);
                        atn::SoundManager::instance_->SetPlayerVolume(atn::SoundManager::PLAYER_SE, 0.0f, 60);
                        atn::SoundManager::instance_->SetPlayerVolume(atn::SoundManager::PLAYER_VOICE, 0.0f, 60);
                    }
                }
            } else if (IsFadeOver(mTrialFade)) {
                if (mScene->GetMap()->GetMapType() != MapTask::MAP_TYPE_MP_COOP &&
                    mScene->GetMap()->GetMapType() != MapTask::MAP_TYPE_MP_PVP) {
                    mFadeCapture->mLayer = atn::RenderManager::LAYER_2D_OBJECT;
                    mFadeCapture->CaptureScreen();
                    mGameOverRequest = 1;
                }
                if (mTutorialTask != 0) {
                    mTutorialTask->FreezeTask();
                }
                if (mTutorialPopup != 0) {
                    mTutorialPopup->FreezeTask();
                }
                if (MenuCommonTask::instance_ != 0) {
                    MenuCommonTask::instance_->Hide();
                }
                atn::EffectManager::instance_->SetTaskPause(0);
                Event::Manager::s_Instance->FreezeTask();
                if (mCampTask != 0) {
                    mCampTask->FreezeTask();
                }
                if (atn::SoundManager::instance_ != 0) {
                    atn::SoundManager::instance_->StopAll(0, 0);
                    atn::SoundManager::instance_->SetPlayerVolume(atn::SoundManager::PLAYER_BGM, 1.0f, 0);
                    atn::SoundManager::instance_->SetPlayerVolume(atn::SoundManager::PLAYER_SE, 1.0f, 0);
                    atn::SoundManager::instance_->SetPlayerVolume(atn::SoundManager::PLAYER_VOICE, 1.0f, 0);
                }
                if (EnvSeManager::instance_ != 0) {
                    EnvSeManager::instance_->SetSoundStopFlags(0, 1, 0);
                    EnvSeManager::instance_->SetMusicStopFlags(0, 1, 0);
                }
            }
        }
    }
    mControlLockTime--;
    if (mOpenMenuRequest != 0) {
        if (CanOpenMenu()) {
            OpenCampMenu();
        }
        mOpenMenuRequest = 0;
    }

    switch (mState) {
    case STATE_CAMP_MENU:
        if (mFadeColor->mActive == 0) {
            mFadeState = FADE_NONE;
        }
        break;
    case STATE_SELECT_MEMBER:
        if (mSelectMember->mState == SelectMember::STATE_CLOSE) {
            int isDecided = mSelectMember->IsDecided();
            ResumeGame();
            if (mSelectFlagType == 1) {
                SetGlobalFlag(mSelectFlagIndex, isDecided, 0);
            } else {
                SetLocalFlag(mSelectFlagIndex, isDecided);
            }
            if (mSelectMember != 0) {
                mSelectMember->DeleteTask();
                mSelectMember = 0;
            }
        }
        break;
    case STATE_PLAY:
        if (GameUI::instance_->mNewMapType == GameUI::NEW_MAP_TUTORIAL &&
            Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_DECIDE) != 0) {
            if (!mTutorialTaskQueue.empty()) {
                StartTutorial(mTutorialTaskQueue.front());
                mTutorialTaskQueue.pop_front();
            }
            GameUI::instance_->HideNewMap();
            break;
        }
        if (GameUI::instance_->mNewMapType != GameUI::NEW_MAP_TUTORIAL && !mTutorialTaskQueue.empty()) {
            mTutorialTaskQueue.clear();
        }
        PlayerManager::instance_->GetCharaTop()->UpdateAimTarget();
        if (mMotionBlurTime > 0) {
            if (mMotionBlurDelay > 0) {
                if (--mMotionBlurDelay <= 0) {
                    atn::RenderConfig::MBlur param = atn::RenderConfig::instance_->GetMotionBlur();
                    mSavedMotionBlur = param;
                    param.mEnabled = 1;
                    atn::RenderConfig::instance_->SetMotionBlur(param);
                    mSavedBlurFrameStep = atn::RenderConfig::instance_->GetFrameStep();
                    atn::RenderConfig::instance_->SetFrameStep(0.2f);
                }
            } else if (--mMotionBlurTime <= 0) {
                atn::RenderConfig::instance_->SetMotionBlur(mSavedMotionBlur);
                atn::RenderConfig::instance_->SetFrameStep(mSavedBlurFrameStep);
            }
        }
        if (mGlobalFlag[GLOBAL_FLAG_FAVORABILITY_POINTS] >= 10) {
            mGlobalFlag[GLOBAL_FLAG_FAVORABILITY_LEVEL] = mGlobalFlag[GLOBAL_FLAG_FAVORABILITY_POINTS] / 10;
        } else if (mGlobalFlag[GLOBAL_FLAG_FAVORABILITY_POINTS] <= -10) {
            mGlobalFlag[GLOBAL_FLAG_FAVORABILITY_LEVEL] = -1;
        } else {
            mGlobalFlag[GLOBAL_FLAG_FAVORABILITY_LEVEL] = 0;
        }
        if (mReplayBuffer != 0) {
            mReplayBuffer->RecordFrame();
        }
        if (mFadeColor->mActive == 0) {
            mFadeState = FADE_NONE;
        }
        if (mCamera.mMode == GameCamera::MODE_CONTROL) {
            UpdateCeiling();
        } else {
            GameUI::instance_->UpdateButtonHelp();
            PlayerTask* player = PlayerManager::instance_->GetCharaTop();
            if (player->HasMainArms()) {
                if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_REPLAY) != 0 && mReplayBuffer != 0 &&
                    mReplayBuffer->IsFull() != 0 && mReplayReady != 0 && mReplayReadyTime > 0) {
                    StartReplay();
                } else {
                    if (mCamera.mMode == GameCamera::MODE_BIRD_VIEW && mCamera.mMode == mCamera.mPrevMode &&
                        TacView::instance_->IsOpen() == 0) {
                        mCamera.ControlBirdView();
                    }
                    UpdateCamera();
                }
            } else {
                if (player->GetCtrlMode() == CharaTask::CONTROL_MODE_LOCK) {
                    mCamera.CheckModeChange(player);
                    mCamera.Update();
                } else {
                    UpdateCamera();
                }
                if (TownTask::instance_ != 0 &&
                    Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_MINI_MAP) != 0 && mTutorialPopup == 0) {
                    TownTask::instance_->mMiniMap->ToggleDrawAll();
                }
            }
        }
        CoopPlayers::UpdateSecond();
        mActionCamera.Update();
        break;
    case STATE_GAME_OVER:
        if (GameOverTask::instance_ != 0 && !GameOverTask::instance_->IsQueriedTask() && mFadeCapture != 0 &&
            mFadeCapture->mActive != 0 && mFadeCapture->mTime <= 1) {
            mFadeCapture->mTime = 0;
            mFadeCapture->mStart = 2;
        }
        break;
    case STATE_REPLAY:
        UpdateReplay();
        if (mActionCamera.mIsBirdView != 0) {
            mScene->GetMap()->SetHidingPartsVisible(0, PlayerManager::instance_->GetCharaTop()->GetPosition());
        } else {
            mScene->GetMap()->SetHidingPartsVisible(1, PlayerManager::instance_->GetCharaTop()->GetPosition());
        }
        if (mReplayFrame == 0 && mReplayEnded == 1) {
            bool end = false;
            mCamera.Update();
            if (GameUI::instance_ != 0) {
                GameUI::instance_->mButtonRHelp = GameUI::IconInfo(GameUI::IconInfo::ICON_TALK,
                                                                   GameUI::IconInfo::ICON_SUB_RESUME);
            }
            if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                end = true;
            }
            if (end) {
                EndReplay();
            }
            mReplayReadyTime--;
        }
        break;
    case STATE_BATTLE_VIEW:
        if (!mCamera.IsModeChanged()) {
            atn::RenderConfig::instance_->SetMotionBlurEnabled(0);
        }
        atn::EffectManager::instance_->StepKind(5);
        atn::EffectManager::instance_->StepKind(7);
        mActionCamera.Update();
        mScene->GetMap()->SetHidingPartsVisible(0, PlayerManager::instance_->GetCharaTop()->GetPosition());
        if (TacView::instance_->IsOpen() == 0) {
            CloseBattleView();
        }
        break;
    case STATE_EVENT: {
        if (!Event::Manager::s_Instance->mCameras[Event::Manager::s_Instance->mActiveCamera].IsProcessing()) {
            UpdateCeiling();
        }
        SetConfig* config = SetConfig::instance_;
        if (Event::Manager::s_Instance->GetCurrentSequence() != 0 &&
            Event::Manager::s_Instance->GetCurrentSequence()->GetState() == Event::Sequence::STATE_PLAYING) {
            mEventFrame++;
        }
        if ((mEventFrame > 90 || config->mEventUI.mEventSkipType == SetConfig::EventUIConfig::EVENT_SKIP_AT_ONCE) &&
            Event::Manager::s_Instance->mSequence != 0 &&
            (Config::instance_->mIsDemo == 0 ||
             Event::Manager::s_Instance->mSequence->mId != db::EVENT_RETURN_TO_ABYSS)) {
            const Event::Cut* cut = Event::Manager::s_Instance->mSequence->GetCurrentCut();
            switch (cut->mSkip) {
            case Event::Cut::SKIP_NEXT:
            case Event::Cut::SKIP_ALL:
                if (mEventSkipTime > 0) {
                    mEventSkipTime--;
                    MenuCommonTask::instance_->AddButtonHint(MenuCommonTask::BUTTON_HINT_SKIP_DECIDE,
                                                             atn::Vector3(atn::constant::VEC3_ZERO), 0);
                    if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_EVENT_SKIP_DECIDE) != 0) {
                        Event::Manager::s_Instance->AddCommand(Event::Manager::COMMAND_SKIP, 0);
                    }
                } else if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_EVENT_SKIP) != 0) {
                    mEventSkipTime = 120;
                }
                break;
            case Event::Cut::SKIP_FAST: {
                atn::Keyboard* keyboard = atn::Keyboard::instance_;
                if (mEventSkipRequest != 0 ||
                    Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_EVENT_SKIP) != 0) {
                    Event::Manager::s_Instance->AddCommand(Event::Manager::COMMAND_SKIP, 0);
                    mEventSkipRequest = 0;
                } else if (Config::instance_->GetKeyInput().Release(CharaPadData::ACTION_EVENT_SKIP) != 0) {
                    Event::Manager::s_Instance->AddCommand(Event::Manager::COMMAND_END_SKIP, 0);
                } else if (keyboard != 0 && keyboard->Press(atn::Keyboard::PORT_0, 0xF1B1)) {
                    Event::Manager::s_Instance->SkipSequence();
                }
                break;
            }
            default:
                mEventSkipRequest = 0;
                break;
            }
        } else if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_EVENT_SKIP) != 0) {
            mEventSkipRequest = 1;
        } else if (Config::instance_->GetKeyInput().Release(CharaPadData::ACTION_EVENT_SKIP) != 0) {
            mEventSkipRequest = 0;
        }
        if (Event::Manager::s_Instance != 0) {
            if (Event::Manager::s_Instance->mFixEventDelay != 0 && atn::RenderConfig::Order()->mFps15 == 0 &&
                Event::Manager::s_Instance->GetCurrentSequence() != 0 &&
                Event::Manager::s_Instance->GetCurrentSequence()->GetState() == Event::Sequence::STATE_PLAYING) {
                if (mEventTimeStarted == 0) {
                    mEventTimeStarted = 1;
                    mEventTime = OS_TICKS_TO_MSEC(OSGetTime());
                }
                s64 now = OS_TICKS_TO_MSEC(OSGetTime());
                int time = now - mEventTime;
                mEventTime = now;
                mEventDelay += time / 1000.0f - 1.0f / 30.0f;
                if (Event::Manager::s_Instance->mHasMultiAudio != 0) {
                    Event::Manager::s_Instance->mEventTime += 1.0f;
                }
                if (mEventDelay >= 1.0f / 30.0f) {
                    int stepNum = (float)floor(30.0f * mEventDelay);
                    UpdateTasks(stepNum);
                    mEventDelay -= 1.0f / 30.0f * stepNum;
                    if (Event::Manager::s_Instance->mHasMultiAudio != 0) {
                        for (int i = 0; i < stepNum; i++) {
                            Event::Manager::s_Instance->mEventTime += 1.0f;
                        }
                    }
                }
            }
            if (Event::Manager::s_Instance->mHasMultiAudio != 0) {
                Event::Manager::s_Instance->mMultiAudioTime += 1.0f;
            }
        }
        break;
    }
    case STATE_LEARN_RESULT:
        mScene->GetMap()->SetHidingPartsVisible(1, PlayerManager::instance_->GetCharaTop()->GetPosition());
        mActionCamera.Update();
        if (mActionCamera.mIsRunning == 0) {
            EndLevelUpView();
        }
        break;
    case STATE_MP_RESULT:
    case STATE_MP_RESULT_LATE:
        mScene->GetMap()->SetHidingPartsVisible(1, PlayerManager::instance_->GetCharaTop()->GetPosition());
        mActionCamera.Update();
        if (mActionCamera.mFrame > 150 && mState == STATE_MP_RESULT) {
            mState = STATE_MP_RESULT_LATE;
            StopMotionBlur();
        }
        break;
    case STATE_WARP:
        mCamera.Update();
        if (mFadeColor->mActive == 0) {
            mFadeState = FADE_NONE;
        }
        break;
    case STATE_TUTORIAL:
        if (mTutorialTask->IsQueriedTask() && mTutorialTask->mState == TutorialTask::STATE_LOAD) {
            mTutorialTask->Start(instance_->mCamera.mDrawCamera);
            if (MenuCommonTask::instance_ != 0) {
                MenuCommonTask::instance_->Show();
            }
        } else if (mTutorialTask->mState == TutorialTask::STATE_END) {
            if (MenuCommonTask::instance_ != 0) {
                MenuCommonTask::instance_->Hide();
            }
            EndTutorial();
        }
        break;
    }

    if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_CAMP_MENU) != 0 && CanOpenMenu()) {
        OpenFieldMenu(-1, -1);
    }
    if (atn::SoundManager::instance_ != 0 && mState == STATE_PLAY) {
        atn::Vector3 position = PlayerManager::instance_->GetCharaTop()->GetPosition();
        position.y += 1.0f;
        atn::Vector3 rotation = mCamera.mCamera.GetRotation();
        rotation.y = atn::NormalizeAngle((float)M_PI + rotation.y);
        atn::SoundManager::instance_->mListener.Update(position, rotation);
    }
    if (mPlayerUnlockTime > 0 && --mPlayerUnlockTime <= 0 && PlayerManager::instance_ != 0 &&
        PlayerManager::instance_->GetCharaTop() != 0) {
        PlayerManager::instance_->GetCharaTop()->ClearFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
    }
    if (PlayerManager::instance_ != 0) {
        int magicianNum = 0;
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            if (!player->IsFreezeTask() &&
                !player->IsUntargetable() &&
                player->GetParam()->mJob == CharaParam::JOB_MAGIC) {
                magicianNum++;
            }
        }
        if (mGlobalFlag[GLOBAL_FLAG_MAGICIAN_NUM] != magicianNum) {
            SetGlobalFlag(GLOBAL_FLAG_MAGICIAN_NUM, magicianNum, 0);
        }
    }
    if (mLastState != mState) {
        mLastState = mState;
        mStateFrame = 0;
    } else {
        mStateFrame++;
    }
    if (mTutorialPopup != 0) {
        if (mTutorialPopup->IsPausedTask()) {
            if (Event::Manager::s_Instance->IsBlackMaskShown() == 0) {
                mTutorialPopup->SetTaskPause(0);
            }
        } else if (mTutorialPopup->mState == TutorialPopup::STATE_END) {
            mTutorialPopup->DeleteTask();
            mTutorialPopup = 0;
        }
    } else if (!mTutorialPopupQueue.empty() && mState != STATE_EVENT && mState != STATE_TUTORIAL) {
        int no = mTutorialPopupQueue.front();
        mTutorialPopupQueue.pop_front();
        StartTutorial(no);
    }
}

// The two functions below are inlined in GameTask::Draw; the names are descriptive.
static void ResetBattleView(GameUI* ui) {
    for (int i = 0; i < 7; i++) {
        ui->mReplay.mAnimes[i]->FreezeTask();
    }
    for (int i = 0; i < 4; i++) {
        ui->mReplay.mAnimes[i]->SetTimer(0.0f);
    }
}

static void UpdateBattleView(GameUI* ui) {
    atn::D2A_Task* loopOpen = ui->mReplay.mAnimes[6];
    if (!loopOpen->IsFreezeTask() && ui->mReplay.mAnimes[5]->IsFreezeTask() && loopOpen->IsFinished()) {
        loopOpen->FreezeTask();
        ui->mReplay.mAnimes[5]->MeltTask();
    }
    if (!ui->mReplay.mAnimes[4]->IsFreezeTask() && ui->mReplay.mAnimes[4]->IsFinished()) {
        ui->mReplay.mAnimes[4]->FreezeTask();
    }
}

static void StartBattleViewButton(GameUI* ui, int type) {
    atn::SE::Play(s_soundNames[5], 1.0f, 0, -1);
    if (type != 0) {
        ui->mReplay.mAnimes[2]->MeltTask();
    } else {
        ui->mReplay.mAnimes[0]->MeltTask();
    }
}

// Inlined; the name is descriptive. Shows the layouts 0 and 1, or 2 and 3 with the other setting of the buttons.
inline void GameTask::DrawBattleViewButton(GameUI* ui, int type) {
    if ((mReplayReady != 0 && mReplayReadyTime > 0) || mBattleViewButtonTime > 0) {
        if ((type == 0 && ui->mReplay.mAnimes[0]->IsFreezeTask() && ui->mReplay.mAnimes[1]->IsFreezeTask()) ||
            (type != 0 && ui->mReplay.mAnimes[2]->IsFreezeTask() && ui->mReplay.mAnimes[3]->IsFreezeTask())) {
            StartBattleViewButton(ui, type);
        } else if ((type == 0 && !ui->mReplay.mAnimes[0]->IsFreezeTask() && ui->mReplay.mAnimes[1]->IsFreezeTask()) ||
                   (type != 0 && !ui->mReplay.mAnimes[2]->IsFreezeTask() && ui->mReplay.mAnimes[3]->IsFreezeTask())) {
            if (type != 0) {
                ui->mReplay.mAnimes[3]->FreezeTask();
                if (ui->mReplay.mAnimes[2]->IsFinished()) {
                    ui->mReplay.mAnimes[3]->MeltTask();
                }
            } else {
                ui->mReplay.mAnimes[1]->FreezeTask();
                if (ui->mReplay.mAnimes[0]->IsFinished()) {
                    ui->mReplay.mAnimes[1]->MeltTask();
                }
            }
        } else if ((type == 0 && !ui->mReplay.mAnimes[1]->IsFreezeTask()) ||
                   (type != 0 && !ui->mReplay.mAnimes[3]->IsFreezeTask())) {
            if (type != 0) {
                ui->mReplay.mAnimes[2]->FreezeTask();
            } else {
                ui->mReplay.mAnimes[0]->FreezeTask();
            }
        }
    } else {
        if ((type == 0 && (!ui->mReplay.mAnimes[0]->IsFreezeTask() || !ui->mReplay.mAnimes[1]->IsFreezeTask())) ||
            (type != 0 && (!ui->mReplay.mAnimes[2]->IsFreezeTask() || !ui->mReplay.mAnimes[3]->IsFreezeTask()))) {
            atn::SE::Play(s_soundNames[6], 1.0f, 0, -1);
        }
        ResetBattleView(ui);
    }
}

void GameTask::UpdatePlayerUI() {
    if (CrossbowMenuTask::instance_->IsFreezeTask()) {
        CrossbowMenuTask::instance_->Open();
    }
    CrossbowMenuTask::instance_->FreezeTask();
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    if (mState == STATE_PLAY && mCamera.mMode != GameCamera::MODE_BIRD_VIEW &&
        mCamera.mMode != GameCamera::MODE_CHANT) {
        if ((player->mMainArms != 0 && player->mMainArms->GetCategory() == ArmsParam::CATEGORY_CROSSBOW) ||
            (player->mCrouch &&
             (player->GetCharaId() == db::CHARA_ID_MP_ZANGURG || player->GetCharaId() == db::CHARA_ID_MP_BERITH))) {
            CrossbowMenuTask::instance_->MeltTask();
        }
    }
    GameUI::instance_->UpdateScreen();
    GameUI::instance_->UpdateBattleLayouts();
}

void GameTask::DrawPlayerUI() {
    UpdatePlayerUI();
    if (mCamera.mMode == GameCamera::MODE_SHOOT || mCamera.mMode == GameCamera::MODE_CROUCH) {
        PlayerManager::instance_->GetCharaTop()->DrawReticle();
    }
    GameUI::instance_->UpdateTacViewCursor(0, 0);
}

// 0x8036B7F4
void GameTask::Draw() {
    if (Config::instance_->GetDrawGameInfo() != 0) {
        atn::DrawHelper::instance_->mLayer = atn::RenderManager::LAYER_DEBUG;
        float y = 45.0f;
        wchar_t text[0x100];
        wchar_t name[0x100];
        char line[0x100];
        if (GetCurrentMap() != 0 && GetCurrentMap()->mMapIdTable != 0) {
            const db::MapIDTable* table = GetCurrentMap()->mMapIdTable;
            atn::Font::instance_->ConvertUnicode(name, table->mFileName, 0x100);
            atn::swprintf(text, L"%s %s", name, table->mName);
            float width = atn::Font::instance_->GetFontSizeUnicode(14.0f, text, true, 1, 0.0f);
            atn::DrawHelper::instance_->DrawFontU(590.0f - width, y, 0.0f, 14.0f, 14.0f, text, 0xFFFFFFFF, true, 1,
                                                  0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            y += 15.0f;

            atn::swprintf(text, L"Chapter: %d", mChapterNo);
            width = atn::Font::instance_->GetFontSizeUnicode(14.0f, text, true, 1, 0.0f);
            atn::DrawHelper::instance_->DrawFontU(590.0f - width, y, 0.0f, 14.0f, 14.0f, text, 0xFFFFFFFF, true, 1,
                                                  0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            y += 15.0f;

            atn::Vector3 position = PlayerManager::instance_->GetCharaTop()->GetPosition();
            atn::swprintf(text, L"Pos: %.2f, %.2f, %.2f", position.x, position.y, position.z);
            width = atn::Font::instance_->GetFontSizeUnicode(14.0f, text, true, 1, 0.0f);
            atn::DrawHelper::instance_->DrawFontU(590.0f - width, y, 0.0f, 14.0f, 14.0f, text, 0xFFFFFFFF, true, 1,
                                                  0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            y += 15.0f;

            if (mState == STATE_EVENT) {
                Event::Sequence* sequence = Event::Manager::s_Instance->GetCurrentSequence();
                if (sequence != 0) {
                    atn::Font::instance_->ConvertUnicode(name, sequence->GetName(), 0x100);
                    if (sequence->GetCurrentCut() != 0) {
                        atn::swprintf(text, L"Event: %s  cut %d", name, sequence->GetCurrentCut()->GetId());
                    } else {
                        atn::swprintf(text, L"Event: %s", name);
                    }
                    width = atn::Font::instance_->GetFontSizeUnicode(14.0f, text, true, 1, 0.0f);
                    atn::DrawHelper::instance_->DrawFontU(590.0f - width, y, 0.0f, 14.0f, 14.0f, text, 0xFFFFFFFF,
                                                          true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
                    y += 15.0f;
                }
            }
            if (Config::instance_->mIsDemo != 0) {
                unsigned int second = GetPlayTime() / 30;
                atn::swprintf(text, L"PlayTime: %02d:%02d", second / 60, second % 60);
                width = atn::Font::instance_->GetFontSizeUnicode(14.0f, text, true, 1, 0.0f);
                atn::DrawHelper::instance_->DrawFontU(590.0f - width, y, 0.0f, 14.0f, 14.0f, text, 0xFFFFFFFF, true,
                                                      1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
                y += 15.0f;
            }
        }

        float total1 = atn::MemoryManager::Instance()->GetMem1Size() / 1048576.0f;
        float total2 = atn::MemoryManager::Instance()->GetMem2Size() / 1048576.0f;
        float total3 = atn::MemoryManager::Instance()->GetDebugSize() / 1048576.0f;
        float used1 = atn::MemoryManager::Instance()->mMem1.GetUsedSize() / 1048576.0f;
        float used2 = atn::MemoryManager::Instance()->mMem2.GetUsedSize() / 1048576.0f;
        float used3 = atn::MemoryManager::Instance()->mOverflow.GetUsedSize() / 1048576.0f;
        sprintf(line, "MEM1+2: %8.4f / %8.4f", used1 + used2, total1 + total2);
        atn::Font::instance_->ConvertUnicode(text, line, 0x100);
        float width = atn::Font::instance_->GetFontSizeUnicode(12.0f, text, true, 1, 0.0f);
        atn::DrawHelper::instance_->DrawFontU(590.0f - width, y, -1000000.0f, 12.0f, 12.0f, text, 0xFFFFFFFF,
                                              true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
        y += 13.0f;
        sprintf(line, "MEMDBG: %8.4f / %8.4f", used3, total3);
        atn::Font::instance_->ConvertUnicode(text, line, 0x100);
        width = atn::Font::instance_->GetFontSizeUnicode(12.0f, text, true, 1, 0.0f);
        atn::DrawHelper::instance_->DrawFontU(590.0f - width, y, -1000000.0f, 12.0f, 12.0f, text, 0xFFFFFFFF,
                                              true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
        atn::DrawHelper::instance_->mLayer = atn::RenderManager::LAYER_2D_OBJECT;
    }

    mFadeColor->FreezeTask();
    if (mNextSceneInfo.mStep != NextSceneInfo::STEP_NONE) {
        if (mNextSceneInfo.mStep == NextSceneInfo::STEP_START) {
            mFadeCapture->CaptureScreen();
        }
        mFadeColor->MeltTask();
        return;
    }
    if (mFadeCaptureLayer >= 0) {
        mFadeCapture->mLayer = mFadeCaptureLayer;
        mFadeCapture->CaptureScreen();
        mFadeCaptureLayer = -1;
    }
    UpdatePlayerUI();

    int type = SetConfig::instance_->GetSwingReplay();
    bool showIcon = false;
    bool hide = false;
    switch (mState) {
    case STATE_CAMP_MENU:
        mFadeColor->MeltTask();
        break;
    case STATE_SHOP:
        mFadeColor->MeltTask();
        break;
    case STATE_PLAY:
        if (mCamera.mMode == GameCamera::MODE_SHOOT || mCamera.mMode == GameCamera::MODE_CROUCH) {
            PlayerManager::instance_->GetCharaTop()->DrawReticle();
        }
        if (mActionCameraChara != 0) {
            mActionCameraChara->DrawRegister();
        }
        mFadeColor->MeltTask();
        if (mCamera.mMode == GameCamera::MODE_BIRD_VIEW && mCamera.mMode == mCamera.mPrevMode) {
            showIcon = true;
        } else if (mCamera.mMode == 7) {
            showIcon = true;
            hide = true;
        } else if (mCamera.mMode == GameCamera::MODE_CHANT) {
            PlayerTask* head = PlayerManager::instance_->GetCharaTop();
            if (MP::Manager2::instance_ != 0 && head != 0 && head->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                head->GetCtrlModeSub() == CharaTask::CTRL_SUB_CHARGE) {
                showIcon = true;
                hide = true;
            }
        }
        if (mReplayBuffer != 0) {
            DrawBattleViewButton(GameUI::instance_, type);
        }
        break;
    case STATE_REPLAY: {
        GameUI* ui = GameUI::instance_;
        UpdateBattleView(ui);
        mReplayBuffer->DrawFrame(-mReplayFrame);
        if (mActionCamera.mIsBirdView != 0 && mReplayFrame == 0) {
            ui->mReplay.mAnimes[5]->mData.mVars.SetVariableFloat("iconOn", 0.0f);
            showIcon = true;
        }
        break;
    }
    case STATE_BATTLE_VIEW: {
        GameUI* ui = GameUI::instance_;
        UpdateBattleView(ui);
        if (mActionCamera.mIsBirdView != 0) {
            ui->mReplay.mAnimes[5]->mData.mVars.SetVariableFloat("iconOn", 0.0f);
            showIcon = true;
            if (TacView::instance_ != 0 && TacView::instance_->IsOpen() == 0) {
                hide = true;
            }
        }
        break;
    }
    case STATE_EVENT:
        mFadeColor->MeltTask();
        if (mReplayBuffer != 0) {
            ResetBattleView(GameUI::instance_);
        }
        break;
    case STATE_LEARN_RESULT:
    case STATE_MP_RESULT:
    case STATE_MP_RESULT_LATE:
        mActionCamera.Draw();
        if (mReplayBuffer != 0) {
            ResetBattleView(GameUI::instance_);
        }
        break;
    case STATE_WARP:
        atn::Loader::sInstance->SetNowLoading(1);
        mFadeColor->MeltTask();
        if (mWarpFrame == 0) {
            PlayerTask* head = PlayerManager::instance_->GetCharaTop();
            const gs::WarpPoint* point = mScene->FindPoint(mWarpPointId);
            if (point != 0) {
                head->SetPosition(point->mPosition);
                head->SetRotation(atn::Vector3(0.0f, point->mRotationY, 0.0f));
                head->ResetControl(0, 0, 0);
                mCamera.StartRollBack(1, 1, -1.0f);
                if (mChapterNo >= 600000) {
                    PlayerTask* friendTask = PlayerManager::instance_->GetPlayerByType(db::PLAYER_TYPE_KANAN);
                    if (friendTask != 0) {
                        atn::Vector3 offset(-5.0f, 0.0f, -5.0f);
                        offset.Transform(atn::RotMatrixY(point->mRotationY));
                        atn::Vector3 position = point->mPosition + offset;
                        int no = mScene->FindMovePoint(position, 0x80000000, 0, 0, -1.0f, 1);
                        if (no != 0) {
                            friendTask->SetPosition(mScene->GetMovePointByNo(no)->mPosition);
                            friendTask->SetRotation(atn::Vector3(0.0f, point->mRotationY, 0.0f));
                            friendTask->ResetControl(0, 0, 0);
                        }
                    }
                }
            }
        } else if (mWarpFrame > 5) {
            if (TownTask::instance_ == 0 || TownTask::instance_->IsChildTaskAllQueried()) {
                EndWarp();
            }
        }
        mWarpFrame++;
        break;
    case 2:
    case STATE_SAVE_LOAD:
    case STATE_SELECT_MEMBER:
    case STATE_GAME_OVER:
    case STATE_TUTORIAL:
        break;
    }
    GameUI::instance_->UpdateTacViewCursor(showIcon, hide);
    mCamera.DrawDebugInfo();
}

// 0x8036CA60
void GameTask::StartScene(int pointId) {
    mScene->SetTaskPause(0);
    if (pointId > 0) {
        mScene->Start(pointId);
    } else {
        mScene->Start(mScene->mPlayerStartPoint);
    }
    mCamera.SetMode(mCamera.mMapMode);
    mCamera.StartRollBack(1, 1, -1.0f);

    MapTask* map = mScene->GetMap();
    if (map->GetMapType() == MapTask::MAP_TYPE_DUNGEON || map->GetMapType() == MapTask::MAP_TYPE_MP_COOP ||
        map->GetMapType() == MapTask::MAP_TYPE_MP_PVP) {
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            if ((enemy->mPointFlags & 0x40) != 0x40) {
                enemy->ChangeArms(0, 0, 0);
            }
        }
        for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
            if ((player->mPointFlags & 0x40) != 0x40) {
                player->ChangeArms(0, 0, 0);
            }
        }
        if (map->mType == MapTask::MAP_TYPE_DUNGEON && mReplayBuffer == 0 && map->mId == db::DUNGEON_ARENA) {
            mReplayBuffer = new (MEMORY_TAG_1, "", "", 0) ReplayBuffer;
            atn::EffectManager::instance_->mCallback = mReplayBuffer;
        }
    }

    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    if (mGamePauseTask != 0) {
        mGamePauseTask->mPlayer = player;
    }
    if (EnvSeManager::instance_ != 0) {
        if (EnvSeManager::instance_->mState != EnvSeManager::STATE_RUNNING) {
            MapTask* current = mScene->GetMap();
            if (current != 0 && current->mType == MapTask::MAP_TYPE_DUNGEON &&
                current->mId == db::DUNGEON_CASTLE_POST_WAR && current->GetMapSubId() == 13 &&
                pointId == 100) {
                EnvSeManager::instance_->mMusicWaitFrame = 3;
            }
            EnvSeManager::instance_->Start();
        }
        EnvSeManager::instance_->StopLoadingSe();
    }
    if (map->mType == MapTask::MAP_TYPE_DUNGEON && map->mId == db::DUNGEON_LAST && map->mSubId == 4) {
        mGlobalFlag[GLOBAL_FLAG_LAST_DUNGEON_4] = 1;
    }
}

// 0x8036CC90
void GameTask::UpdateCamera() {
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    mCamera.CheckModeChange(player);
    if (mCamera.mMode != GameCamera::MODE_BIRD_VIEW && !player->IsFreezeTask() && !player->IsPausedTask() &&
        mActionCameraChara == 0) {
        player->ControlButtons(this);
    }
    UpdateCeiling();

    atn::RenderConfig::Dof dof = atn::RenderConfig::instance_->GetDof();
    if (mCamera.mMode == GameCamera::MODE_SHOOT || mCamera.mMode == GameCamera::MODE_CROUCH) {
        dof.mNearEnd = 4.0f;
        atn::RenderConfig::instance_->SetDof(dof);
    } else if (GetCurrentMap() != 0) {
        dof.mNearEnd = GetCurrentMap()->mNearEnd;
        float length = mCamera.mCamera.GetLength();
        if (length < 25.0f) {
            float rate = length / 25.0f;
            dof.mNearEnd = atn::Lerp(1.0f, GetCurrentMap()->mNearEnd, rate);
        }
        atn::RenderConfig::instance_->SetDof(dof);
    }
    if (MP::Manager2::instance_ != 0) {
        atn::RenderConfig::instance_->mDof.mEnabled = 0;
    }
    UpdateSpecialAttackCamera();

    if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_ATTRACT_HATE) != 0 &&
        GameUI::instance_->mNewMapType == GameUI::NEW_MAP_GATHERING) {
        GameUI::instance_->HideNewMap();
        SetGlobalFlag(GLOBAL_FLAG_SHOW_GATHERING, 0, 0);
        BattleCharaTask::NextActionCommand command(BattleCharaTask::NextActionCommand::COMMAND_ATTRACT_HATE);
        command.mDelay = 3;
        if (PlayerManager::instance_ != 0) {
            PlayerTask* head = PlayerManager::instance_->GetCharaTop();
            if (head != 0) {
                head->SetNextAction(command);
            }
        }
    }
    if (mBattleViewButtonTime > 0) {
        mBattleViewButtonTime--;
    }
    if (mUnk55BC > 0) {
        mUnk55BC--;
    }
}

// 0x8036CFA4
void GameTask::UpdateCeiling() {
    if (mUpdateCamera != 0) {
        mCamera.Update();
    }
    int visible = 0;
    switch (mCamera.mMode) {
        case GameCamera::MODE_DEFAULT:
        case GameCamera::MODE_HIDE:
        case GameCamera::MODE_CHASE:
        case GameCamera::MODE_CHASE_REAR:
            if (Config::instance_->GetPlayerConfig().mAlwaysBirdview != 0) {
                visible = 1;
            }
            break;
        case GameCamera::MODE_CHANT:
        case GameCamera::MODE_BIRD_VIEW: {
            atn::Vector3 rotation = atn::GetRotationFromDirection(
                (mCamera.mCamera.GetTarget() - mCamera.mCamera.GetPosition()).GetNormalize());
            if (rotation.x >= (float)M_PI / 4 || mCamera.mMode == mCamera.mPrevMode) {
                visible = 1;
            }
            break;
        }
        case 7:
            if (mCamera.mMode == mCamera.mPrevMode) {
                visible = 1;
            }
            break;
    }
    if (mActionCameraChara != 0) {
        visible = 0;
    }
    mScene->GetMap()->SetHidingPartsVisible(!visible, PlayerManager::instance_->GetCharaTop()->GetPosition());
}

inline void GameTask::StartActionCamera(CharaTask* chara) {
    if (chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
        chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_OVERDRIVE && mActionCamera.mIsRunning == 0 &&
        chara->GetSkill() != 0) {
        BattleEffSeFiles* data = FindBattleEffSe(chara->GetSkill()->mEffectId);
        if (data != 0 && data->mApplyCamera.GetXsca() != 0) {
            mActionCamera.SetTarget(2, chara, chara->GetPosition());
            mActionCamera.SetAnimations(data->mApplyCamera.GetXsca(), data->mHitCamera.GetXsca());
            mActionCamera.Start(0);
            mActionCamera.mFrame = (int)chara->GetModel()->GetMotionFrame(0);
            if (chara->GetAIData()->mTarget != 0) {
                mActionCamera.SetTargetPosition(chara->GetAIData()->GetTargetPosition(2));
            }
            mActionCamera.mCheckCollision = 1;
            mActionCameraChara = chara;
            PlayerManager::instance_->SetTaskPause(1);
            PlayerManager::instance_->FreezeTask();
            EnemyManager::instance_->SetTaskPause(1);
            EnemyManager::instance_->FreezeTask();
        }
    }
}

inline void GameTask::StartKagenuiCamera(CharaTask* chara) {
    if (chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
        chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_CHARGE_ATTACK &&
        mActionCamera.mIsRunning == 0 &&
        chara->GetModel()->GetMotionFrame(0) < 3.0f && chara->GetSkill() != 0) {
        BattleEffSeFiles* data = FindBattleEffSe(chara->GetSkill()->mEffectId);
        if (data != 0 && data->mApplyCamera.GetXsca() != 0) {
            mActionCamera.SetTarget(3, chara, chara->GetPosition());
            mActionCamera.SetAnimations(data->mApplyCamera.GetXsca(), data->mHitCamera.GetXsca());
            mActionCamera.Start(0);
            mActionCamera.mFrame = (int)chara->GetModel()->GetMotionFrame(0);
            if (chara->mControl.get() != 0) {
                mActionCamera.SetTargetPosition(chara->mControl->GetTargetPosition());
            }
            if (chara->GetAIData()->mTarget != 0) {
                mActionCamera.mDistanceOffset = chara->GetAIData()->mTarget->GetKagenuiCameraAddScale();
            }
            mActionCamera.mCheckCollision = 1;
            mActionCameraChara = chara;
            PlayerManager::instance_->SetTaskPause(1);
            PlayerManager::instance_->FreezeTask();
            EnemyManager::instance_->SetTaskPause(1);
            EnemyManager::instance_->FreezeTask();
        }
    }
}

// 0x8036D2D0
void GameTask::UpdateSpecialAttackCamera() {
    if (mActionCameraChara != 0) {
        if (mActionCamera.mIsRunning != 0 && (mActionCamera.mType == 2 || mActionCamera.mType == 3)) {
            switch (db::GetPlayerTypeFromCharaId(mActionCameraChara->GetCharaId())) {
                case db::PLAYER_TYPE_ELZA:
                    static_cast<BattleCharaTask*>(mActionCameraChara)->ExecuteChara();
                    break;
                case db::PLAYER_TYPE_QUARK:
                case db::PLAYER_TYPE_SEIREN:
                    static_cast<BattleCharaTask*>(mActionCameraChara)->ExecuteChara();
                    if (mActionCamera.mFrame >= 61) {
                        EnemyManager::instance_->MeltTask();
                    }
                    if (mActionCameraChara->GetCtrlMode() != CharaTask::CONTROL_MODE_PROGRAM ||
                        mActionCameraChara->GetCtrlModeSub() != CharaTask::CTRL_SUB_CHARGE_ATTACK ||
                        mActionCamera.mIsRunning == 0) {
                        if (mActionCamera.mIsRunning != 0) {
                            mActionCamera.Stop();
                        }
                        mActionCameraChara = 0;
                    }
                    break;
                case db::PLAYER_TYPE_YURIS:
                case db::PLAYER_TYPE_JACKAL:
                    if (mActionCameraChara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                        (mActionCameraChara->GetCtrlModeSub() == CharaTask::CTRL_SUB_MAGIC ||
                         mActionCameraChara->GetCtrlModeSub() == CharaTask::CTRL_SUB_MAGIC_END)) {
                        static_cast<BattleCharaTask*>(mActionCameraChara)->ExecuteChara();
                    }
                    break;
                case db::PLAYER_TYPE_KANAN:
                case db::PLAYER_TYPE_MANAMIA:
                    static_cast<BattleCharaTask*>(mActionCameraChara)->ExecuteChara();
                    if (mActionCameraChara->GetCtrlMode() != CharaTask::CONTROL_MODE_PROGRAM ||
                        (mActionCameraChara->GetCtrlModeSub() != CharaTask::CTRL_SUB_MAGIC &&
                         mActionCameraChara->GetCtrlModeSub() != CharaTask::CTRL_SUB_MAGIC_END)) {
                        mActionCamera.Stop();
                        mActionCameraChara = 0;
                    }
                    break;
            }
        } else {
            mActionCameraChara = 0;
        }
        if (mActionCameraChara == 0) {
            PlayerManager::instance_->SetTaskPause(0);
            PlayerManager::instance_->MeltTask();
            EnemyManager::instance_->SetTaskPause(0);
            EnemyManager::instance_->MeltTask();
            NpcManager::instance_->MeltTask();
            SkillEffectManager::instance_->SetPaused(0);
            mScene->mEventScript->SetTaskPause(0);
        }
        return;
    }

    if (--mSpecialAttackCameraWait > 0) {
        return;
    }
    CharaTask* chara = mActionCameraRequest;
    if (chara == 0) {
        return;
    }
    int type = db::GetPlayerTypeFromCharaId(chara->GetCharaId());
    switch (type) {
        case db::PLAYER_TYPE_ELZA:
            StartActionCamera(chara);
            break;
        case db::PLAYER_TYPE_QUARK:
        case db::PLAYER_TYPE_SEIREN:
            StartKagenuiCamera(chara);
            break;
        case db::PLAYER_TYPE_KANAN:
        case db::PLAYER_TYPE_YURIS:
        case db::PLAYER_TYPE_MANAMIA:
        case db::PLAYER_TYPE_JACKAL:
            if (chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
                chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_MAGIC &&
                mActionCamera.mIsRunning == 0 &&
                chara->GetModel()->GetMotionFrame(0) < 3.0f + Config::instance_->GetPlayerConfig().mMagicCutFrame &&
                chara->GetSkill() != 0) {
                BattleEffSeFiles* data = FindBattleEffSe(chara->GetSkill()->mEffectId);
                if (data != 0 && data->mApplyCamera.GetXsca() != 0) {
                    mActionCamera.SetTarget(2, chara, chara->GetPosition());
                    mActionCamera.SetAnimations(data->mApplyCamera.GetXsca(), data->mHitCamera.GetXsca());
                    mActionCamera.Start(0);
                    mActionCamera.mFrame = (int)chara->GetModel()->GetMotionFrame(0);
                    if (chara->GetAIData()->mTarget != 0 && !chara->IsPlayer()) {
                        mActionCamera.SetTargetPosition(
                            chara->GetAIData()->mTarget->GetMeteorCameraTargetPosition(chara->GetRotation().y));
                        if (data->mHitCamera.GetXsca() != 0) {
                            mActionCamera.mDistanceOffset = chara->GetAIData()->mTarget->GetMeteorCameraAddScale();
                            mActionCamera.mMinFrame =
                                0.4f * (chara->GetPosition() - chara->GetAIData()->mTarget->GetPosition()).GetLength();
                        }
                    } else {
                        mActionCamera.SetTargetPosition(chara->GetProgramAction().mTarget);
                        if (data->mHitCamera.GetXsca() != 0) {
                            mActionCamera.mMinFrame =
                                0.4f * (chara->GetPosition() - chara->GetProgramAction().mTarget).GetLength();
                        }
                    }
                    if (type == db::PLAYER_TYPE_KANAN || type == db::PLAYER_TYPE_MANAMIA) {
                        mActionCamera.mCheckCollision = 0;
                    } else {
                        mActionCamera.mCheckCollision = 1;
                    }
                    mActionCameraChara = chara;
                    PlayerManager::instance_->SetTaskPause(1);
                    if (type == db::PLAYER_TYPE_YURIS || type == db::PLAYER_TYPE_JACKAL) {
                        PlayerManager::instance_->FreezeTask();
                    }
                    EnemyManager::instance_->SetTaskPause(1);
                }
            }
            break;
    }
    if (mActionCameraChara != 0) {
        if (GameUI::instance_ != 0) {
            GameUI::instance_->StartCenterMessage(GameUI::NOTICE_TENSION_MAX, 0, mActionCameraChara->GetSkill()->mId);
        }
        NpcManager::instance_->FreezeTask();
        SkillEffectManager::instance_->SetPaused(1);
        mScene->mEventScript->SetTaskPause(1);
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        if (player != 0) {
            if (player->IsHidingAtSide()) {
                player->EndHideSide();
            }
            if (player->GetCrouch()) {
                player->SetCrouch(0);
            }
        }
    }
    mActionCameraRequest = 0;
}

// 0x8036DAA8
bool GameTask::RequestActionCamera(CharaTask* chara) {
    if (mActionCameraRequest != 0 || mActionCameraChara != 0 || mActionCamera.mIsRunning != 0) {
        return false;
    }
    if (mState != STATE_PLAY) {
        return false;
    }
    mActionCameraRequest = chara;
    return true;
}

// 0x8036DAF4
int GameTask::FindHideWall(GameScene::HideWall* wall, const CharaTask* chara, int onlyFront, int pointNo) {
    if (mScene == 0) {
        return 0;
    }
    if (chara->GetHide()) {
        return 0;
    }
    return mScene->FindHideWall(wall, chara, onlyFront, pointNo);
}

// 0x8036DB24
int GameTask::FindNextHideWall(GameScene::HideWall* wall, const CharaTask* chara, int from, int to,
                               const atn::Vector3* move) {
    if (mScene != 0) {
        return mScene->FindNextHideWall(wall, chara, from, to);
    }
    return 0;
}

// 0x8036DB3C
int GameTask::FindHideWay(atn::Vector3* position, int* pointNo, CharaTask* chara) {
    if (mScene == 0) {
        return 0;
    }
    GameScene::HideWall wall;
    if (mScene->FindHideWay(&wall, chara) != 0) {
        *pointNo = wall.mStartNo;
        *position = wall.mStart;
        return 1;
    }
    return 0;
}

// 0x8036DBC0
int GameTask::UseFrontObject(const atn::Vector3& position, const atn::Vector3& direction, CharaTask* chara) {
    if (mScene == 0) {
        return 0;
    }
    if (mScene->StartInteraction(position, direction, chara) != 0) {
        return 1;
    }
    if (chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM) {
        return 0;
    }
    float squareLength = direction.GetSquareLength();
    // Friends slip on the fruit already at a slow movement in one of four frames.
    bool slipsEasily = false;
    if (chara->IsNpc() && (mPlayTime + chara->mUnique) % 4 == 0) {
        slipsEasily = true;
    }
    if (squareLength > (slipsEasily ? 0.1f : 0.7f) && !chara->mInWater) {
        for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0; gimmick = gimmick->mNext) {
            if ((gimmick->mKind == GimmickCommon::KIND_LEMON || gimmick->mKind == GimmickCommon::KIND_BANANA) &&
                !gimmick->IsFreezeTask() && gimmick->IsActive()) {
                atn::Vector3 difference = gimmick->GetPosition() - chara->GetPosition();
                float squareDistance = difference.GetSquareLength();
                difference.Normalize();
                if (squareDistance < 64.0f) {
                    gmk::ScriptParam param;
                    param.mState = 3;
                    param.mChara = chara;
                    gimmick->ScriptTrigger(&param);
                    chara->StartSlip(0);
                    return 1;
                }
            }
        }
    }
    return 0;
}

// 0x8036DDD4
PlayerTask* GameTask::FindFrontFriend() {
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    atn::Vector3 direction = player->GetDirection();
    for (PlayerTask* friendTask = FriendManager::instance_->GetFriendTop(); friendTask != 0;
         friendTask = friendTask->GetNext()) {
        if (friendTask->IsFreezeTask() || friendTask->mDragger != 0 || friendTask->IsCaughtByThread()) {
            continue;
        }
        if (friendTask->IsDead() && !friendTask->IsControlEnd()) {
            continue;
        }
        if (friendTask->GetStatus()->mCondition == 0 &&
            !(friendTask->GetStatus()->mHP / friendTask->GetStatus()->GetMaxHP() < 1.0f) &&
            friendTask->GetStatus()->mLevelOffset >= 0) {
            if (friendTask->IsLookTarget() == 0) {
                continue;
            }
            if (!friendTask->IsLiving()) {
                continue;
            }
        }
        atn::Vector3 difference = friendTask->GetPosition() - player->GetPosition();
        float squareDistance = difference.GetSquareLength();
        difference.Normalize();
        float length = 30.0f;
        if (Config::instance_->GetPlayerConfig().mTouchHelp != 0) {
            length *= 0.667f;
        }
        bool inFront = squareDistance < length * length && difference.Dot(direction) > 0.1f;
        if (inFront) {
            return friendTask;
        }
    }
    return 0;
}

// 0x8036E098
GimmickCommon* GameTask::FindUsableGimmick() const {
    bool isDisabled = mGlobalFlag[GLOBAL_FLAG_WALL_CLING_AND_GIMMICKS_OFF] == 1;
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    atn::Vector3 direction = player->GetDirection();
    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0; gimmick = gimmick->GetNext()) {
        if (gimmick->mHelpAction == GameUI::IconInfo::ICON_TALK &&
            gimmick->CanOperate(player->GetPosition(), direction, isDisabled)) {
            return gimmick;
        }
    }
    return 0;
}

// 0x8036E170
bool GameTask::CanOpenMenu() {
    if (mState != STATE_PLAY && mState != STATE_BATTLE_VIEW) {
        if (mState != STATE_SHOP) {
            return false;
        }
        if (ShopBuySell::instance_ != 0 && ShopBuySell::instance_->mIsActive == 0) {
            return false;
        }
        if (ShopUpGrade::instance_ != 0 && ShopUpGrade::instance_->mIsActive == 0) {
            return false;
        }
        if (ShopColor::instance_ != 0 && ShopColor::instance_->mIsActive == 0) {
            return false;
        }
        if (ShopIdentify::instance_ != 0 && ShopIdentify::instance_->mIsActive == 0) {
            return false;
        }
        if (LibraryTask::instance_ != 0) {
            return false;
        }
    }
    bool fadeEnd = mFadeColor->mActive != 0 ? mFadeColor->mTime > mFadeColor->mStart + mFadeColor->mDuration : true;
    if (!fadeEnd) {
        return false;
    }
    if (mFadeColor != 0 && mFadeColor->mActive != 0 && mFadeColor->IsEnd() == 0) {
        return false;
    }
    if (Event::Manager::s_Instance->IsBlackMaskShown() != 0) {
        return false;
    }
    if (mGlobalFlag[108] != 0 || MP::Manager2::instance_ != 0) {
        return false;
    }
    if (GameUI::instance_->GetMessageWindow() != 0 && GameUI::instance_->GetMessageWindow()->GetState() != 0) {
        return false;
    }
    if (mActionCameraChara != 0 || mActionCameraRequest != 0) {
        return false;
    }
    if (mState != STATE_SHOP) {
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        if (player->IsControlLocked() || mControlLockTime > 0) {
            return false;
        }
        if (player->mMoveSpeed < 0.001f) {
            return false;
        }
        switch (player->GetCtrlMode()) {
            case CharaTask::CONTROL_MODE_PLAYER:
                break;
            case CharaTask::CONTROL_MODE_PROGRAM:
                if (player->GetCtrlModeSub() != CharaTask::CTRL_SUB_ATTACK) {
                    return false;
                }
                break;
            default:
                return false;
        }
    }
    if (mScene != 0 && mScene->mEventScript != 0 && mScene->mEventScript->mEventId > 0) {
        return false;
    }
    if (atn::NandManager::instance_ != 0) {
        int result;
        if (atn::NandManager::instance_->IsProcessing(result)) {
            return false;
        }
    }
    return true;
}

// 0x8036E430
void GameTask::OpenFieldMenu(int page, int pageParam) {
    if (CoopPlayers::IsSecondTurn()) {
        return;
    }
    mFadeCapture->mLayer = atn::RenderManager::LAYER_2D_OBJECT;
    mFadeCapture->CaptureScreen();
    mOpenMenuRequest = 1;
    mMenuPage = page;
    mMenuPageParam = pageParam;
}

// 0x8036E494
void GameTask::OpenCampMenu() {
    mFadeCapture->mTime = 0;
    mFadeCapture->mColorStart = 0xFFFFFFFF;
    mFadeCapture->mColorEnd = 0xFF000000;
    mFadeCapture->mStart = 0;
    mFadeCapture->SetHold(100000);
    mFadeCapture->mDuration = 15;
    mFadeCapture->mDepth = -5.0f;
    mFadeCapture->mActive = 1;
    if (mReplayBuffer != 0) {
        mReplayBuffer->SetPause(1);
        mReplayBuffer->SetDisable(1);
        mReplayReady = 0;
        mReplayReadyTime = 0;
    }
    mPlayersFrameBuffer->Save();

    NewCampTask::OpenOption option;
    if (mMenuPage >= 0) {
        option.mPage = mMenuPage;
    }
    if (mMenuPageParam >= 0) {
        switch (option.mPage) {
            case NewCampTask::PAGE_MAP_SELECT:
                option.mPlaceId = mMenuPageParam;
                break;
            case NewCampTask::PAGE_EQUIP:
                option.mUnk08 = mMenuPageParam;
                break;
            case NewCampTask::PAGE_ITEM:
                option.mUnk10 = mMenuPageParam;
                break;
        }
    }
    PauseGame(STATE_CAMP_MENU);
    if (mCampTask != 0) {
        mCampTask->MeltTask();
        mCampTask->Open(option);
    }
    atn::SoundManager::instance_->mSoundFx2DEnabled = 1;
    atn::AudioDevice::Order()->SetReverbPreset(8);
    EnvSeManager::instance_->SetAreaState(4);
    atn::EffectManager::instance_->SetDisableCallback(1);
}

// 0x8036E624
void GameTask::CloseFieldMenu() {
    if (mReplayBuffer != 0) {
        mReplayBuffer->SetPause(0);
        mReplayBuffer->SetDisable(0);
    }
    mPlayersFrameBuffer->Restore();
    ResumeGame();
    if (mCampTask != 0) {
        mCampTask->FreezeTask();
    }
    atn::SoundManager::instance_->mSoundFx2DEnabled = 0;
    atn::AudioDevice::Order()->SetReverbPreset(atn::AudioDevice::Order()->mLastReverbId);
    EnvSeManager::instance_->SetAreaState(1);
    GameSoundControl::instance_->fn_803CE070();
    atn::EffectManager::instance_->SetDisableCallback(0);
}

// 0x8036E6D4
void GameTask::OpenShop(int shopType, int shopNo, int town) {
    if (instance_ != 0) {
        instance_->SetGlobalFlag(GLOBAL_FLAG_SHOP_OPEN, 1, 0);
    }
    PauseGame(STATE_SHOP);
    switch (shopType) {
        case 0:
            ShopBuySell::CreateInstance(this, shopType, shopNo, town);
            break;
        case 1:
            ShopBuySell::CreateInstance(this, shopType, shopNo, town);
            break;
        case ShopBase::SHOP_TYPE_ONLY_SELL:
            ShopBuySell::CreateInstance(this, ShopBase::SHOP_TYPE_ONLY_SELL, shopNo, town);
            break;
        case ShopBase::SHOP_TYPE_SERVICE:
            if (shopNo == ShopBase::SERVICE_IDENTIFY) {
                ShopIdentify::CreateInstance(this, shopNo, town);
            } else if (shopNo == ShopBase::SERVICE_UPGRADE) {
                ShopUpGrade::CreateInstance(this, shopNo, town, ShopUpGrade::KIND_NORMAL);
            } else if (shopNo == ShopBase::SERVICE_COLOR) {
                ShopColor::CreateInstance(this, shopNo, town);
            } else if (shopNo == ShopBase::SERVICE_UPGRADE_ROTTA) {
                ShopUpGrade::CreateInstance(this, shopNo, town, ShopUpGrade::KIND_ROTTA);
            } else if (shopNo == ShopBase::SERVICE_UPGRADE_WOMEN_DRESS) {
                ShopUpGrade::CreateInstance(this, shopNo, town, ShopUpGrade::KIND_WOMEN_DRESS);
            } else if (shopNo == ShopBase::SERVICE_UPGRADE_MEN_DRESS) {
                ShopUpGrade::CreateInstance(this, shopNo, town, ShopUpGrade::KIND_MEN_DRESS);
            } else {
                ShopIdentify::CreateInstance(this, shopNo, town);
            }
            break;
    }
    if (Event::Manager::s_Instance->IsBlackMaskActive() != 0) {
        Event::Manager::s_Instance->EndBlackMask(1);
    }
}

// 0x8036E89C
void GameTask::CloseShop() {
    if (instance_ != 0) {
        instance_->SetGlobalFlag(GLOBAL_FLAG_SHOP_OPEN, 0, 0);
    }
    ResumeGame();
    if (ShopBuySell::instance_ != 0) {
        ShopBuySell::instance_->DeleteTask();
    }
    if (ShopUpGrade::instance_ != 0) {
        ShopUpGrade::instance_->DeleteTask();
    }
    if (ShopColor::instance_ != 0) {
        ShopColor::instance_->DeleteTask();
    }
    if (ShopIdentify::instance_ != 0) {
        ShopIdentify::instance_->DeleteTask();
    }
}

// 0x8036E92C
void GameTask::OpenSaveLoadMenu(int unused) {
    PauseGame(STATE_SAVE_LOAD);
    MenuSaveTask::SetTask(this);
}

// 0x8036E964
void GameTask::CloseSaveMenu() {
    ResumeGame();
    if (MenuSaveTask::instance_ != 0) {
        MenuSaveTask::instance_->DeleteTask();
    }
}

// 0x8036E994
void GameTask::OpenSelectMember(int placeId, int isGlobalFlag, int flagNo) {
    PauseGame(STATE_SELECT_MEMBER);
    mSelectMember = SelectMember::SetTask(this, placeId, true);
    mSelectFlagType = isGlobalFlag;
    mSelectFlagIndex = flagNo;
}

// 0x8036EA04
void GameTask::OpenLibrary() {
    PauseGame(STATE_SHOP);
    LibraryTask::SetTask(this);
}

// 0x8036EA3C
void GameTask::CloseLibrary() {
    ResumeGame();
    if (LibraryTask::instance_ != 0) {
        LibraryTask::instance_->DeleteTask();
    }
}

// 0x8036EA6C
void GameTask::PauseGame(int state) {
    CoopPlayers::Leave();
    mPrevState = mState;
    mState = state;
    switch (state) {
        case STATE_CAMP_MENU:
            mScene->FreezeTask();
            GetCurrentMap()->FreezeTask();
            BattleTask::instance_->FreezeTask();
            PlayerManager::instance_->FreezeTask();
            EnemyManager::instance_->FreezeTask();
            NpcManager::instance_->FreezeTask();
            ChaseManager::sInstance->FreezeTask();
            AIManager::instance_->FreezeTask();
            GimmickManager::instance_->FreezeTask();
            atn::EffectManager::instance_->FreezeTask();
            MapManager::instance_->SetMapType(MapTask::MAP_TYPE_6);
            GameSoundControl::instance_->FreezeTask();
            GameUI::instance_->FreezeTask();
            if (TacView::instance_ != 0) {
                TacView::instance_->FreezeTask();
            }
            if (ShopBuySell::instance_ != 0) {
                ShopBuySell::instance_->FreezeTask();
            }
            if (ShopUpGrade::instance_ != 0) {
                ShopUpGrade::instance_->FreezeTask();
            }
            if (ShopColor::instance_ != 0) {
                ShopColor::instance_->FreezeTask();
            }
            if (ShopIdentify::instance_ != 0) {
                ShopIdentify::instance_->FreezeTask();
            }
            if (LibraryTask::instance_ != 0) {
                LibraryTask::instance_->FreezeTask();
            }
            SkillEffectManager::instance_->FreezeTask();
            if (Event::Manager::s_Instance != 0) {
                Event::Manager::s_Instance->FreezeTask();
            }
            break;
        case STATE_SHOP:
        case STATE_SAVE_LOAD:
        case STATE_SELECT_MEMBER:
            MapManager::instance_->SetTaskPause(1);
            BattleTask::instance_->SetTaskPause(1);
            PlayerManager::instance_->SetTaskPause(1);
            EnemyManager::instance_->SetTaskPause(1);
            NpcManager::instance_->SetTaskPause(1);
            AIManager::instance_->SetTaskPause(1);
            atn::EffectManager::instance_->SetTaskPause(1);
            EnvSeManager::instance_->SetTaskPause(1);
            mScene->SetTaskPause(1);
            if (Event::Manager::s_Instance != 0) {
                Event::Manager::s_Instance->SetTaskPause(1);
            }
            break;
        case 2:
            PlayerManager::instance_->GetCharaTop()->SetFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
            break;
    }
    if (TownTask::instance_ != 0 && TownTask::instance_->mMiniMap != 0) {
        TownTask::instance_->mMiniMap->FreezeTask();
    }
    MenuCommonTask::instance_->Show();
    MenuCommonTask::instance_->HideWithoutCursor();
    GameUI::instance_->GetMessageWindow()->FreezeTask();
    GameUI::instance_->GetTextMessageWindow()->FreezeTask();
    MarketTask::instance_->FreezeTask();
    GameTimer::instance_->FreezeTask();
    atn::SoundManager::instance_->SetScopeVolume(atn::SoundManager::SCOPE_GAME, 0.2f, 30);
    atn::SoundManager::instance_->mNextScope = atn::SoundManager::SCOPE_MENU;
    atn::SoundManager::instance_->SetPauseCategory(atn::SoundManager::CATEGORY_VOICE, 1, atn::SoundManager::PAUSE_EVENT,
                                                   15);
    if (atn::SoundManager::instance_->GetStreamSoundNum(atn::SoundManager::CATEGORY_BGM, 1) > 0 &&
        GameBgm::instance_ != 0 &&
        GameBgm::instance_->GetNumber() != 0x67) {
        atn::SoundManager::instance_->SetPauseCategory(atn::SoundManager::CATEGORY_ENV, 1,
                                                       atn::SoundManager::PAUSE_EVENT, 15);
    }
}

// 0x8036EE0C
void GameTask::ResumeGame() {
    switch (mState) {
        case STATE_CAMP_MENU:
            mScene->MeltTask();
            GetCurrentMap()->MeltTask();
            BattleTask::instance_->MeltTask();
            PlayerManager::instance_->MeltTask();
            EnemyManager::instance_->MeltTask();
            NpcManager::instance_->MeltTask();
            ChaseManager::sInstance->MeltTask();
            AIManager::instance_->MeltTask();
            GimmickManager::instance_->MeltTask();
            atn::EffectManager::instance_->MeltTask();
            MapManager::instance_->SetMapType(MapTask::MAP_TYPE_WORLD);
            GameSoundControl::instance_->MeltTask();
            GameUI::instance_->MeltTask();
            if (TacView::instance_ != 0) {
                TacView::instance_->MeltTask();
            }
            if (ShopBuySell::instance_ != 0) {
                ShopBuySell::instance_->MeltTask();
            }
            if (ShopUpGrade::instance_ != 0) {
                ShopUpGrade::instance_->MeltTask();
            }
            if (ShopColor::instance_ != 0) {
                ShopColor::instance_->MeltTask();
            }
            if (ShopIdentify::instance_ != 0) {
                ShopIdentify::instance_->MeltTask();
            }
            if (LibraryTask::instance_ != 0) {
                LibraryTask::instance_->MeltTask();
            }
            SkillEffectManager::instance_->MeltTask();
            if (Event::Manager::s_Instance != 0) {
                Event::Manager::s_Instance->MeltTask();
            }
            break;
        case STATE_SHOP:
        case STATE_SAVE_LOAD:
        case STATE_SELECT_MEMBER:
            MapManager::instance_->SetTaskPause(0);
            BattleTask::instance_->SetTaskPause(0);
            PlayerManager::instance_->SetTaskPause(0);
            EnemyManager::instance_->SetTaskPause(0);
            NpcManager::instance_->SetTaskPause(0);
            AIManager::instance_->SetTaskPause(0);
            atn::EffectManager::instance_->SetTaskPause(0);
            EnvSeManager::instance_->SetTaskPause(0);
            mScene->SetTaskPause(0);
            GameUI::instance_->ClearReaction();
            if (Event::Manager::s_Instance != 0) {
                Event::Manager::s_Instance->SetTaskPause(0);
            }
            break;
        case 2:
            PlayerManager::instance_->GetCharaTop()->ClearFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
            break;
    }

    bool stillPaused = mPrevState == STATE_CAMP_MENU || mPrevState == STATE_SHOP || mPrevState == STATE_SAVE_LOAD ||
                       mPrevState == STATE_SELECT_MEMBER || mPrevState == STATE_BATTLE_VIEW;
    if (!stillPaused) {
        MenuCommonTask::instance_->Hide();
        GameTimer::instance_->MeltTask();
    }
    if (!stillPaused) {
        if (TownTask::instance_ != 0 && TownTask::instance_->mMiniMap != 0) {
            TownTask::instance_->mMiniMap->MeltTask();
        }
        GameUI::instance_->GetMessageWindow()->MeltTask();
        GameUI::instance_->GetTextMessageWindow()->MeltTask();
        MarketTask::instance_->MeltTask();
    }
    MenuCommonTask::instance_->HideWithoutCursor();
    if (!(1 <= mPrevState && mPrevState <= STATE_SELECT_MEMBER)) {
        atn::SoundManager::instance_->SetScopeVolume(atn::SoundManager::SCOPE_GAME, 1.0f, 30);
        atn::SoundManager::instance_->mNextScope = atn::SoundManager::SCOPE_GAME;
        atn::SoundManager::instance_->SetPauseCategory(atn::SoundManager::CATEGORY_VOICE, 0,
                                                       atn::SoundManager::PAUSE_EVENT, 15);
        atn::SoundManager::instance_->SetPauseCategory(atn::SoundManager::CATEGORY_ENV, 0,
                                                       atn::SoundManager::PAUSE_EVENT, 15);
        Config::instance_->GetKeyInput().mLocked[CharaPadData::ACTION_LOOK] = true;
        Config::instance_->GetKeyInput().mLocked[CharaPadData::ACTION_GUARD] = true;
    }
    if (mState == STATE_CAMP_MENU &&
        (mPrevState == STATE_SHOP || mPrevState == STATE_SAVE_LOAD || mPrevState == STATE_SELECT_MEMBER)) {
        mState = mPrevState;
        mPrevState = STATE_PLAY;
        if (ShopBuySell::instance_ != 0) {
            ShopBuySell::instance_->RefreshList();
        }
        if (ShopUpGrade::instance_ != 0) {
            ShopUpGrade::instance_->RefreshList();
        }
        if (ShopColor::instance_ != 0) {
            ShopColor::instance_->RefreshList();
        }
        if (ShopIdentify::instance_ != 0) {
            ShopIdentify::instance_->RefreshList();
        }
    } else {
        mState = mPrevState;
    }
}

inline void GameTask::ShowLearnedSkill(PlayerTask* player, int no) {
    Inventory::CharaExpData& info = Inventory::instance_->mLearnResult;
    info.mPlayer = player;
    info.mGrowth = player->GetStatus()->mGrowth;
    info.mGrowth.mLv = 0.0f;
    info.mLevelUpNum = 0;
    info.mBaseExp = 0;
    info.mExp = 0;
    Inventory::instance_->mLearnedSkill = no;
    StartLevelUpView();
    AddSkillTutorials();
}

// 0x8036F268
void GameTask::ChangeMap(int mapType, int mapId, int mapSubId, int pointId, int arg5, GameSaveData* saveData,
                         int fadeLayer, int unused) {
    CoopPlayers::Leave();
    if (saveData == 0) {
        mPlayerStatusSave->Save();
    }
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        int type = db::GetPlayerTypeFromCharaId(player->GetCharaId());
        if (type >= 0 && type <= Inventory::PARTY_MAX - 1) {
            Inventory::instance_->mStatus[type] = player->mStatus;
            Inventory::instance_->GetPlayerStatusInfo(type).SetOwner(0);
            Inventory::instance_->GetPlayerStatusInfo(type).mBuffSPs.clear();
        }
    }
    mNextSceneInfo.mSaveData = saveData;
    if (saveData != 0) {
        mNextSceneInfo.mPlayerStatusSave = 0;
        mNextSceneInfo.mMapType = saveData->mMap.mMapInfo.mType;
        mNextSceneInfo.mMapId = saveData->mMap.mMapInfo.mId;
        mNextSceneInfo.mMapSubId = saveData->mMap.mMapInfo.mSubId;
        mNextSceneInfo.mPointId = -1;
    } else {
        mNextSceneInfo.mPlayerStatusSave = mPlayerStatusSave;
        mNextSceneInfo.mMapType = mapType;
        mNextSceneInfo.mMapId = mapId;
        mNextSceneInfo.mMapSubId = mapSubId;
        mNextSceneInfo.mPointId = pointId;
    }
    if (mScene != 0 && mScene->GetMap() != 0) {
        mNextSceneInfo.mPrevMapType = mScene->GetMap()->GetMapType();
        mNextSceneInfo.mPrevMapId = mScene->GetMap()->GetMapId();
        mNextSceneInfo.mPrevMapSubId = mScene->GetMap()->GetMapSubId();
    } else {
        mNextSceneInfo.mPrevMapType = -1;
        mNextSceneInfo.mPrevMapId = -1;
        mNextSceneInfo.mPrevMapSubId = -1;
    }
    mNextSceneInfo.mUnk24 = arg5;
    mNextSceneInfo.mStep = NextSceneInfo::STEP_START;
    if (mFadeState == FADE_COLOR) {
        mFadeColor->mDepth = -100.1f;
    }
    mFadeCapture->mTime = 0;
    mFadeCapture->mStart = 0;
    mFadeCapture->SetHold(9999999);
    mFadeCapture->mColorStart = 0xFFFFFFFF;
    mFadeCapture->mColorEnd = 0xFF000000;
    mFadeCapture->mLayer = fadeLayer;
    mFadeCapture->mDuration = 30;
    if (mFadeCaptureLayer >= 0) {
        mFadeCapture->mActive = 1;
        mFadeCaptureLayer = -1;
    }
    if (saveData == 0) {
        mUnk5670 = 0;
    }

    int oldMapType = mOption.mMapType;
    int oldMapId = mOption.mMapId;
    mOption.mMapType = mNextSceneInfo.mMapType;
    mOption.mMapId = mNextSceneInfo.mMapId;
    mOption.mMapSubId = mNextSceneInfo.mMapSubId;
    mOption.mPointId = mNextSceneInfo.mPointId;

    mGlobalFlag[GLOBAL_FLAG_WIND_OFF] = 0;
    mGlobalFlag[GLOBAL_FLAG_LEAVE_DUNGEON] = 0;
    mGlobalFlag[GLOBAL_FLAG_CROSSBOW_ANYWHERE] = 0;
    mGlobalFlag[GLOBAL_FLAG_ELZA_WALK_SPEED] = 0;
    mGlobalFlag[GLOBAL_FLAG_GATHERING_FAR] = 0;
    mGlobalFlag[GLOBAL_FLAG_BATTLE_VOICE_OFF] = 0;
    mGlobalFlag[GLOBAL_FLAG_WALL_CLING_AND_GIMMICKS_OFF] = 0;
    mGlobalFlag[GLOBAL_FLAG_BATTLE_BGM] = 0;
    mGlobalFlag[GLOBAL_FLAG_SHOOT_AREA] = 0;
    mGlobalFlag[GLOBAL_FLAG_LOW_HP_EFFECT] = 0;
    mGlobalFlag[GLOBAL_FLAG_ARROW_SET] = 0;
    mGlobalFlag[GLOBAL_FLAG_NO_GAME_OVER] = 0;
    mGlobalFlag[GLOBAL_FLAG_WALL_SLASH_FAR] = 0;
    mGlobalFlag[GLOBAL_FLAG_PLAYER_INFO_MODE] = 0;
    mGlobalFlag[GLOBAL_FLAG_DEFAULT_ARROW] = 0;
    mGlobalFlag[137] = 0;
    mGlobalFlag[GLOBAL_FLAG_SEEK_COLLISION_OFF] = 0;
    mGlobalFlag[GLOBAL_FLAG_WALL_CLING_OFF] = 0;
    mGlobalFlag[GLOBAL_FLAG_FRIENDS_HOLD_BACK] = 0;
    mGlobalFlag[GLOBAL_FLAG_DOPPEL_GANGER_OUTSIDE] = 0;
    mGlobalFlag[GLOBAL_FLAG_CROUCH_OFF] = 0;
    mGlobalFlag[GLOBAL_FLAG_RETRY] = 0;
    mGlobalFlag[GLOBAL_FLAG_ALWAYS_COUNTERED] = 0;
    mGlobalFlag[GLOBAL_FLAG_ZANGURG_CLIFFHANG] = 0;
    mGlobalFlag[GLOBAL_FLAG_WATER_REFLECTION] = 0;
    mGlobalFlag[GLOBAL_FLAG_UPGRADE_DISCOUNT] = 0;
    mGlobalFlag[GLOBAL_FLAG_REVISIT_LEVEL] = 0;
    mGlobalFlag[GLOBAL_FLAG_RETRY_NUM] = 0;
    mGlobalFlag[GLOBAL_FLAG_WALL_SLASH_LOW] = 0;
    mGlobalFlag[GLOBAL_FLAG_YURIS_BIG_BANG] = 0;
    mGlobalFlag[GLOBAL_FLAG_KANAN_SUMMON] = 0;
    mGlobalFlag[GLOBAL_FLAG_KANAN_SUMMON_DONE] = 0;
    mGlobalFlag[GLOBAL_FLAG_VERTICAL_SLICE_EASE] = 0;
    mGlobalFlag[GLOBAL_FLAG_LOOK_WAIT_TYPE] = 0;
    mGlobalFlag[GLOBAL_FLAG_SHOP_OPEN] = 0;
    mGlobalFlag[GLOBAL_FLAG_FIXED_EXP] = 0;
    mGlobalFlag[GLOBAL_FLAG_ZANGURG_DEFEATED] = 0;
    mGlobalFlag[GLOBAL_FLAG_ZANGURG_SWORD_TIME] = 0;
    mGlobalFlag[GLOBAL_FLAG_LAST_DUNGEON_4] = 0;

    if (atn::RenderManager::instance_->GetLayer(atn::RenderManager::LAYER_REFLECT) != 0) {
        atn::RenderManager::instance_->GetLayer(atn::RenderManager::LAYER_REFLECT)->SetEnabled(1);
    }
    if (atn::RenderManager::instance_->GetLayer(atn::RenderManager::LAYER_SHADOW) != 0) {
        atn::RenderManager::instance_->GetLayer(atn::RenderManager::LAYER_SHADOW)->SetEnabled(1);
    }
    atn::RenderConfig::instance_->GetShadowParams().mEnabled = 1;
    atn::RenderConfig::instance_->mDebugParam.mDisableFog = 0;
    mTutorialTaskQueue.clear();
    mTutorialPopupQueue.clear();

    if (oldMapType != mOption.mMapType || oldMapId != mOption.mMapId) {
        UpdateDungeonFinished();
    } else {
        mUnk5698 = 0;
    }
    HomeButtonMenu::instance_->mIsEnabled = 0;
    if (GameVoice::instance_ != 0) {
        GameVoice::instance_->StopAll(60, 0);
        GameVoice::instance_->CancelVoices(0, 0);
    }
    if (GameUI::instance_ != 0 && !GameUI::instance_->IsTownClosed()) {
        GameUI::instance_->ReleaseTownPictures();
    }
    if (mTutorialPopup != 0 && mTutorialPopup->mId == TUTORIAL_AUTO_SAVE) {
        mTutorialPopup->DeleteTask();
        mTutorialPopup = 0;
    }
    if (saveData != 0) {
        if (SongManager::instance_ != 0) {
            SongManager::instance_->SetState(0);
        }
        if (atn::SoundManager::instance_ != 0) {
            atn::SoundManager::instance_->StopOwner(this, 15);
        }
    }

    // Some maps share their music.
    int stop = 1;
    if (oldMapType == MapTask::MAP_TYPE_DUNGEON) {
        switch (oldMapId) {
            case db::DUNGEON_CASTLE_VICTORY:
            case db::DUNGEON_WITCH_CORRIDOR:
                if (mOption.mMapType == MapTask::MAP_TYPE_DUNGEON &&
                    (mOption.mMapId == db::DUNGEON_CASTLE_VICTORY || mOption.mMapId == db::DUNGEON_WITCH_CORRIDOR)) {
                    stop = 0;
                }
                break;
            case db::DUNGEON_CASTLE_BEFORE_WEDDING:
                if (mOption.mMapType == MapTask::MAP_TYPE_DUNGEON &&
                    mOption.mMapId == db::DUNGEON_CASTLE_BEFORE_WEDDING) {
                    stop = 0;
                }
                break;
            case db::DUNGEON_LAST:
                if (mOption.mMapType == MapTask::MAP_TYPE_DUNGEON && mOption.mMapId == db::DUNGEON_LAST) {
                    stop = 0;
                }
                break;
        }
    }
    if (stop && GameBgm::instance_ != 0 && GameBgm::instance_->GetNumber() > 0 &&
        !GameBgm::instance_->IsPaused()) {
        GameBgm::instance_->SetPause(1, atn::SoundManager::PAUSE_SCENE_CHANGE, 45);
    }
}

// 0x8036FB4C
void GameTask::StartWarp(int pointId) {
    CoopPlayers::Leave();
    mState = STATE_WARP;
    mScene->mEventScript->SetTaskPause(1);
    PlayerManager::instance_->SetTaskPause(1);
    EnemyManager::instance_->SetTaskPause(1);
    NpcManager::instance_->SetTaskPause(1);
    AIManager::instance_->SetTaskPause(1);
    atn::EffectManager::instance_->SetTaskPause(1);
    mWarpFrame = 0;
    mFadeCapture->mTime = 0;
    mFadeCapture->SetHold(9999999);
    mFadeCapture->mColorStart = 0xFFFFFFFF;
    mFadeCapture->mColorEnd = 0xFF000000;
    mFadeCapture->mLayer = atn::RenderManager::LAYER_2D_OBJECT;
    mFadeCapture->mDuration = 30;
    if (mFadeCaptureLayer >= 0) {
        mFadeCapture->mActive = 1;
        mFadeCaptureLayer = -1;
    }
    GameUI::instance_->HidePlaceName();
    mWarpPointId = pointId;
    HomeButtonMenu::instance_->mIsEnabled = 0;
}

// 0x8036FC58
void GameTask::EndWarp() {
    mState = STATE_PLAY;
    mScene->mEventScript->SetTaskPause(0);
    PlayerManager::instance_->SetTaskPause(0);
    EnemyManager::instance_->SetTaskPause(0);
    NpcManager::instance_->SetTaskPause(0);
    AIManager::instance_->SetTaskPause(0);
    atn::EffectManager::instance_->SetTaskPause(0);
    mFadeCapture->mTime = 0;
    mFadeCapture->SetHold(0);
    mFadeCapture->mColorStart = 0xFF000000;
    mFadeCapture->mColorEnd = 0;
    mFadeCapture->mLayer = atn::RenderManager::LAYER_2D_OBJECT;
    mFadeCapture->mDuration = 30;
    if (mFadeCaptureLayer >= 0) {
        mFadeCapture->mActive = 1;
        mFadeCaptureLayer = -1;
    }
    mCamera.StopEffects();
    HomeButtonMenu::instance_->mIsEnabled = 1;
}

// 0x8036FD4C
bool GameTask::IsLoadingNextScene() {
    bool loading = false;
    if (!mNextSceneInfo.mScene->IsQueriedTask()) {
        loading = true;
    }
    if (!PlayerManager::instance_->IsChildTaskAllQueried()) {
        loading = true;
    }
    if (!EnemyManager::instance_->IsChildTaskAllQueried()) {
        loading = true;
    }
    if (!NpcManager::instance_->IsChildTaskAllQueried()) {
        loading = true;
    }
    if (BattleTask::instance_->IsLoadingBattleResource() != 0) {
        loading = true;
    }
    if (GameUI::instance_->IsLoadingLayouts() != 0) {
        loading = true;
    }
    if (!PopupTask::instance_->IsChildTaskAllQueried()) {
        loading = true;
    }
    if (!BattleResult::instance_->IsChildTaskAllQueried()) {
        loading = true;
    }
    if (atn::Font::instance_->IsLoading() != 0) {
        loading = true;
    }
    if (mFadeCapture->mTime < mFadeCapture->mStart + mFadeCapture->mDuration) {
        loading = true;
    } else if (loading) {
        atn::Loader::sInstance->SetNowLoading(1);
    }
    return loading;
}

// 0x8036FE74
void GameTask::GetStartPosition(atn::Vector3& position, atn::Vector3& rotation) {
    position = atn::constant::VEC3_ZERO;
    rotation = atn::constant::VEC3_ZERO;
    if (mNextSceneInfo.mSaveData != 0) {
        const GameSaveData* saveData = mNextSceneInfo.mSaveData;
        position = saveData->mPlayerInfo.mPlayers[0].mPosition;
        rotation = saveData->mPlayerInfo.mPlayers[0].mRotation;
    } else if (mNextSceneInfo.mScene != 0) {
        const GameScene* scene = mNextSceneInfo.mScene;
        const gs::WarpPoint* point = scene->FindPoint(mNextSceneInfo.mPointId);
        if (point == 0) {
            point = scene->FindDefaultPoint();
        }
        if (point != 0) {
            position = point->mPosition;
            rotation.y = point->mRotationY;
        }
    } else if (mOption.mSaveData != 0) {
        const GameSaveData* saveData = mOption.mSaveData;
        position = saveData->mPlayerInfo.mPlayers[0].mPosition;
        rotation = saveData->mPlayerInfo.mPlayers[0].mRotation;
    } else if (mScene != 0) {
        const GameScene* scene = mScene;
        const gs::WarpPoint* point = scene->FindPoint(mOption.mPointId);
        if (point == 0) {
            point = scene->FindDefaultPoint();
        }
        if (point != 0) {
            position = point->mPosition;
            rotation.y = point->mRotationY;
        }
    }
}

// 0x80370094
void GameTask::SetChapterNo(int no) {
    if (atn::ErrorMessage::instance_ != 0) {
        char text[0x100];
        if (mChapterNo > no) {
            memset(text, 0, sizeof(text));
            sprintf(text, "[WARNING] rollback chapter %d -> %d\n", mChapterNo, no);
            atn::ErrorMessage::instance_->AddError(text);
        }
        // BUG: this tests the old number, the message shows the new one.
        if (mChapterNo < 0 || 999999 < mChapterNo) {
            memset(text, 0, sizeof(text));
            sprintf(text, "[WARNING] chapter is out of range %d\n", no);
            atn::ErrorMessage::instance_->AddError(text);
        }
    }
    mChapterNo = no;
}

// 0x80370174
int GameTask::GetGlobalFlag(int index) const {
    if (index < 0 || index > GLOBAL_FLAG_LAST) {
        if (atn::ErrorMessage::instance_ != 0) {
            char text[0x100];
            sprintf(text, "GetGlobalFlag:Index Out Of Bounds! %d", index);
            atn::ErrorMessage::instance_->AddError(text);
        }
        return 0;
    }
    return mGlobalFlag[index];
}

// 0x803701E0, name descriptive: a skill of a player is on or off, also in the Inventory.
static void EnablePlayerSkill(PlayerTask* player, int no, int enable) {
    if (player == 0) {
        return;
    }
    int type = db::GetPlayerTypeFromCharaId(player->GetCharaId());
    if (!(0 <= type && type < Inventory::PARTY_MAX)) {
        return;
    }
    CharaGrowth& skills = Inventory::instance_->GetPlayerStatusInfo(type).mGrowth;
    if (enable) {
        skills.LearnSkill(no);
        if (BattleTask::instance_ != 0) {
            BattleTask::instance_->AddLogEvent(BattleTask::LOG_EVENT_LEARN_SKILL, player, no, 0);
        }
    } else {
        skills.ForgetSkill(no);
    }
    if (player != 0) {
        if (skills.IsLearnedSkill(no)) {
            player->GetStatus()->mGrowth.LearnSkill(no);
        } else {
            player->GetStatus()->mGrowth.ForgetSkill(no);
        }
    }
}

// 0x80370320
void GameTask::SetGlobalFlag(int index, int value, int skipEffects) {
    if (index < 0 || index > GLOBAL_FLAG_LAST) {
        if (atn::ErrorMessage::instance_ != 0) {
            char text[0x100];
            sprintf(text, "SetGlobalFlag:Index Out Of Bounds! %d", index);
            atn::ErrorMessage::instance_->AddError(text);
        }
        return;
    }
    if (index == 0) {
        return;
    }
    if (mGlobalFlag[GLOBAL_FLAG_SECOND_PLAYTHROUGH] > 0 &&
        (index == GLOBAL_FLAG_COMMAND_MODE_OFF || index == GLOBAL_FLAG_GATHERING_BURST_OFF ||
         index == GLOBAL_FLAG_GUARD_COUNTER_OFF || index == GLOBAL_FLAG_WIND_OFF || index == GLOBAL_FLAG_CROUCH_OFF ||
         index == GLOBAL_FLAG_GATHERING_OFF)) {
        return;
    }
    if (Config::instance_->mIsDemo != 0 && (index == GLOBAL_FLAG_GUARD_COUNTER_OFF || index == GLOBAL_FLAG_WIND_OFF)) {
        return;
    }
    int oldValue = mGlobalFlag[index];
    mGlobalFlag[index] = value;
    if (mScene != 0 && mScene->mEventScript != 0) {
        mScene->mEventScript->WriteFlagLog(1, index, oldValue, value);
    }
    if (skipEffects != 0) {
        return;
    }

    if (oldValue != value && Inventory::instance_ != 0 && PlayerManager::instance_ != 0) {
        PlayerTask* player = PlayerManager::instance_->GetFirstPlayer();
        if (index == GLOBAL_FLAG_GATHERING_OFF) {
            EnablePlayerSkill(player, db::SKILL_GROWTH_GATHERING, value == 0);
            EnablePlayerSkill(player, db::SKILL_GROWTH_CURE, value == 0);
        }
        if (index == GLOBAL_FLAG_COMMAND_MODE_OFF) {
            EnablePlayerSkill(player, db::SKILL_GROWTH_COMMAND_MODE, value == 0);
            if (player != 0 && player->GetStatus()->mGrowth.IsLearnedSkill(db::SKILL_GROWTH_COMMAND_MODE)) {
                ShowLearnedSkill(player, db::SKILL_GROWTH_COMMAND_MODE);
            }
        }
        if (index == GLOBAL_FLAG_GATHERING_BURST_OFF) {
            EnablePlayerSkill(player, db::SKILL_GROWTH_GATHERING_BURST_1, value == 0);
            if (player != 0 && player->GetStatus()->mGrowth.IsLearnedSkill(db::SKILL_GROWTH_GATHERING_BURST_1)) {
                ShowLearnedSkill(player, db::SKILL_GROWTH_GATHERING_BURST_1);
            }
        }
        if (index == GLOBAL_FLAG_GUARD_COUNTER_OFF) {
            EnablePlayerSkill(player, db::SKILL_GROWTH_GUARD_COUNTER, value == 0);
            if (player != 0 && player->GetStatus()->mGrowth.IsLearnedSkill(db::SKILL_GROWTH_GUARD_COUNTER)) {
                ShowLearnedSkill(player, db::SKILL_GROWTH_GUARD_COUNTER);
            }
        }
    }

    // Tutorials are the flags from 140 to 350 and from 430 to 480.
    if (((index >= 140 && index <= 350) || (index >= 430 && index <= 480)) && oldValue != value && value != 0) {
        const db::TutorialInfo* param = db::GetTutorialInfo(index);
        if (param != 0 && (SetConfig::instance_->GetEventUI().mShowTutorial != 0 || index == TUTORIAL_CLEAR_DATA) &&
            (mGlobalFlag[GLOBAL_FLAG_SECOND_PLAYTHROUGH] == 0 || index == TUTORIAL_OUTSIDER_PARTICLE ||
             index == TUTORIAL_SECOND_PLAYTHROUGH)) {
            if (param->mIsPopup != 0) {
                StartTutorial(index);
            } else {
                if (!mTutorialTaskQueue.full()) {
                    mTutorialTaskQueue.push_back(index);
                }
                GameUI::instance_->ShowNewMap(1, index);
            }
        }
    }
    if (index == GLOBAL_FLAG_SHOW_GATHERING && value != 0) {
        GameUI::instance_->ShowNewMapGathering(1, -1);
    }
    if (index == GLOBAL_FLAG_DEFAULT_ARROW && value != 0) {
        CrossbowMenuTask::instance_->ResetCursor();
    }
    if (index == GLOBAL_FLAG_CROSSBOW_ANYWHERE && value == 0 && oldValue != 0) {
        PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
        if (player != 0) {
            mGlobalFlag[index] = oldValue;
            if (player->IsHidingAtSide()) {
                player->EndHideSide();
            }
            if (player->GetCrouch()) {
                player->SetCrouch(0);
            }
            mGlobalFlag[index] = value;
        }
    }
}

// 0x80370A78
int GameTask::GetLocalFlag(int index) const {
    if (index < 0 || index > LOCAL_FLAG_LAST) {
        if (atn::ErrorMessage::instance_ != 0) {
            char text[0x100];
            sprintf(text, "GetLocalFlag:Index Out Of Bounds! %d", index);
            atn::ErrorMessage::instance_->AddError(text);
        }
        return 0;
    }
    return mLocalFlag[index];
}

// 0x80370AE4
void GameTask::SetLocalFlag(int index, int value) {
    if (index < 0 || index > LOCAL_FLAG_LAST) {
        if (atn::ErrorMessage::instance_ != 0) {
            char text[0x100];
            sprintf(text, "SetLocalFlag:Index Out Of Bounds! %d", index);
            atn::ErrorMessage::instance_->AddError(text);
        }
    } else {
        int oldValue = mLocalFlag[index];
        mLocalFlag[index] = value;
        if (mScene != 0 && mScene->mEventScript != 0) {
            mScene->mEventScript->WriteFlagLog(0, index, oldValue, value);
        }
    }
}

// 0x80370B78
void GameTask::StartFadeColor(int color, int duration, int start, float depth) {
    mFadeState = FADE_COLOR;
    mFadeColor->mTime = 1;
    mFadeColor->mColorStart = color & 0xFFFFFF;
    mFadeColor->mColorEnd = color;
    mFadeColor->mStart = start;
    mFadeColor->SetHold(999999999);
    mFadeColor->mDuration = duration;
    mFadeColor->mDepth = depth;
    mFadeColor->mActive = 1;
}

// 0x80370BD0
void GameTask::StartFadeIn(int duration, int start, float depth) {
    unsigned int colorStart = GetFadeColor()->mColorEnd;
    unsigned int colorEnd = colorStart & 0xFFFFFF;
    mFadeState = FADE_IN;
    GetFadeColor()->mTime = 1;
    GetFadeColor()->mColorStart = colorStart;
    GetFadeColor()->mColorEnd = colorEnd;
    GetFadeColor()->mStart = start;
    GetFadeColor()->SetHold(0);
    GetFadeColor()->mDuration = duration;
    GetFadeColor()->mDepth = depth;
    GetFadeColor()->mActive = 1;
}

// 0x80370C2C
bool GameTask::IsFadeFinished() const {
    if (mFadeColor->mActive != 0) {
        return mFadeColor->mTime > mFadeColor->mStart + mFadeColor->mDuration;
    }
    return true;
}

// 0x80370C6C
void GameTask::RequestGameOver() {
    if (mScene->GetMap()->GetMapType() == MapTask::MAP_TYPE_MP_COOP ||
        mScene->GetMap()->GetMapType() == MapTask::MAP_TYPE_MP_PVP) {
        return;
    }
    mFadeCapture->mLayer = atn::RenderManager::LAYER_2D_OBJECT;
    mFadeCapture->CaptureScreen();
    mGameOverRequest = 1;
}

// 0x80370CD0
void GameTask::StartGameOver() {
    CoopPlayers::Leave();
    if (GameBgm::instance_ != 0) {
        GameBgm::instance_->ChangeBgm(0, 0.0f, 30, 1, 0);
    }
    if (TownTask::instance_ != 0 && TownTask::instance_->mMiniMap != 0) {
        TownTask::instance_->mMiniMap->FreezeTask();
    }
    if (GameVoice::instance_ != 0 && mBattleState == BATTLE_RUNNING && PlayerManager::instance_ != 0) {
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        if (player != 0 && db::GetPlayerTypeFromCharaId(player->GetCharaId()) == db::PLAYER_TYPE_ELZA &&
            player->IsDead()) {
            GameVoice::instance_->PlayBattleVoice(0, db::VoiceTable::VOICE_GAME_OVER_1, 0, 1.0f, 10.0f);
        }
    }
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        player->GetAIData()->mBattleMode = 0;
    }
    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
        enemy->GetAIData()->mBattleMode = 0;
    }
    if (mState == STATE_EVENT) {
        Event::Manager::s_Instance->FreezeTask();
        Event::Manager::s_Instance->EndBlackMask(1);
        Event::Manager::s_Instance->DeleteSequences();
    }
    GameUI::instance_->FreezeTask();
    GameUI::instance_->GetMessageWindow()->Close(1);
    GameUI::instance_->GetMessageWindow()->CloseChoice();
    GameUI::instance_->GetTextMessageWindow()->Close(1);
    BattleTask::instance_->FreezeTask();
    AIManager::instance_->FreezeTask();
    PlayerManager::instance_->SetTaskPause(1);
    EnemyManager::instance_->SetTaskPause(1);
    NpcManager::instance_->SetTaskPause(1);
    SkillEffectManager::instance_->FreezeTask();
    if (mScene != 0) {
        mScene->FreezeTask();
    }
    if (mTutorialPopup != 0) {
        mTutorialPopup->DeleteTask();
        mTutorialPopup = 0;
    }
    mTutorialTaskQueue.clear();
    mTutorialPopupQueue.clear();
    int menuKind = 0;
    if (mGlobalFlag[211] != 0) {
        menuKind = 1;
    }
    GameOverTask::SetTask(this, menuKind);

    StartFadeCapture(0xFFFFFFFF, 0x00FFFFFF, 2, 0, 30);
    mFadeCapture->mDepth = -5.0f;
    mState = STATE_GAME_OVER;
}

// 0x80370F8C
void GameTask::ContinueGame(int retry, GameSaveData* saveData, int noMapChange) {
    if (retry) {
        mRetryCount = mGlobalFlag[GLOBAL_FLAG_RETRY_NUM] + 1;
    }
    if (TownTask::instance_ != 0 && TownTask::instance_->mMiniMap != 0) {
        TownTask::instance_->mMiniMap->MeltTask();
    }
    GameUI::instance_->MeltTask();
    BattleTask::instance_->MeltTask();
    AIManager::instance_->MeltTask();
    PlayerManager::instance_->SetTaskPause(1);
    EnemyManager::instance_->SetTaskPause(1);
    NpcManager::instance_->SetTaskPause(1);
    SkillEffectManager::instance_->MeltTask();
    GameUI::instance_->GetMessageWindow()->Close(1);
    GameUI::instance_->GetTextMessageWindow()->Close(1);
    if (TacView::instance_ != 0 && TacView::instance_->IsOpen() != 0) {
        TacView::instance_->Close();
        instance_->CloseBattleView();
    }
    Event::Manager::s_Instance->MeltTask();
    GameBgm::instance_->ChangeBgm(0, 1.0f, 60, 1, 0);
    if (noMapChange == 0) {
        if (saveData != 0) {
            instance_->ChangeMap(0, 0, 0, 0, 1, saveData, 18, 0);
        } else {
            instance_->ChangeMap(0, 0, 0, 0, 1, mSaveBuffer->GetGameSaveData(), 18, 0);
        }
    } else if (mScene != 0) {
        mScene->MeltTask();
    }
}

// 0x80371164
void GameTask::ReturnToTown() {
    int id;
    if (201000 <= mChapterNo && mChapterNo < 205000) {
        id = db::PLACE_GURG_SHIP;
    } else if (205000 <= mChapterNo && mChapterNo < 301000) {
        id = 408;
    } else {
        id = db::PLACE_ARIEL_TAVERN;
    }
    bool isTrials = false;
    if (GetCurrentMap() != 0) {
        int mapType = GetCurrentMap()->GetMapType();
        int mapId = GetCurrentMap()->GetMapId();
        if (mapType == MapTask::MAP_TYPE_DUNGEON &&
            (mapId == db::DUNGEON_TRIALS || mapId == db::DUNGEON_DARK_CORRIDOR)) {
            id = db::PLACE_LIVING_AREA;
            isTrials = true;
        }
    }
    const db::MapLinkJump* entry = GetMapLinkJump(id, mChapterNo, instance_->mGlobalFlag[GLOBAL_FLAG_MAP_LINK_STATE]);
    if (entry != 0) {
        mIsTownReturn = 1;
        ChangeMap(entry->mMapType, entry->mMapNo, entry->mSubNo, isTrials ? 200 : entry->mPoint, 1, 0, 18, 0);
    }
}

// 0x803712BC
void GameTask::ReturnToTitle() {
    atn::FadeColor* fade = atn::FadeColor::SetTask(mParent, 5, 0xFF000000, 0xFF000000);
    fade->mActive = 1;
    fade->mDeleteAtEnd = 1;
    Sequence::Order()->SetNextSequence("Title");
    DeleteTask();
}

// 0x80371320
void GameTask::SetGamePausePlayer(PlayerTask* player) {
    if (mGamePauseTask != 0) {
        mGamePauseTask->mPlayer = player;
    }
}

// 0x80371334
void GameTask::StartEvent() {
    CoopPlayers::Leave();
    mState = STATE_EVENT;
    GameUI::instance_->GetMessageWindow()->Close(1);
    GameUI::instance_->GetTextMessageWindow()->Close(1);
    if (TownTask::instance_ != 0 && TownTask::instance_->mMiniMap != 0) {
        TownTask::instance_->mMiniMap->FreezeTask();
    }
    if (mReplayBuffer != 0) {
        mReplayBuffer->SetPause(1);
        mReplayBuffer->ClearFrames();
        mReplayReady = 0;
        mReplayReadyTime = 0;
    }
    mEventFrame = 0;
    mEventSkipTime = 0;
    mEventDelay = 0.0f;
    mEventSkipRequest = 0;
    MenuCommonTask::instance_->Show();
    BattleTask::instance_->fn_80371664();
    PopupTask::instance_->ClearTexts();
    if (mTutorialPopup != 0) {
        mTutorialPopup->DeleteTask();
        mTutorialPopup = 0;
    }
    SkillEffectManager::instance_->FreezeTask();
    gmk::ItemSlot::FreezeLayouts();
    BattleResult::instance_->Hide();

    atn::RenderConfig::DamageEffect param = atn::RenderConfig::Order()->GetDamage();
    param.mEnabled = 0;
    atn::RenderConfig::Order()->SetDamage(param);
    atn::RenderConfig::Dof render = atn::RenderConfig::instance_->GetDof();
    render.mNearEnd = GetCurrentMap()->mNearEnd;
    atn::RenderConfig::instance_->SetDof(render);

    if (GameVoice::instance_ != 0) {
        GameVoice::instance_->CancelVoices(0, 0);
        GameVoice::instance_->RemoveChara(0);
    }
    if (PlayerManager::instance_ != 0) {
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        if (player != 0 && player->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
            player->GetCtrlModeSub() == CharaTask::CTRL_SUB_CHARGE) {
            player->ClearChant();
            player->ResetControl(0, 0, 0);
            mCamera.SetMode(mCamera.mMapMode);
        }
    }
    HomeButtonMenu::instance_->mIsEnabled = 0;
    atn::Pad::instance_->SetAutoSleepTime(10);
    VISetTimeToDimming(1);
    ClearEventTime();
}

// 0x80371674
void GameTask::EndEvent() {
    mState = STATE_PLAY;
    if (TownTask::instance_ != 0 && TownTask::instance_->mMiniMap != 0) {
        TownTask::instance_->mMiniMap->MeltTask();
    }
    if (mReplayBuffer != 0) {
        mReplayBuffer->SetPause(0);
        mReplayBuffer->SetDisable(0);
    }
    mEventFrame = 0;
    mEventSkipTime = 0;
    MenuCommonTask::instance_->Hide();
    mCamera.SetShake(0, 0.0f, 0.0f);
    mChargeEnabled = 0;
    SkillEffectManager::instance_->MeltTask();
    gmk::ItemSlot::MeltLayouts();
    if (GameVoice::instance_ != 0) {
        GameVoice::instance_->CancelVoices(0, 0);
    }
    HomeButtonMenu::instance_->mIsEnabled = 1;
    atn::Pad::instance_->SetAutoSleepTime(5);
    VISetTimeToDimming(0);
}

// 0x8037177C
void GameTask::ClearEventTime() {
    mEventTimeStarted = 0;
    mEventTime = 0;
}

// 0x80371790
void GameTask::StartLevelUpView() {
    CoopPlayers::Leave();
    const atn::static_vector<Inventory::CharaExpData, 8>& levelUps = Inventory::instance_->mMemberExps;
    int count = 0;
    CharaTask* first = 0;
    mActionCamera.ClearCharas();

    atn::static_vector<Inventory::CharaExpData, 8> members;
    for (unsigned int i = 0; i < levelUps.size(); i++) {
        members.push_back(levelUps[i]);
    }
    if (Inventory::instance_->GetLearnResult().mPlayer != 0) {
        members.push_back(Inventory::instance_->GetLearnResult());
    }
    if (mReplayBuffer != 0) {
        mReplayBuffer->SetPause(1);
        mReplayBuffer->ClearFrames();
        mReplayReady = 0;
        mReplayReadyTime = 0;
    }
    if (Config::instance_->mLevelUpViewType != 1) {
        mPlayersFrameBuffer->Save();
    }

    for (unsigned int i = 0; i < members.size(); i++) {
        const Inventory::CharaExpData& member = members[i];
        if (member.mLevelUpNum > 0 || member.mPlayer == Inventory::instance_->GetLearnResult().mPlayer) {
            CharaTask* chara = member.mPlayer;
            if (chara->IsRunning()) {
                if (first == 0) {
                    first = chara;
                }
                if (Config::instance_->mLevelUpViewType == 1) {
                    mActionCamera.AddChara(chara, chara->GetPosition(), chara->GetRotation(), 0);
                } else {
                    int no = mScene->FindMovePoint(chara->GetPosition(), chara->GetColliMask(), 0, 0, 8.0f, 1);
                    atn::Vector3 position = mScene->GetMovePointByNo(no)->GetPosition();
                    atn::Vector3 rotation = chara->GetRotation();
                    for (int j = 0; j < 4; j++) {
                        atn::Vector3 start = position;
                        start.y += 5.0f;
                        atn::Vector3 direction(0.0f, 0.0f, 1.0f);
                        direction.Transform(atn::RotMatrixY(rotation.y));
                        if (atn::ColliList::GetInstance()->FindSegmentHit(0, start, start + direction * 20.0f,
                                                                          atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                                          atn::ColliList::QUERY_NO_CHARA, 0, 0) == 0) {
                            break;
                        }
                        rotation.y = atn::NormalizeAngle(rotation.y + (float)M_PI / 2);
                    }

                    bool learned = false;
                    if (chara->GetCharaId() == db::CHARA_ID_ELZA) {
                        int playerType = db::GetPlayerTypeFromCharaId(chara->GetCharaId());
                        for (int j = 1; j <= member.mLevelUpNum; j++) {
                            const PlayerSkillParam* param =
                                GetPlayerSkillParam(playerType, chara->GetStatus()->mNakedParam.mLv - j);
                            if (param != 0) {
                                for (int k = 0; k < 128; k++) {
                                    if (param->mLearned[k] == 0 && chara->GetStatus()->IsLearnedSkill(k, 0)) {
                                        learned = true;
                                        break;
                                    }
                                }
                            }
                            if (learned) {
                                break;
                            }
                        }
                    }
                    int playerType = db::GetPlayerTypeFromCharaId(chara->GetCharaId());
                    int learnedNum = 0;
                    const PlayerSkillParam* param =
                        // BUG: this should be member; levelUps has no element for GetLearnResult().
                        GetPlayerSkillParam(playerType, chara->GetStatus()->mNakedParam.mLv - levelUps[i].mLevelUpNum);
                    if (param != 0) {
                        for (int k = 0; k < 128; k++) {
                            if (param->mLearned[k] == 0 && chara->GetStatus()->IsLearnedSkill(k, 0)) {
                                learnedNum++;
                            }
                        }
                    }
                    if (Inventory::instance_->mLearnedSkill > 0) {
                        learned = true;
                        learnedNum++;
                    }

                    chara->ChangeArms(0, 1, 0);
                    if (learned) {
                        chara->GetModel()->SetMotion(0, MOTION_ID::CH_ASS18, 1.0f, 0, 1, 0.1f, 1);
                    } else if (chara->GetParam()->mJobType == CharaParam::JOB_TYPE_DOUBLE_SWORD) {
                        chara->GetModel()->SetMotion(0, MOTION_ID::CH_WTT00, 1.0f, 1, 0, 0.1f, 1);
                    } else if (chara->GetCharaId() == db::CHARA_ID_ELZA) {
                        chara->GetModel()->SetMotion(0, MOTION_ID::CH_WTS00_02, 1.0f, 1, 0, 0.1f, 1);
                    } else {
                        chara->GetModel()->SetMotion(0, MOTION_ID::CH_WTS00, 1.0f, 1, 0, 0.1f, 1);
                    }
                    chara->GetModel()->SetActiveSetNum(1);
                    chara->GetModel()->SetMotionWeight(0, 1.0f);
                    chara->GetModel()->SetMotionSpeed(0, 1.0f);

                    atn::Matrix3x4 matrix = atn::TransMatrix(position);
                    matrix.RotateYXZ(rotation);
                    matrix.Scale(chara->GetScale());
                    chara->GetModel()->SetMatrix(matrix);
                    chara->GetModel()->UpdateMotion(1);
                    chara->GetModel()->CalcMatrixStack(0);
                    chara->UpdateEquipModels(10.0f);
                    chara->GetModel()->SetMotionFrame(0, 0.0f);
                    mActionCamera.AddChara(chara, position, rotation, learnedNum);
                }
                count++;
            }
        }
    }

    mActionCamera.SetAnimations(mBattleCameraFile.GetXsca(), 0);
    if (count <= 0) {
        Inventory::instance_->ClearMemberExps();
        return;
    }
    mActionCamera.SetTarget(GameActionCamera::TYPE_RESULT, first, atn::Vector3(0.0f, 0.0f, 0.0f));
    mActionCamera.Start(0);
    mActionCamera.Update();
    mState = STATE_LEARN_RESULT;
    GameUI::instance_->GetMessageWindow()->Close(1);
    GameUI::instance_->GetTextMessageWindow()->Close(1);
    MenuCommonTask::instance_->Show();
    BattleTask::instance_->fn_80371664();
    PopupTask::instance_->ClearTexts();
    atn::RenderConfig::DamageEffect param = atn::RenderConfig::instance_->GetDamage();
    param.mEnabled = 0;
    atn::RenderConfig::instance_->SetDamage(param);
    if (Config::instance_->mLevelUpViewType == 1) {
        PlayerManager::instance_->SetTaskPause(1);
    } else {
        PlayerManager::instance_->FreezeTask();
    }
    FriendManager::instance_->SetTaskPause(1);
    EnemyManager::instance_->FreezeTask();
    mScene->SetTaskPause(1);
}

// 0x803727DC
void GameTask::EndLevelUpView() {
    mState = STATE_PLAY;
    if (mReplayBuffer != 0) {
        mReplayBuffer->SetPause(0);
        mReplayBuffer->SetDisable(0);
    }
    if (Config::instance_->mLevelUpViewType != 1) {
        mPlayersFrameBuffer->Restore();
    }
    StopMotionBlur();
    if (Config::instance_->mLevelUpViewType == 1) {
        PlayerManager::instance_->SetTaskPause(0);
    } else {
        PlayerManager::instance_->MeltTask();
    }
    FriendManager::instance_->SetTaskPause(0);
    EnemyManager::instance_->MeltTask();
    mScene->SetTaskPause(0);
    MenuCommonTask::instance_->Hide();
    Inventory::instance_->ClearMemberExps();
    if (Inventory::instance_->mLearnResult.mPlayer != 0) {
        Inventory::instance_->mLearnResult.mPlayer = 0;
        Inventory::instance_->mLearnedSkill = 0;
    }
    if (GameUI::instance_->mNewMapType == GameUI::NEW_MAP_TUTORIAL && mGlobalFlag[207] != 0) {
        mCamera.Update();
        if (!mTutorialTaskQueue.empty()) {
            StartTutorial(mTutorialTaskQueue.front());
            mTutorialTaskQueue.pop_front();
        }
        GameUI::instance_->HideNewMap();
    }
}

// 0x803729B4
void GameTask::StartMpResultCamera(CharaTask* chara) {
    if (chara == 0) {
        return;
    }
    BattleTask::Order()->ClearBullets();
    SkillEffectManager::GetInstance()->FinishAll(0);
    atn::EffectManager::GetInstance()->SetTaskPause(1);
    atn::EffectManager::GetInstance()->SetStopInfoUpdate(1);
    atn::EffectManager::GetInstance()->KillKind(atn::eff::NB_EMIT::KIND_NONE);
    atn::EffectManager::GetInstance()->KillKind(atn::eff::NB_EMIT::KIND_CHARA);
    atn::EffectManager::GetInstance()->KillKind(atn::eff::NB_EMIT::KIND_BULLET);
    atn::EffectManager::GetInstance()->KillKind(atn::eff::NB_EMIT::KIND_SKILL);

    const gs::WarpPoint* point = mScene->FindPoint(99991);
    atn::Vector3 position(point != 0 ? point->mPosition : chara->GetPosition());
    atn::Vector3 rotation;
    if (point != 0) {
        rotation.Set(0.0f, point->mRotationY, 0.0f);
    } else {
        rotation = chara->GetRotation();
        for (int i = 0; i < 4; i++) {
            atn::Vector3 start(position);
            start.y += 5.0f;
            atn::Vector3 direction(0.0f, 0.0f, 1.0f);
            direction.Transform(atn::RotMatrixY(rotation.y));
            atn::Vector3 end = start + direction * 20.0f;
            if (atn::ColliList::GetInstance()->FindSegmentHit(0, start, end,
                                                              atn::ColliAttribute::FLAG_PASS_CAMERA |
                                                              atn::ColliList::QUERY_NO_CHARA, 0, 0) == 0) {
                break;
            }
            rotation.y = atn::NormalizeAngle((float)M_PI / 2 + rotation.y);
        }
    }

    std::vector<CharaTask*> charas;
    atn::static_vector<MP::PlayerInfo, 8>& players = MP::Manager2::Instance()->GetResult()->mPlayers;
    for (unsigned int i = 0; i < players.size(); i++) {
        if (players[i].mChara != 0) {
            charas.push_back(players[i].mChara);
        }
    }

    mActionCamera.ClearCharas();
    for (unsigned int i = 0; i < charas.size(); i++) {
        CharaTask* member = charas[i];
        member->GetStatus()->ResetHpMp();
        member->ClearBufferedSkills();
        if (member->GetHide()) {
            member->EndHide();
        }
        if (member->GetCrouch()) {
            member->SetCrouch(0);
        }
        if (member->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM && member->GetControl() != 0) {
            member->GetControl()->StopSound();
        }
        member->GetSightControl().ClearTarget(1.0f);
        member->GetSightControl().Update();
        member->ReleaseCannonball();
        member->ChangeArms(0, 0, 0);
        if (i == 0) {
            member->GetModel()->SetMotion(0, MOTION_ID::CH_ASS18, 1.0f, 0, 1, 0.1f, 1);
        } else {
            member->GetModel()->SetMotion(0, member->GetBaseMotions(CharaTask::BASE_MOTION_WAIT), 1.0f, 0, 1, 0.1f, 1);
        }
        member->GetModel()->SetActiveSetNum(1);
        member->GetModel()->SetMotionWeight(0, 1.0f);
        member->GetModel()->SetMotionSpeed(0, 1.0f);

        atn::Vector3 offset;
        if (i == 0) {
            offset.Set(0.0f, 0.0f, 0.0f);
        } else if (i % 2 == 1) {
            offset.Set(10.0f + 8.0f * ((i - 1) / 2), 0.0f, i > 2 ? -14.0f : -8.0f);
        } else if (i % 2 == 0) {
            offset.Set(-10.0f - 8.0f * ((i - 1) / 2), 0.0f, i > 2 ? -14.0f : -8.0f);
        }
        atn::Vector3 memberPosition = position + offset.GetTransformed(atn::EulerMatrix(rotation));
        atn::Matrix3x4 matrix = atn::TransMatrix(memberPosition);
        matrix.RotateYXZ(rotation);
        matrix.Scale(member->GetScale());
        member->GetModel()->SetMatrix(matrix);
        member->GetModel()->UpdateMotion(1);
        member->GetModel()->CalcMatrixStack(0);
        member->UpdateEquipModels(10.0f);
        member->GetModel()->SetMotionFrame(0, 0.0f);
        member->FreezeTask();
        member->SetPosition(memberPosition);
        member->SetRotation(rotation);
        mActionCamera.AddChara(member, position, rotation, 0);
    }

    mActionCamera.SetAnimations(mBattleCameraFile.GetXsca(), 0);
    mActionCamera.SetTarget(GameActionCamera::TYPE_RESULT_GROUP, chara, atn::Vector3(0.0f, 0.0f, 0.0f));
    mActionCamera.Start(0);
    mActionCamera.Update();
    mState = STATE_MP_RESULT;
    GameUI::Order()->GetMessageWindow()->Close(1);
    GameUI::Order()->GetTextMessageWindow()->Close(1);
    BattleTask::Order()->fn_80371664();
    PopupTask::GetInstance()->ClearTexts();
    atn::RenderConfig::Order()->SetMotionBlurEnabled(0);
    atn::RenderConfig::ColorMatrix color = atn::RenderConfig::Order()->GetColorMatrix();
    color.mMonoEnable = 0;
    atn::RenderConfig::Order()->SetColorMatrix(color);
    atn::RenderConfig::Order()->SetFrameStep(1.0f);
    atn::RenderConfig::DamageEffect param = atn::RenderConfig::Order()->GetDamage();
    param.mEnabled = 0;
    atn::RenderConfig::Order()->SetDamage(param);
    MP::Manager2::Instance()->PlayCheerSound();
}

// 0x80373118
void GameTask::DelayFade() {
    mFadeCapture->mStart++;
    mFadeColor->mStart++;
    mControlLockTime++;
}

// 0x80373148
MapTask* GameTask::GetCurrentMap() {
    return mScene != 0 ? mScene->GetMap() : 0;
}

// 0x80373164
void GameTask::SetActionCameraHit(CharaTask* chara, const atn::Vector3& position, int hit) {
    if (mActionCameraChara != 0 && mActionCameraChara == chara) {
        if (hit != 0) {
            mActionCamera.mFrame = (int)mActionCamera.mMinFrame - 30;
        }
    } else if (mReplayReady != 0 && mActionCamera.mType == GameActionCamera::TYPE_HIT &&
               mActionCamera.mChara == chara) {
        mActionCamera.mTargetPosition = position;
        mReplayHitFrame = mReplayFrame;
    }
}

// Inlined in GameTask::EndReplay and CloseBattleView; the name is descriptive.
static void EndBattleView(GameUI* ui) {
    for (int i = 0; i < 6; i++) {
        ui->mReplay.mAnimes[i]->FreezeTask();
        ui->mReplay.mAnimes[i]->SetTimer(0.0f);
    }
    ui->mReplay.mAnimes[5]->mData.mVars.SetVariableFloat("iconOn", 1.0f);
    for (int i = 6; i < 12; i++) {
        ui->mReplay.mAnimes[i]->FreezeTask();
        ui->mReplay.mAnimes[i]->SetTimer(0.0f);
    }
}

// 0x803731E8
void GameTask::StartReplay() {
    CoopPlayers::Leave();
    mState = STATE_REPLAY;
    mReplayFrame = 88;
    mReplayReadyTime = 15;
    mRewindFrame = 90;
    mReplayBuffer->RecordCurrent(0);
    if (mReplayReady == 0) {
        mActionCamera.SetTarget(GameActionCamera::TYPE_CHARA, PlayerManager::instance_->GetCharaTop(),
                                atn::Vector3(0.0f, 0.0f, 0.0f));
    }
    mActionCamera.mIsBirdView = 1;
    CharaTask* target = mActionCamera.mChara;
    mActionCamera.Start(PlayerManager::instance_->GetCharaTop() == target ? 0 : 30);

    BattleTask::instance_->FreezeTask();
    PlayerManager::instance_->FreezeTask();
    EnemyManager::instance_->FreezeTask();
    NpcManager::instance_->FreezeTask();
    FriendManager::instance_->FreezeTask();
    AIManager::instance_->FreezeTask();
    mScene->SetTaskPause(1);
    GimmickManager::instance_->PauseAll();
    BattleTask::instance_->FreeBullets();
    GameTimer::instance_->FreezeTask();
    GameUI* ui = GameUI::instance_;
    ui->mReplay.mAnimes[0]->FreezeTask();
    ui->mReplay.mAnimes[1]->FreezeTask();
    ui->mReplay.mAnimes[2]->FreezeTask();
    ui->mReplay.mAnimes[3]->FreezeTask();
    ui->mReplay.mAnimes[4]->MeltTask();
    ui->mReplay.mAnimes[4]->SetTimer(0.0f);
    ui->mReplay.mAnimes[6]->MeltTask();
    ui->mReplay.mAnimes[6]->SetTimer(0.0f);
    ui->mReplay.mAnimes[5]->FreezeTask();
    for (int i = 7; i < 12; i++) {
        ui->mReplay.mAnimes[i]->FreezeTask();
        ui->mReplay.mAnimes[i]->SetTimer(0.0f);
    }
    atn::EffectManager::instance_->SetTaskPause(1);
    atn::EffectManager::instance_->SetStopInfoUpdate(1);
    atn::EffectManager::instance_->KillKind(atn::eff::NB_EMIT::KIND_NONE);
    atn::EffectManager::instance_->KillKind(atn::eff::NB_EMIT::KIND_CHARA);
    atn::EffectManager::instance_->KillKind(atn::eff::NB_EMIT::KIND_BULLET);
    atn::EffectManager::instance_->KillKind(atn::eff::NB_EMIT::KIND_SKILL);
    mReplayBuffer->StartReplay(-mReplayFrame);
    mReplayBuffer->ShowFrame(mRewindFrame - mReplayFrame, 1, 0);
    mActionCamera.Update();

    atn::SoundManager::instance_->SetPausePlayer(atn::SoundManager::PLAYER_SE, 1, atn::SoundManager::PAUSE_VIEW, 10);
    if (GameBgm::instance_ != 0) {
        GameBgm::instance_->SetVolume(GameBgm::instance_->GetVolume() * 0.2f, 10);
    }
    mRewindSe = atn::SE::Play(s_soundNames[1], 1.0f, 0, -1);
    if (ArenaTask::instance_ != 0) {
        ArenaTask::instance_->OpenMessage(2);
    }

    atn::RenderConfig::Order()->GetMotionBlur().mEnabled = 1;
    atn::RenderConfig::ColorMatrix color = atn::RenderConfig::instance_->GetColorMatrix();
    mSavedColorMatrix = color;
    color.mEnabled = 1;
    color.mMonoEnable = 1;
    color.mMonoRate = 1.0f;
    atn::RenderConfig::instance_->SetColorMatrix(color);
    mSavedFrameStep = atn::RenderConfig::instance_->GetFrameStep();
    atn::RenderConfig::instance_->SetFrameStep(1.0f);
    mRewindWait = 20;
    GameCamera::Param param = mCamera.mBirdViewParam;
    param.mLength *= 0.5f;
    param.mAngleOfView *= 0.8f;
    param.mPitch *= 0.6f;
    mCamera.mBirdViewParamChange.Start(param, 1.0f, 1.0f / 30.0f);
}

// 0x803737C0
void GameTask::EndReplay() {
    mState = STATE_PLAY;
    mReplayFrame = 60;
    mReplayReady = 0;
    mUnk55B0 = 0;
    mReplaySkill = 0;
    mActionCamera.Stop();

    BattleTask::instance_->MeltTask();
    PlayerManager::instance_->MeltTask();
    EnemyManager::instance_->MeltTask();
    NpcManager::instance_->MeltTask();
    FriendManager::instance_->MeltTask();
    AIManager::instance_->MeltTask();
    mScene->SetTaskPause(0);
    GimmickManager::instance_->ResumeAll();
    GameTimer::instance_->MeltTask();
    EndBattleView(GameUI::instance_);
    GameUI::instance_->HideInfo();
    atn::EffectManager::instance_->SetTaskPause(0);
    atn::SoundManager::instance_->SetPausePlayer(atn::SoundManager::PLAYER_SE, 0, atn::SoundManager::PAUSE_VIEW, 30);
    if (GameBgm::instance_ != 0) {
        GameBgm::instance_->SetVolume(GameBgm::instance_->mPreviousVolume, 30);
    }
    mReplayBuffer->SetPause(0);
    SkillEffectManager::instance_->ClearAllEff(1);
    if (Config::instance_->mEnableMorale != 0) {
        BattleTask::instance_->AddReplayMorale();
    }
    atn::RenderConfig::instance_->SetColorMatrix(mSavedColorMatrix);
    atn::RenderConfig::instance_->SetFrameStep(mSavedFrameStep);
}

// 0x80373AE8
void GameTask::UpdateReplay() {
    if (mReplayFrame > 0) {
        if (mRewindFrame > 0) {
            if (mRewindWait > 0) {
                mRewindWait--;
                mCamera.mBirdViewParamChange.mRate = 1.0f;
                mActionCamera.mRewindRate = 1.0f;
                if (mRewindWait <= 0) {
                    atn::SE::Play(s_soundNames[2], 1.0f, 0, -1);
                    mRewindSe.SetVolume(0.1f, 5);
                }
                mActionCamera.mMoveRestFrame = mActionCamera.mMoveFrame;
            } else {
                mReplayBuffer->ShowFrame(mRewindFrame - mReplayFrame, 1, 0);
                for (int i = 0; i < 3; i++) {
                    atn::EffectManager::instance_->StepKind(1);
                }
                mRewindFrame -= 3;
                if (mRewindFrame <= 0) {
                    atn::RenderConfig::instance_->SetMotionBlurEnabled(0);
                    mRewindWait = 24;
                    mRewindSe.SetVolume(1.0f, 30);
                }
                float rate = mRewindFrame / 90.0f;
                mActionCamera.mMoveRestFrame = mActionCamera.mMoveFrame;
                mActionCamera.mRewindRate = rate;
                mCamera.mBirdViewParamChange.mRate = rate * rate;
            }
            mActionCamera.Update();
        } else if (mRewindWait > 0) {
            mRewindWait--;
            atn::RenderConfig::ColorMatrix color = atn::RenderConfig::instance_->GetColorMatrix();
            float rate = 1.0f / 8.0f;
            if (mRewindWait > 16) {
                color.mMonoRate = rate * (24 - mRewindWait) + 1.0f;
            } else if (mRewindWait > 8) {
                color.mMonoRate = rate * (mRewindWait - 8) + 1.0f;
            } else {
                color.mMonoRate = mRewindWait * rate;
            }
            atn::RenderConfig::instance_->SetColorMatrix(color);
            mActionCamera.Update();
        } else {
            if (mActionCamera.mMoveRestFrame <= 0) {
                atn::EffectManager::instance_->SetTaskPause(0);
                mReplayFrame--;
                mReplayBuffer->ShowFrame(mRewindFrame - mReplayFrame, 1, 1);
                if (mReplayHitFrame == mReplayFrame && mReplaySkill != 0) {
                    const char* name = GetApplySe(mReplaySkill->mEffectId);
                    if (name != 0) {
                        atn::SE::Play(name, 1.0f, 0, -1);
                    }
                }
                if (mReplayFrame == 0) {
                    mFadeCapture->mTime = 0;
                    mFadeCapture->mStart = 0;
                    mFadeCapture->SetHold(0);
                    mFadeCapture->mColorStart = 0xFFFFFFFF;
                    mFadeCapture->mColorEnd = 0x00FFFFFF;
                    mFadeCaptureLayer = atn::RenderManager::LAYER_POST_FX;
                    mReplayEnded = 0;
                    mRewindSe.Stop(30, 0);
                    if (mReplaySkill != 0 && IsRecoverCircle(mReplaySkill)) {
                        mCamera.mForceBirdViewTarget = 1;
                    }
                }
            }
            mActionCamera.Update();
        }
    } else {
        if (mReplayEnded == 0) {
            mReplayEnded = 1;
            mFadeCapture->mActive = 1;
            mReplayBuffer->EndReplay();
            atn::eff::SetSkipSteps(60);
            SkillEffectManager::instance_->PlayHealCircleEff();
            atn::eff::SetSkipSteps(0);
            if (ArenaTask::instance_ != 0) {
                ArenaTask::instance_->OpenMessage(3);
            }
            atn::EffectManager::instance_->SetStopInfoUpdate(0);
            atn::EffectManager::instance_->SetTaskPause(1);
        } else {
            atn::EffectManager::instance_->StepKind(5);
        }
        mActionCamera.Update();
    }
}

// 0x80373F78
void GameTask::ForceReplay() {
    if (mReplayBuffer != 0 && mReplayBuffer->IsFull()) {
        StartReplay();
    }
}

// 0x80373FC4
void GameTask::OpenBattleView() {
    if (CoopPlayers::IsSecondTurn()) {
        return;  // the commands are for the whole party
    }
    CoopPlayers::Leave();
    mState = STATE_BATTLE_VIEW;
    mBattleViewButtonTime = 2;
    mActionCamera.mIsBirdView = 1;
    mActionCamera.SaveCameraMode();

    BattleTask::instance_->SetTaskPause(1);
    PopupTask::instance_->FreezeTask();
    PlayerManager::instance_->SetTaskPause(1);
    EnemyManager::instance_->SetTaskPause(1);
    NpcManager::instance_->SetTaskPause(1);
    AIManager::instance_->FreezeTask();
    mScene->SetTaskPause(1);
    GimmickManager::instance_->SetTaskPause(1);
    gmk::ItemSlot::FreezeLayouts();
    GameTimer::instance_->FreezeTask();
    GameUI* ui = GameUI::instance_;
    ui->mReplay.mAnimes[0]->FreezeTask();
    ui->mReplay.mAnimes[1]->FreezeTask();
    ui->mReplay.mAnimes[2]->FreezeTask();
    ui->mReplay.mAnimes[3]->FreezeTask();
    for (int i = 7; i < 12; i++) {
        ui->mReplay.mAnimes[i]->FreezeTask();
        ui->mReplay.mAnimes[i]->SetTimer(0.0f);
    }
    atn::EffectManager::instance_->SetTaskPause(1);
    atn::EffectManager::instance_->KillKind(atn::eff::NB_EMIT::KIND_SKILL);
    MenuCommonTask::instance_->Show();
    atn::SoundManager::instance_->SetPausePlayer(atn::SoundManager::PLAYER_SE, 1, atn::SoundManager::PAUSE_VIEW, 10);
    if (GameBgm::instance_ != 0) {
        GameBgm::instance_->SetVolume(GameBgm::instance_->GetVolume() * 0.5f, 10);
    }

    atn::RenderConfig::instance_->SetMotionBlurEnabled(1);
    atn::RenderConfig::ColorMatrix color = atn::RenderConfig::Order()->GetColorMatrix();
    mSavedColorMatrix = color;
    mSavedFrameStep = atn::RenderConfig::instance_->GetFrameStep();
    atn::RenderConfig::instance_->SetFrameStep(1.0f);

    atn::Vector3 position = PlayerManager::instance_->GetCharaTop()->GetPosition();
    atn::Vector3 rotation = PlayerManager::instance_->GetCharaTop()->GetRotation();
    mCamera.mBirdViewCheckCollision = 1;
    mCamera.SetMode(GameCamera::MODE_BIRD_VIEW);
    mCamera.SetBirdViewTarget(position, -rotation.y, 1);

    atn::eff::SetSkipSteps(60);
    SkillEffectManager::instance_->PlayHealCircleEff();
    atn::eff::SetSkipSteps(0);
    atn::EffectManager::instance_->SetStopInfoUpdate(0);
    atn::EffectManager::instance_->SetTaskPause(1);
    if (mActionCamera.mIsBirdView != 0) {
        TacView::instance_->Open();
    }
    atn::SE::Play("SE_UICOM_022", 1.0f, 0, -1);
    GameUI::instance_->GetMessageWindow()->FreezeTask();
    GameUI::instance_->GetTextMessageWindow()->FreezeTask();
    atn::SoundManager::instance_->SetPauseCategory(atn::SoundManager::CATEGORY_VOICE, 1, atn::SoundManager::PAUSE_VIEW,
                                                   15);
}

// 0x803743AC
void GameTask::CloseBattleView() {
    mState = STATE_PLAY;
    mActionCamera.Stop();
    mBattleViewButtonTime = 0;
    mUnk55BC = 0;

    BattleTask::instance_->SetTaskPause(0);
    PopupTask::instance_->MeltTask();
    PlayerManager::instance_->SetTaskPause(0);
    EnemyManager::instance_->SetTaskPause(0);
    NpcManager::instance_->SetTaskPause(0);
    AIManager::instance_->MeltTask();
    mScene->SetTaskPause(0);
    GimmickManager::instance_->SetTaskPause(0);
    gmk::ItemSlot::MeltLayouts();
    GameTimer::instance_->MeltTask();
    EndBattleView(GameUI::instance_);
    GameUI::instance_->HideInfo();
    atn::EffectManager::instance_->SetTaskPause(0);
    atn::SoundManager::instance_->SetPausePlayer(atn::SoundManager::PLAYER_SE, 0, atn::SoundManager::PAUSE_VIEW, 30);
    if (GameBgm::instance_ != 0) {
        GameBgm::instance_->SetVolume(GameBgm::instance_->mPreviousVolume, 30);
    }
    SkillEffectManager::instance_->ClearAllEff(1);
    MenuCommonTask::instance_->Hide();
    BattleTask::instance_->UpdatePlayerTargets();

    atn::RenderConfig::instance_->SetMotionBlurEnabled(0);
    atn::RenderConfig::instance_->SetColorMatrix(mSavedColorMatrix);
    atn::RenderConfig::instance_->SetFrameStep(mSavedFrameStep);
    GameUI::instance_->GetMessageWindow()->MeltTask();
    GameUI::instance_->GetTextMessageWindow()->MeltTask();
    atn::SoundManager::instance_->SetPauseCategory(atn::SoundManager::CATEGORY_VOICE, 0, atn::SoundManager::PAUSE_VIEW,
                                                   15);
    Config::instance_->GetKeyInput().ResetCameraRotation();
    Config::instance_->GetKeyInput().mLocked[CharaPadData::ACTION_GUARD] = 1;
}

// 0x80374710
void GameTask::StartBirdView(int pointId) {
    CoopPlayers::Leave();
    PlayerTask* player = PlayerManager::instance_->GetCharaTop();
    mCamera.SetMode(GameCamera::MODE_BIRD_VIEW);
    atn::Vector3 position = player->GetPosition();
    float angle = -player->GetRotation().y;
    if (pointId > 0) {
        const gs::WarpPoint* point = mScene != 0 ? mScene->FindPoint(pointId) : 0;
        if (point != 0) {
            position = point->mPosition;
            angle = -point->mRotationY;
        }
        mCamera.mBirdViewCheckCollision = 0;
    } else {
        mCamera.mBirdViewCheckCollision = 1;
    }
    mCamera.SetBirdViewTarget(position, angle, 1);
    mCamera.mBirdViewWideRange = 0;
    if (GetCurrentMap() != 0 && GetCurrentMap()->mType == MapTask::MAP_TYPE_DUNGEON &&
        GetCurrentMap()->mId == db::DUNGEON_LIZARD_HIDEOUT && GetCurrentMap()->mSubId == 2 && pointId == 6003) {
        mCamera.mBirdViewWideRange = 1;
    }
    player->SetFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
    BattleTask::instance_->mDrawHateArrow = mBirdViewHateArrowMode;
    if (GameSoundControl::instance_ != 0) {
        GameSoundControl::instance_->StartBirdViewBgm();
    }
}


// 0x803748E0
void GameTask::EndBirdView(int notifySound) {
    mCamera.SetMode(mCamera.mMapMode);
    mCamera.mBirdViewWideRange = 0;
    PlayerManager::instance_->GetCharaTop()->ClearFlag(CharaTask::CHARA_FLAG_CONTROL_LOCK);
    BattleTask::instance_->mDrawHateArrow = mHateArrowMode;
    if (notifySound != 0 && GameSoundControl::instance_ != 0) {
        GameSoundControl::instance_->EndBirdViewBgm();
    }
}
// 0x80374964
void GameTask::SetBattleState(int state) {
    if ((mBattleState == BATTLE_RUNNING && state == 0) || (mBattleState != BATTLE_RUNNING && state != 0)) {
        return;
    }
    mBattleState = state;
    if (state == 0) {
        bool enable = IsGatheringEnabled();
        if (enable) {
            mGlobalFlag[GLOBAL_FLAG_MARK_EFFECT_OFF] = 0;
        }
        SetStrategyAi(0, 0, 60.0f);
        if (BattleTask::instance_ != 0) {
            BattleTask::instance_->StartBattlePower();
        }
        if (GameSoundControl::instance_ != 0) {
            GameSoundControl::instance_->StartBattleBgm();
        }
        if (TacView::instance_ != 0) {
            TacView::instance_->StartBattle();
        }
        return;
    }

    if (Config::instance_->GetPlayerConfig().mAddExpImmediately == 0) {
        Inventory::instance_->GiveExp(0, -1);
    }
    if (BattleTask::instance_ != 0) {
        BattleTask::instance_->EndBattlePower();
    }
    if (mBattleState == BATTLE_END || mBattleState == BATTLE_END_LEVEL_UP) {
        BattleResult::instance_->Open(0);
        if (GameSoundControl::instance_ != 0) {
            GameSoundControl::instance_->StartBattleEndBgm();
        }
    }
    if (TacView::instance_ != 0) {
        TacView::instance_->EndBattle();
    }
    if (mBattleState != BATTLE_END_QUIET) {
        AddSkillTutorials();
    }
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        player->ClearChant();
        if (player->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM && player->mControl.get() != 0) {
            player->mControl->StopSound();
        }
    }
    if (mBattleState == BATTLE_END_LEVEL_UP) {
        StartLevelUpView();
    } else {
        Inventory::instance_->ClearMemberExps();
    }
    if (IsMarkEffectEnabled() && mGlobalFlag[GLOBAL_FLAG_GATHERING_OFF] == 0) {
        mGlobalFlag[GLOBAL_FLAG_MARK_EFFECT_OFF] = 1;
    }

    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        if (Config::instance_->mAttractHate.mBattleEndReset != 0) {
            player->EndAttractHate(1);
        }
        if (player->IsDead()) {
            const db::Skill* skill = db::GetSkill(db::SKILL_ID_REVIVAL);
            Battle::ApplyResult result;
            Battle::ApplySkillChara(&result, skill, player, player, 0, Battle::gNullFactor, 0, 0);
        }
        player->GetStatus()->SetLevelOffset(0);
        player->GetStatus()->ResetHpMp();
        player->GetStatus()->mLife = player->GetStatus()->mBaseParam.mMaxLife;
        player->GetStatus()->mTensionTime = 0.0f;
        player->ClearConditionEffect();
        player->ClearBufferedSkills();
        if (player->GetActionMode() == CharaTask::ACTION_MODE_STONE ||
            player->GetActionMode() == CharaTask::ACTION_MODE_PARALYZED) {
            player->ResetControl(0, 0, 0);
        }
        if (player->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
            player->GetCtrlModeSub() == CharaTask::CTRL_SUB_WALL_UP) {
            static_cast<chr::ControlWallUp*>(player->mControl.get())->SetCanceled(true);
        }
        player->ReleaseCannonball();
        if (player->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
            player->GetCtrlModeSub() == CharaTask::CTRL_SUB_CANNON_TARGET) {
            player->SetControlMode(player->GetPrevCtrlMode());
        }
    }
    SkillEffectManager::instance_->FinishAll(0);
    AIManager::instance_->ClearTargets();
    CrossbowMenuTask::instance_->ResetCursor();
    GameUI::instance_->ClearIcons();
}

// 0x80374D64
void GameTask::AddSkillTutorials() {
    if (Config::instance_->mIsDemo != 0) {
        return;
    }
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        const PlayerSkillParam* param = GetPlayerSkillParam(player);
        if (param == 0) {
            continue;
        }
        int playerType = db::GetPlayerTypeFromCharaId(player->GetCharaId());
        for (int i = 0; i < 128; i++) {
            if (param->mLearned[i] == 0 || !player->GetStatus()->IsLearnedSkill(i, 0)) {
                continue;
            }
            switch (i) {
                case db::SKILL_GROWTH_COMMAND_MODE:
                    SetGlobalFlagOnce(TUTORIAL_TAC_VIEW);
                    break;
                case db::SKILL_GROWTH_WIND:
                    SetGlobalFlagOnce(TUTORIAL_WIND);
                    break;
                case db::SKILL_GROWTH_GUARD_COUNTER:
                    SetGlobalFlagOnce(TUTORIAL_GUARD_COUNTER);
                    break;
                case db::SKILL_GROWTH_VERTICAL_SLICE:
                    SetGlobalFlagOnce(TUTORIAL_VERTICAL_SLICE);
                    break;
                case db::SKILL_GROWTH_SLASH:
                    SetGlobalFlagOnce(TUTORIAL_SLASH);
                    break;
                case db::SKILL_GROWTH_MAGIC_GUARD:
                    SetGlobalFlagOnce(TUTORIAL_MAGIC_GUARD);
                    break;
                case db::SKILL_GROWTH_MAGIC_REFLECT:
                    SetGlobalFlagOnce(TUTORIAL_MAGIC_REFLECT);
                    break;
                case db::SKILL_GROWTH_FULL_COUNTER:
                    SetGlobalFlagOnce(TUTORIAL_PERFECT_COUNTER);
                    break;
                case db::SKILL_GROWTH_PROMINENCE:
                    SetGlobalFlagOnce(TUTORIAL_YURIS_PROMINENCE);
                    break;
                case db::SKILL_GROWTH_RECOVER:
                    if (playerType == db::PLAYER_TYPE_MANAMIA) {
                        SetGlobalFlagOnce(TUTORIAL_MANAMIA_RECOVER);
                        break;
                    }
                default:
                    if (i == db::SKILL_GROWTH_FOREST) {
                        SetGlobalFlagOnce(TUTORIAL_MANAMIA_FOREST);
                    } else if (i == db::SKILL_GROWTH_BLIZZARD) {
                        SetGlobalFlagOnce(TUTORIAL_JACKAL_BLIZZARD);
                    } else if (i == db::SKILL_GROWTH_SHINING) {
                        SetGlobalFlagOnce(TUTORIAL_KANAN_SHINING);
                    } else if (i == db::SKILL_GROWTH_RECOVER && playerType == db::PLAYER_TYPE_KANAN) {
                        SetGlobalFlagOnce(TUTORIAL_KANAN_RECOVER);
                    } else if (i == db::SKILL_GROWTH_GATHERING_BURST_2 || i == db::SKILL_GROWTH_GATHERING_BURST_3) {
                        SetGlobalFlagOnce(TUTORIAL_GATHERING_BURST);
                    }
                    break;
            }
        }
        if (param->mSkills[PlayerSkillParam::SKILL_TENSION_MAX] > 0) {
            if (player->IsPlayer()) {
                SetGlobalFlagOnce(TUTORIAL_ACCELERATE);
            } else {
                SetGlobalFlagOnce(TUTORIAL_FRIEND_TENSION_SKILL);
            }
        }
    }
}


// 0x803750E4
void GameTask::SetGlobalFlagOnce(int index) {
    if (GetGlobalFlag(index) == 0) {
        SetGlobalFlag(index, 1, 0);
    }
}

// 0x80375184
bool GameTask::IsBattle() const {
    return mBattleState == BATTLE_RUNNING;
}

// 0x80375194
void GameTask::SetStrategyAi(int no, int type, float length) {
    mStrategyAiNo = no;
    mStrategyAiType = type;
    PlayerTask* leader = PlayerManager::instance_->GetCharaTop();
    for (PlayerTask* player = leader; player != 0; player = player->GetNext()) {
        if (!player->IsFreezeTask() && !player->IsUntargetable() && player->GetAiNo() != 0) {
            player->ResetStrategyAi(mStrategyAiType, leader->GetPosition(), length);
        }
    }
}

// 0x80375254
const StrategyAi* GameTask::GetStrategyAi() const {
    const StrategyAi* result = FindStrategyAi(mStrategyAiNo, mStrategyAiType);
    if (result == 0) {
        result = FindStrategyAi(0, mStrategyAiType);
    }
    return result;
}

// 0x8037529C
void GameTask::StartFadeCapture(unsigned int colorStart, unsigned int colorEnd, int start, int hold, int duration) {
    mFadeCapture->mTime = 0;
    mFadeCapture->mColorStart = colorStart;
    mFadeCapture->mColorEnd = colorEnd;
    mFadeCapture->mStart = start;
    mFadeCapture->SetHold(hold);
    mFadeCapture->mDuration = duration;
    mFadeCapture->mStep = 1;
    mFadeCapture->mDepth = -100.0f;
    mFadeCapture->mActive = 1;
}
// 0x803752F4
bool GameTask::IsFinishedDungeonByName(const char* name) {
    if (name == 0 || strlen(name) < 5) {
        return true;
    }
    if (strncmp(name, "dg", 2) == 0) {
        int mapNo = atoi(name + 2);
        const DungeonFlag* flag = FindDungeonFlag(name);
        if (flag == 0) {
            const db::ChapterTable* chapter = db::GetChapterTable(MapTask::MAP_TYPE_DUNGEON, mapNo);
            if (chapter != 0 && chapter->mNext != 0) {
                return mChapterNo >= chapter->mNext->mChapter;
            }
        } else {
            return GetGlobalFlag(flag->mFlag) >= flag->mValue;
        }
    }
    return true;
}

// 0x803754C4
bool GameTask::IsOpenCampMenu() const {
    if (mCampTask != 0 && !mCampTask->IsFreezeTask()) {
        return true;
    }
    return false;
}

// 0x803754F0
bool GameTask::IsRevisitedDungeon() {
    if (mIsDungeonFinished != 0 && GetCurrentMap() != 0) {
        int mapType = GetCurrentMap()->GetMapType();
        int mapNo = GetCurrentMap()->GetMapId();
        int subNo = GetCurrentMap()->GetMapSubId();
        if (CanRevisitDungeon(mapType, mapNo, subNo)) {
            if (mapType == MapTask::MAP_TYPE_DUNGEON && mapNo == db::DUNGEON_ARENA) {
                return false;
            }
            return true;
        }
    }
    return false;
}

// Inlined; the name is descriptive. The dungeon is finished and can be entered again.
inline bool GameTask::IsFinishedDungeon(int mapType, int mapNo, int subNo) {
    bool result = false;
    const db::MapIDTable* table = db::GetMapIdTableFromId(mapType, mapNo, subNo);
    if (table != 0 && table->mMapType == MapTask::MAP_TYPE_DUNGEON && IsOpenDungeon(table->mFileName)) {
        const DungeonFlag* flag = FindDungeonFlag(table->mFileName);
        if (flag == 0) {
            const db::ChapterTable* chapter = db::GetChapterTable(MapTask::MAP_TYPE_DUNGEON, table->mMapNo);
            if (chapter != 0 && chapter->mNext != 0) {
                result = mChapterNo >= chapter->mNext->mChapter;
            }
        } else {
            result = GetGlobalFlag(flag->mFlag) >= flag->mValue;
        }
    }
    return result;
}

// 0x8037587C
bool GameTask::CanRevisitDungeon(int mapType, int mapNo, int subNo) {
    bool result = false;
    const db::MapIDTable* table = db::GetMapIdTableFromId(mapType, mapNo, subNo);
    if (table != 0 && table->mMapType == MapTask::MAP_TYPE_DUNGEON) {
        result = IsFinishedDungeon(mapType, mapNo, subNo);
        if (result) {
            result = !IsClosedDungeon(table->mFileName);
        }
    }
    return result;
}

// 0x80375B78
int GameTask::GetDungeonLevel(bool addMapLevel) {
    int level = 0;
    const db::MapIDTable* table = db::GetMapIdTableFromId(mOption.mMapType, mOption.mMapId, mOption.mMapSubId);
    if (table != 0 && table->mMapType == MapTask::MAP_TYPE_DUNGEON) {
        int flagNo = FindDungeonLevelFlag(table->mFileName);
        if (flagNo > 0) {
            level = GetGlobalFlag(flagNo);
        } else if (mGlobalFlag[GLOBAL_FLAG_REVISIT_LEVEL] > 0) {
            level = mGlobalFlag[GLOBAL_FLAG_REVISIT_LEVEL];
        } else if (addMapLevel) {
            level = table->mLevelAdd;
        }
        if (Config::instance_->mGameOver.mEasyModeType == 1 && addMapLevel) {
            level -= mGlobalFlag[GLOBAL_FLAG_RETRY_NUM];
        }
    }
    return level;
}

// 0x80375D0C
int GameTask::GetAdditionalLevel() {
    int level = 0;
    const db::ChapterTable* chapter = instance_->mChapterTable;
    if (IsRevisitedDungeon()) {
        chapter = db::GetChapterTableByChapter(instance_->mChapterNo);
    }
    if (chapter != 0) {
        const Config::DifficultyInfo& difficulty = Config::instance_->mDifficulty[Config::instance_->mCurrentLevel];
        level = (int)(chapter->mLevel * difficulty.mLevelMul + 0.2f);
        level += difficulty.mLevelAdd;
    }
    const db::MapIDTable* table = db::GetMapIdTableFromId(mOption.mMapType, mOption.mMapId, mOption.mMapSubId);
    if (table != 0 && table->mMapType == MapTask::MAP_TYPE_DUNGEON) {
        level += table->mLevelAdd;
    }
    return level;
}


// 0x80376150
bool GameTask::IsMarkEffectEnabled() const {
    if (mScene == 0 || mScene->GetMap() == 0) {
        return false;
    }
    return mGlobalFlag[GLOBAL_FLAG_MARK_EFFECT_OFF] == 0 && mScene->GetMap()->mType != MapTask::MAP_TYPE_TOWN;
}

// 0x80376194
void GameTask::SetMarkEffectEnabled(int enable) {
    mGlobalFlag[GLOBAL_FLAG_MARK_EFFECT_OFF] = !enable;
}

// 0x803761A4
int GameTask::IsSlashEnabled() const {
    return 1;
}

// 0x803761AC
bool GameTask::IsChargeEnabled() const {
    return GetGlobalFlag(GLOBAL_FLAG_WIND_OFF) == 0;
}

// 0x803761BC
bool GameTask::IsGatheringEnabled() const {
    return GetGlobalFlag(GLOBAL_FLAG_GATHERING_OFF) == 0;
}

// 0x803761CC
bool GameTask::IsBattleVoiceEnabled() const {
    return GetGlobalFlag(GLOBAL_FLAG_BATTLE_VOICE_OFF) == 0;
}

// 0x803761DC
int GameTask::GetFavorabilityLevel() const {
    return GetGlobalFlag(GLOBAL_FLAG_FAVORABILITY_LEVEL);
}

// 0x803761E4
void GameTask::SetTimerActive(int value) {
    mGlobalFlag[GLOBAL_FLAG_TIMER_ACTIVE] = value;
}

// 0x803761EC
int GameTask::GetTimerTime() const {
    return GetGlobalFlag(GLOBAL_FLAG_TIMER_TIME);
}

// 0x803761F4
void GameTask::SetTimerTime(int value) {
    mGlobalFlag[GLOBAL_FLAG_TIMER_TIME] = value;
}

// 0x803761FC
bool GameTask::IsBattleBgmEnabled() const {
    return GetGlobalFlag(GLOBAL_FLAG_BATTLE_BGM) != 0;
}

// 0x80376210
bool GameTask::IsShootAreaEnabled() const {
    return GetGlobalFlag(GLOBAL_FLAG_SHOOT_AREA) != 0;
}

// 0x80376224
bool GameTask::IsStrongWind() const {
    return GetGlobalFlag(GLOBAL_FLAG_STRONG_WIND) != 0;
}

// 0x80376238
bool GameTask::IsEnableTension() const {
    return GetGlobalFlag(GLOBAL_FLAG_TENSION) != 0;
}

// 0x8037624C
void GameTask::SetEnableTension(bool enable) {
    mGlobalFlag[GLOBAL_FLAG_TENSION] = enable;
}

// 0x80376254
void GameTask::StartMotionBlur(int delay, int time) {
    mMotionBlurDelay = delay;
    mMotionBlurTime = time;
    if (delay <= 0) {
        atn::RenderConfig::MBlur param = atn::RenderConfig::instance_->GetMotionBlur();
        mSavedMotionBlur = param;
        param.mEnabled = 1;
        atn::RenderConfig::instance_->SetMotionBlur(param);
        mSavedBlurFrameStep = atn::RenderConfig::instance_->GetFrameStep();
        atn::RenderConfig::instance_->SetFrameStep(0.2f);
    }
}

// 0x80376324
void GameTask::StartTutorial(int no) {
    const db::TutorialInfo* param = db::GetTutorialInfo(no);
    if (param == 0) {
        return;
    }
    if (param->mIsPopup != 0) {
        if (mTutorialPopup != 0 || mTutorialTask != 0) {
            if (!mTutorialPopupQueue.full()) {
                mTutorialPopupQueue.push_back(no);
            }
        } else {
            mTutorialPopup = TutorialPopup::SetTask(this, no, PlayerManager::instance_->GetCharaTop());
            if (no == TUTORIAL_AUTO_SAVE && GetGlobalFlag(no) > 1) {
                mTutorialPopup->mTimerStep = 3.0f;
            }
            if (Event::Manager::s_Instance->IsBlackMaskShown() != 0) {
                mTutorialPopup->SetTaskPause(1);
            }
        }
    } else {
        if (mTutorialPopup != 0) {
            mTutorialPopup->DeleteTask();
            mTutorialPopup = 0;
            mTutorialPopupQueue.clear();
        }
        if (mReplayBuffer != 0) {
            mReplayBuffer->SetPause(1);
        }
        mPlayersFrameBuffer->Save();
        PlayerManager::instance_->SetTaskPause(1);
        FriendManager::instance_->SetTaskPause(1);
        EnemyManager::instance_->SetTaskPause(1);
        mScene->SetTaskPause(1);
        atn::EffectManager::instance_->SetTaskPause(1);
        GameUI::instance_->GetMessageWindow()->FreezeTask();
        GameUI::instance_->GetTextMessageWindow()->FreezeTask();
        if (atn::SoundManager::instance_ != 0) {
            atn::SoundManager::instance_->SetPauseCategory(atn::SoundManager::CATEGORY_VOICE, 1,
                                                           atn::SoundManager::PAUSE_VIEW, 15);
        }
        mState = STATE_TUTORIAL;
        mTutorialTask = TutorialTask::SetTask(this, no, PlayerManager::instance_->GetCharaTop());
        if (no == TUTORIAL_ACCELERATE && mGlobalFlag[TUTORIAL_TENSION] == 0) {
            SetGlobalFlag(TUTORIAL_TENSION, 1, 0);
        }
    }
}

// 0x80376568
void GameTask::EndTutorial() {
    if (mReplayBuffer != 0) {
        mReplayBuffer->SetPause(0);
        mReplayBuffer->SetDisable(0);
    }
    mPlayersFrameBuffer->Restore();
    PlayerManager::instance_->SetTaskPause(0);
    FriendManager::instance_->SetTaskPause(0);
    EnemyManager::instance_->SetTaskPause(0);
    mScene->SetTaskPause(0);
    atn::EffectManager::instance_->SetTaskPause(0);
    GameUI::instance_->GetMessageWindow()->MeltTask();
    GameUI::instance_->GetTextMessageWindow()->MeltTask();
    if (atn::SoundManager::instance_ != 0) {
        atn::SoundManager::instance_->SetPauseCategory(atn::SoundManager::CATEGORY_VOICE, 0,
                                                       atn::SoundManager::PAUSE_VIEW, 15);
    }
    mState = STATE_PLAY;
    mTutorialTask->DeleteTask();
    mTutorialTask = 0;
    if (atn::Keyboard::instance_ != 0 && atn::Keyboard::instance_->On(atn::Keyboard::PORT_0, 0xF1B1)) {
        mTutorialTaskQueue.clear();
    }
    if (!mTutorialTaskQueue.empty()) {
        StartTutorial(mTutorialTaskQueue.front());
        mTutorialTaskQueue.pop_front();
    }
}

// 0x803766E4
void GameTask::ClearTutorialPopup() {
    if (mTutorialPopup != 0) {
        mTutorialPopup->DeleteTask();
        mTutorialPopup = 0;
    }
    mTutorialPopupQueue.clear();
}

// 0x80376730
void GameTask::StartAutoSave() {
    if (Config::instance_->mIsDemo == 0 && mIsDungeonFinished == 0 && mSaveWait == 0) {
        GameSaveWriteBuffer* buffer = mSaveBuffer.get();
        if (buffer != 0 && !mGameSaveBackground->IsProcessing()) {
            CoopPlayers::Leave();
            buffer->GetGameSaveData()->Save();
            buffer->GetGameSaveDataHeader()->Create(*buffer->GetGameSaveData(), atn::GetCalenderTime());
            if (mIsUnsaved != 0) {
                mIsUnsaved = 0;
            }
            mGameSaveBackground->Start(*mSaveBuffer, 0, 1);
            SetGlobalFlag(TUTORIAL_AUTO_SAVE, mGlobalFlag[TUTORIAL_AUTO_SAVE] + 1, 0);
        }
    }
}

// 0x80376804
void GamePauseTask::Execute() {
    if (mWaitFrame > 0 && --mWaitFrame == 0) {
        mGameTask->SetTaskPause(1);
        atn::EffectManager::instance_->SetTaskPause(1);
    }
    if (mPauseFrame > 0) {
        mPauseFrame--;
        if (mCallback) {
            mCallback(mPauseFrame);
        }
        if (mPauseFrame == 0) {
            mGameTask->SetTaskPause(0);
            atn::EffectManager::instance_->SetTaskPause(0);
        }
    }
}
