#include "GameScene.h"

#include "AIManager.h"
#include "ArenaTask.h"
#include "BattleTask.h"
#include "CharaTask.h"
#include "ColliAttrManager.h"
#include "Config.h"
#include "CrowdManager.h"
#include "CrowdSimulation.h"
#include "EnemyManager.h"
#include "EnemyTask.h"
#include "EnvSeManager.h"
#include "ErrorManager.h"
#include "Event/Manager.h"
#include "GameBgm.h"
#include "GameEventScript.h"
#include "GameSaveData.h"
#include "GameSoundControl.h"
#include "GameTask.h"
#include "GameVoice.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "Inventory.h"
#include "MP/Manager2.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "MotionId.h"
#include "NpcManager.h"
#include "NpcTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "Random.h"
#include "SongManager.h"
#include "TownTask.h"
#include "atn/ColliBase.h"
#include "atn/ColliUtil.h"
#include "atn/Csv.h"
#include "atn/DrawHelper.h"
#include "atn/File.h"
#include "atn/Frustum.h"
#include "atn/MatrixUtil.h"
#include "atn/MemoryManager.h"
#include "atn/Model.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/SoundManager.h"
#include "atn/Sphere.h"
#include "atn/StringUtil.h"
#include "boost/tokenizer.hpp"
#include "db/CharaParam.h"
#include "db/MapTable.h"
#include "db/TreasureTable.h"
#include "gmk/RandomItem.h"
#include "gmk/WindyItem.h"
#include "std/basic_string.h"
#include "std/vector.h"

#include <math.h>
#include <revolution/MTX.h>
#include <stdio.h>
#include <boost/lexical_cast.hpp>
#include <stdlib.h>
#include <string.h>

inline int gs::PointCondition::Check() const {
    int result = 1;
    if (mEnabled != 0) {
        int value;
        if (mType == GameEventScript::FLAG_GLOBAL) {
            value = GameTask::instance_->GetGlobalFlag(mFlagNo);
        } else {
            value = GameTask::instance_->GetLocalFlag(mFlagNo);
        }
        result = value == mValue;
    }
    return result;
}

inline int gs::PointConditionSub::Check() const {
    const GameTask* task;
    int result = 1;
    if (mEnabled != 0) {
        task = GameTask::instance_;
        if (task != 0) {
            int chapterNo = task->mChapterNo;
            if (chapterNo < mStart || mEnd < chapterNo) {
                result = 0;
            }
        }
    }
    return result;
}

// Inlined where points have both conditions. The name is descriptive.
inline bool CheckConditions(const gs::PointCondition& condition, const gs::PointConditionSub& sub) {
    return condition.Check() && sub.Check();
}

GameScene* GameScene::SetTask(atn::Task* parent, int mapType, int mapId, int mapSubId) {
    if (parent != 0) {
        return new (MEMORY_TAG_3, "", "", 0) GameScene(parent, mapType, mapId, mapSubId);
    }
    return 0;
}

// Inlined in the constructor, the names are descriptive.
static int GetSceneFileName(char* path, int mapType, int mapId, int mapSubId) {
    char name[0x100];
    if (MapTask::GetMapNameFromId(name, mapType, mapId, mapSubId)) {
        sprintf(path, "/game_scene/%s.gs", name);
        return 1;
    }
    return 0;
}

static int GetMessageFileName(char* path, int mapType, int mapId, int mapSubId) {
    char name[0x100];
    if (MapTask::GetMapNameFromId(name, mapType, mapId, mapSubId)) {
        sprintf(path, "/game_message/%s_xx.u16", name);
        return 1;
    }
    return 0;
}

GameScene::GameScene(atn::Task* parent, int mapType, int mapId, int mapSubId)
    : Task(parent), mQueryState(0), mNpcNum(0), mEnemyNum(0), mPlayerStartPoint(0), mMovePointNum(0), mHidePointNum(0),
      mUnk138(-1), mUnk13C(1.0f), mBgmBox(0), mMapIdTable(0), mSaveData(0) {
    char mapName[0x20];
    if (MapTask::GetMapNameFromId(mapName, mapType, mapId, mapSubId)) {
        if (ErrorManager::instance_ != 0) {
            ErrorManager::instance_->SetLoading(1);
        }
        char path[0x100];
        sprintf(path, "levels/%s.pk", mapName);
        if (atn::FileExist(path) && (Config::instance_->mLoadDiscFiles == 0 || mapType == MapTask::MAP_TYPE_TOWN)) {
            mMotionSet.Load(path, mapType != MapTask::MAP_TYPE_TOWN, 1, 1);
        }
        for (unsigned int i = 0; i < 6; i++) {
            if (i == 0) {
                sprintf(path, "levels/%s_tmp.pk", mapName);
            } else {
                sprintf(path, "levels/%s_tmp%d.pk", mapName, i);
            }
            if (!atn::FileExist(path)) {
                break;
            }
            mTmpMotionSets[i].Load(path, 0, 1, 1);
        }
        if (mapType == MapTask::MAP_TYPE_TOWN && atn::FileExist("levels/town_sp.pk")) {
            mTmpMotionSets[5].Load("levels/town_sp.pk", 0, 1, 1);
        }
        if (ErrorManager::instance_ != 0) {
            ErrorManager::instance_->SetLoading(0);
        }
    }

    char path[0x100];
    if (GetSceneFileName(path, mapType, mapId, mapSubId)) {
        mSceneFiles[0].LoadRequest(path);
        if (mapType == MapTask::MAP_TYPE_TOWN && Config::instance_->mLoadTownSubScript != 0) {
            std::string name("/game_scene/tw_subquest.gs");
            if (atn::FileExist(name.c_str()) && mapId != 3) {
                mSceneFiles[1].LoadRequest(name.c_str());
            }
            name = "/game_scene/tw_hintnpc.gs";
            if (atn::FileExist(name.c_str())) {
                mSceneFiles[2].LoadRequest(name.c_str());
            }
        } else {
            for (int i = 1; i < sizeof(mSceneFiles) / sizeof(mSceneFiles[0]); i++) {
                std::string name = atn::FileGetNameWithoutExtension(path);
                name += "_sub";
                name += boost::lexical_cast<std::string>(i + 1);
                name += ".gs";
                if (atn::FileExist(name.c_str())) {
                    mSceneFiles[i].LoadRequest(name.c_str());
                }
            }
        }
        std::string script(path);
        atn::FileChangeExtension(script, "sc");
        mEventScript = GameEventScript::SetTask(this, script.c_str(), mapType, mapId);
        mEventScript->SetTaskPause(1);
        std::string sound(path);
        atn::FileChangeExtension(sound, "envse");
        if (atn::FileExist(sound.c_str()) && EnvSeManager::instance_ != 0) {
            EnvSeManager::instance_->LoadRequest(sound.c_str());
        }
    }
    if (GetMessageFileName(path, mapType, mapId, mapSubId)) {
        mMessages.LoadRequest(path);
    }

    mMap = MapTask::SetTask(this, mapType, mapId, mapSubId);
    if (TownTask::instance_ != 0) {
        TownTask::instance_->mIsWaiting = 1;
    }
    if (ColliAttrManager::instance_ != 0) {
        ColliAttrManager::instance_->CreateColliAttrListFromMapID(mapType, mapId, mapSubId);
    }
    if (IsTownLikeMap(mapType, mapId, mapSubId) && mapType == MapTask::MAP_TYPE_TOWN) {
        int chapterNo = GameTask::instance_ != 0 ? GameTask::instance_->GetChapterNo() : 0;
        if (mapId == 3) {
            atn::SE::LoadBank("GROUP_TWBGM004");
        } else if (0 <= chapterNo && chapterNo < 400000) {
            atn::SE::LoadBank("GROUP_TWBGM001");
        } else if (400000 <= chapterNo && chapterNo < 600000) {
            atn::SE::LoadBank("GROUP_TWBGM002");
        } else if (600000 <= chapterNo) {
            atn::SE::LoadBank("GROUP_TWBGM003");
        }
    }
    mMapIdTable = db::GetMapIdTableFromId(mapType, mapId, mapSubId);
    if (mMapIdTable != 0 && !atn::SE::IsLoadedBank(mMapIdTable->mSoundBank)) {
        atn::SE::LoadBank(mMapIdTable->mSoundBank);
    }
    if (GameVoice::instance_ != 0 && MP::Manager2::instance_ == 0) {
        if (mapType == MapTask::MAP_TYPE_TOWN) {
            GameVoice::instance_->mVoiceNum = 2;
        } else {
            GameVoice::instance_->mVoiceNum = 1;
        }
    }
    if (ArenaTask::IsArenaMap(mapType, mapId, mapSubId)) {
        ArenaTask::SetTask(this);
    }
    if (GameTask::instance_ != 0 && SongManager::IsSongMap(mapType, mapId, mapSubId)) {
        SongManager::SetTask(GameTask::instance_);
    }
    mComEvFreezeParams.clear();
}

GameScene::~GameScene() {
    mMovePointList.Destroy();
    mPointConnectList.Destroy();
    mHidePointList.Destroy();
    if (EnvSeManager::instance_ != 0) {
        EnvSeManager::instance_->FadeOutAll();
    }
    int release = 1;
    if (IsQueriedTask() && mMapIdTable != 0 && GameTask::instance_ != 0 &&
        GameTask::instance_->GetNextSceneInfo().mStep != GameTask::NextSceneInfo::STEP_NONE) {
        const db::MapIDTable* next = db::GetMapIdTableFromId(GameTask::instance_->GetNextSceneInfo().mMapType,
                                                         GameTask::instance_->GetNextSceneInfo().mMapId,
                                                         GameTask::instance_->GetNextSceneInfo().mMapSubId);
        if (next != 0 && next->mMapType != MapTask::MAP_TYPE_TOWN &&
            strcmp(mMapIdTable->mSoundBank, next->mSoundBank) == 0) {
            release = 0;
        }
    }
    if (mMapIdTable != 0 && release) {
        atn::SE::ReleaseBankAll();
    }
    atn::SE::ReleaseExtraBank();
    if (SongManager::instance_ != 0) {
        if (GameTask::instance_->GetNextSceneInfo().mStep == GameTask::NextSceneInfo::STEP_NONE ||
            !SongManager::IsSongMap(GameTask::instance_->GetNextSceneInfo().mMapType,
                                      GameTask::instance_->GetNextSceneInfo().mMapId,
                                      GameTask::instance_->GetNextSceneInfo().mMapSubId)) {
            SongManager::instance_->DeleteTask();
        }
    }
    for (unsigned int i = 0; i < mConstrainModelList.size(); i++) {
        if (mConstrainModelList[i].mModel != 0) {
            delete mConstrainModelList[i].mModel;
            mConstrainModelList[i].mModel = 0;
        }
    }
    if (mBgmBox != 0 && GameBgm::instance_ != 0 && mBgmBox->mBgmNo == GameBgm::instance_->GetNumber()) {
        GameBgm::instance_->ChangeBgm(0, 1.0f, 60, 1, 0);
        mBgmBox = 0;
    }
}

inline void GameScene::LoadFiles(atn::LH_Binary* files) {
    for (unsigned int i = 0; i < 3; i++) {
        if (files[i].GetBuffer() != 0 && files[i].GetSize() != 0) {
            unsigned int size = files[i].GetSize();
            LoadScene(files[i].GetBuffer(), size, i);
        }
    }
}

inline void GameScene::RequestEvents() {
    for (unsigned int i = 0; i < mEventIdList.size(); i++) {
        if (mEventIdList[i] >= 0) {
            Event::Manager::s_Instance->Request(mEventIdList[i]);
        }
    }
}

bool GameScene::Query() {
    if (mQueryState == 0) {
        int loaded = 1;
        atn::LH_Binary* files = mSceneFiles;
        for (unsigned int i = 0; i < 3; i++) {
            if (files[i].IsLoading()) {
                loaded = 0;
            }
        }
        if (!mEventScript->IsQueriedTask()) {
            loaded = 0;
        }
        if (EnvSeManager::instance_->IsLoading()) {
            loaded = 0;
        }
        if (loaded) {
            mQueryState++;
            LoadFiles(files);
            CheckPointConditions();
            for (unsigned int i = 0; i < 3; i++) {
                files[i].Release();
            }
            atn::Vector3 position;
            atn::Vector3 rotation;
            GameTask::instance_->GetStartPosition(position, rotation);
            if (TownTask::instance_ != 0) {
                TownTask::instance_->StartLoad(position);
            }
            if (BattleTask::instance_ != 0) {
                BattleTask::instance_->AddChara(PlayerManager::instance_->GetCharaTop());
            }
            CrowdManager::SetTask(this, &mNpcAiList, mNpcNum);
            if (TownTask::instance_ == 0) {
                for (unsigned int i = 0; i < mNpcSetPointList.size(); i++) {
                    CreateNpc(i);
                }
            }
            for (unsigned int i = 0; i < mEnemySetPointList.size(); i++) {
                CreateEnemy(i);
            }
            for (unsigned int i = 0; i < mFriendSetPointList.size(); i++) {
                CreateFriend(i);
            }
            CreateTeams();
            CreateGimmicks();
            CreateTreasureBoxes();
            if (Config::instance_->mKeepEnvMusic != 0) {
                EnvSeManager::instance_->Start();
            }
            atn::Vector3 listenerPosition = position;
            atn::Vector3 listenerRotation = rotation;
            listenerPosition.y += 1.0f;
            atn::SoundManager::instance_->mListener.Update(listenerPosition, listenerRotation);
            if (TownTask::instance_ != 0) {
                mTmpMotionSets[5].Release();
            }
        }
    } else if (mQueryState == 1 && IsChildTaskAllQueried() && !mMessages.IsLoading() &&
               GameBgm::instance_->GetState() != GameBgm::STATE_LOADING) {
        RequestEvents();
        if (ArenaTask::instance_ != 0) {
            ArenaTask::instance_->InitMembers();
        }
        mQueryState++;
    } else if (mQueryState == 2) {
        bool result = true;
        for (unsigned int i = 0; i < mEventIdList.size(); i++) {
            if (mEventIdList[i] >= 0 && !Event::Manager::s_Instance->IsPrepared(mEventIdList[i])) {
                result = false;
                break;
            }
        }
        for (unsigned int i = 0; i < mConstrainModelList.size(); i++) {
            if (mConstrainModelList[i].mModel->IsLoading()) {
                result = false;
                break;
            }
        }
        return result;
    }
    return false;
}

// Inlined in the three functions that make characters: does one of the scripts of the point need it now. The name is
// descriptive.
inline int IsNeededByScript(GameEventScript* script, const gs::NpcSetPoint& point, int chapterOnly) {
    for (unsigned int i = 0; i < point.mPages.size(); i++) {
        const gs::EventScript* entry = script->FindPage(point.mPages[i]);
        if (entry != 0) {
            if ((chapterOnly && script->IsForChapter(entry)) || (!chapterOnly && script->IsPageTrue(entry, 1))) {
                return 1;
            }
        }
    }
    return 0;
}

// Condition bits of a NpcSetPoint or a CharaPointGroup: bit 0 until the dungeon is finished, bit 1 afterwards.
// The name is descriptive.
inline int CheckBits(int bits) {
    if (bits != 0 && GameTask::instance_ != 0) {
        if (GameTask::instance_->mIsDungeonFinished == 0) {
            return bits & gs::EventBox::PAGE_MODE_BEFORE_FINISH;
        }
        return (bits & gs::EventBox::PAGE_MODE_AFTER_FINISH) != 0;
    }
    return 1;
}

// Inlined in the three functions that make characters. The name is descriptive.
inline int CheckPageMode(const gs::NpcSetPoint& point) {
    return CheckBits(point.mPageMode);
}

CharaTask* GameScene::CreateNpc(int index) {
    int chapterOnly = (mNpcSetPointList[index].mFlags & gs::NpcSetPoint::FLAG_ALL_CONDITIONS) == 0;
    if ((TownTask::GetInstance() == 0 || Config::instance_->mTownNeededCharaOnly == 0 ||
         IsNeededByScript(mEventScript, mNpcSetPointList[index], chapterOnly)) &&
        CheckPageMode(mNpcSetPointList[index])) {
        NpcTask* chara = NpcTask::SetTask(NpcManager::instance_, mNpcSetPointList[index].mCharaId);
        chara->AnalyzePointUserData(mNpcSetPointList[index].mUserData, this);
        chara->SetTaskPause(1);
        chara->SetPosition(mNpcSetPointList[index].mPosition);
        chara->SetRotation(atn::Vector3(0.0f, mNpcSetPointList[index].mRotationY, 0.0f));
        chara->mIsTpc = 1;
        chara->SetScriptId(mNpcSetPointList[index].mId);
        chara->GetAIData()->mIsAssigned = 1;
        if (Config::instance_->GetEnableMindows() != 0) {
            chara->SetMindows(NpcManager::instance_->GetFolder());
        }
        if (mNpcSetPointList[index].mWaitMotionNo > 0) {
            chara->mWaitMotionNo = MOTION_ID::CH_SWAP01 - 1 + mNpcSetPointList[index].mWaitMotionNo;
        }
        chara->mPointFlags |= mNpcSetPointList[index].mFlags;
        if ((chara->mPointFlags & gs::NpcSetPoint::FLAG_MOTION_MOVE) == gs::NpcSetPoint::FLAG_MOTION_MOVE) {
            chara->SetMotionMoveFlags(1, 1, 1);
        }
        if (mSaveData != 0) {
            const GameSceneSaveData::CharaLoadInfo* info =
                mSaveData->mMap.FindCharaLoadInfo(CharaTask::TYPE_NPC, mNpcSetPointList[index].mId);
            if (info != 0 && !info->mHasTextures) {
                chara->mTexturesLoaded = 0;
                chara->GetModel()->LoadTexturesOrSkip(1);
            }
        } else if ((chara->mPointFlags & gs::NpcSetPoint::FLAG_NO_TEXTURES) == gs::NpcSetPoint::FLAG_NO_TEXTURES) {
            chara->mTexturesLoaded = 0;
            chara->GetModel()->LoadTexturesOrSkip(1);
        }
        return chara;
    }
    return 0;
}

CharaTask* GameScene::CreateFriend(int index) {
    int chapterOnly = (mFriendSetPointList[index].mFlags & gs::NpcSetPoint::FLAG_ALL_CONDITIONS) == 0;
    if ((TownTask::GetInstance() == 0 || Config::instance_->mTownNeededCharaOnly == 0 ||
         IsNeededByScript(mEventScript, mFriendSetPointList[index], chapterOnly)) &&
        CheckPageMode(mFriendSetPointList[index])) {
        int charaId = mFriendSetPointList[index].mCharaId;
        if (charaId >= db::CHARA_ID_PARTY_FIRST && charaId < 200000) {
            charaId = db::GetCharaIdFromPlayerType(Inventory::instance_->GetPlayerOrder(charaId % 100));
        }
        PlayerTask* chara = PlayerTask::SetTask(PlayerManager::instance_, CharaTask::TYPE_FRIEND, charaId);
        chara->SetTaskPause(1);
        chara->SetPosition(mFriendSetPointList[index].mPosition);
        chara->SetRotation(atn::Vector3(0.0f, mFriendSetPointList[index].mRotationY, 0.0f));
        chara->SetScriptId(mFriendSetPointList[index].mId);
        chara->GetAIData()->mIsAssigned = 1;
        if (BattleTask::instance_ != 0) {
            BattleTask::instance_->AddChara(chara);
        }
        chara->SetMindows(PlayerManager::instance_->GetFolder());
        if (mFriendSetPointList[index].mWaitMotionNo > 0) {
            chara->mWaitMotionNo = MOTION_ID::CH_SWAP01 - 1 + mFriendSetPointList[index].mWaitMotionNo;
        }
        chara->mPointFlags |= mFriendSetPointList[index].mFlags;
        if (mSaveData != 0) {
            const GameSceneSaveData::CharaLoadInfo* info =
                mSaveData->mMap.FindCharaLoadInfo(CharaTask::TYPE_FRIEND, mFriendSetPointList[index].mId);
            if (info != 0 && !info->mHasTextures) {
                chara->mTexturesLoaded = 0;
                chara->GetModel()->LoadTexturesOrSkip(1);
            }
        } else if ((chara->mPointFlags & gs::NpcSetPoint::FLAG_NO_TEXTURES) == gs::NpcSetPoint::FLAG_NO_TEXTURES) {
            chara->mTexturesLoaded = 0;
            chara->GetModel()->LoadTexturesOrSkip(1);
        }
    }
    return 0;
}

CharaTask* GameScene::CreateEnemy(int index) {
    int chapterOnly = (mEnemySetPointList[index].mFlags & gs::NpcSetPoint::FLAG_ALL_CONDITIONS) == 0;
    if ((TownTask::GetInstance() == 0 || Config::instance_->mTownNeededCharaOnly == 0 ||
         IsNeededByScript(mEventScript, mEnemySetPointList[index], chapterOnly)) &&
        CheckPageMode(mEnemySetPointList[index])) {
        EnemyTask* chara = EnemyTask::SetTask(EnemyManager::instance_, &mEnemySetPointList[index], 0);
        chara->AnalyzePointUserData(mEnemySetPointList[index].mUserData, this);
        chara->SetTaskPause(1);
        chara->SetPosition(mEnemySetPointList[index].mPosition);
        chara->SetRotation(atn::Vector3(0.0f, mEnemySetPointList[index].mRotationY, 0.0f));
        chara->SetScriptId(mEnemySetPointList[index].mId);
        if (mEnemySetPointList[index].mPages.size() == 0) {
            chara->SetAITable(chara->mAiType, mEnemySetPointList[index].mAiNo);
        }
        chara->GetAIData()->mIsAssigned = 1;
        if (BattleTask::instance_ != 0) {
            BattleTask::instance_->AddChara(chara);
        }
        if (Config::instance_->GetEnableMindows() != 0) {
            chara->SetMindows(EnemyManager::instance_->GetFolder());
        }
        if (mEnemySetPointList[index].mWaitMotionNo > 0) {
            chara->mWaitMotionNo = MOTION_ID::CH_SWAP01 - 1 + mEnemySetPointList[index].mWaitMotionNo;
        }
        chara->mPointFlags |= mEnemySetPointList[index].mFlags;
        if ((chara->mPointFlags & gs::NpcSetPoint::FLAG_REVIVABLE) == gs::NpcSetPoint::FLAG_REVIVABLE) {
            chara->mIsRevivable = 1;
        }
        if (mSaveData != 0) {
            const GameSceneSaveData::CharaLoadInfo* info =
                mSaveData->mMap.FindCharaLoadInfo(CharaTask::TYPE_ENEMY, mEnemySetPointList[index].mId);
            if (info != 0 && !info->mHasTextures) {
                chara->mTexturesLoaded = 0;
                chara->GetModel()->LoadTexturesOrSkip(1);
            }
        } else if ((chara->mPointFlags & gs::NpcSetPoint::FLAG_NO_TEXTURES) == gs::NpcSetPoint::FLAG_NO_TEXTURES) {
            chara->mTexturesLoaded = 0;
            chara->GetModel()->LoadTexturesOrSkip(1);
        }
        return chara;
    }
    return 0;
}

void GameScene::Start(int pointId) {
    for (unsigned int i = 0; i < 6; i++) {
        mTmpMotionSets[i].Release();
    }
    for (unsigned int i = 0; i < mWarpPointList.size(); i++) {
        if (pointId == mWarpPointList[i].mId) {
            PlayerManager::instance_->GetCharaTop()->SetPosition(mWarpPointList[i].mPosition);
            atn::Vector3 rotation(0.0f, mWarpPointList[i].mRotationY, 0.0f);
            PlayerManager::instance_->GetCharaTop()->SetRotation(rotation);
            atn::Matrix3x4 matrix = atn::RotMatrix('y', rotation.y);
            atn::Vector3 direction = matrix * atn::Vector3(0.0f, 0.0f, 1.0f);  // not used
            break;
        }
    }
    BattleTask::instance_->SetTaskPause(0);
    EnemyManager::instance_->StartAll();
    NpcManager::instance_->StartAll();
    AIManager::instance_->StartScene();
    PlayerManager::instance_->StartAll();
    GimmickManager::instance_->Start(0);
    mEventScript->SetTaskPause(0);
    mEventScript->CreateLists();
    CrowdManager::sInstance->SetPosition(PlayerManager::instance_->GetCharaTop()->GetPosition());
    CrowdManager::sInstance->CreateFirstNpcs();
    CharaTask* player = PlayerManager::instance_->GetCharaTop();
    if (player != 0) {
        player->ResetStrategyAi(0, player->GetPosition(), 60.0f);
    }
    if (GameTask::instance_ != 0) {
        GameTask::instance_->mUpdateCamera = 1;
        GameTask::instance_->SetMarkEffectEnabled(GameTask::instance_->IsGatheringEnabled() &&
                                                  GameTask::instance_->IsBattle());
    }
    CheckPointConditions();
}

atn::Vector3 GameScene::GetRandomMovePosition(int no) const {
    if (no <= 0) {
        return atn::Vector3(0.0f, 0.0f, 0.0f);
    }
    const gs::MovePoint& point = mMovePointList[no - 1];
    float angle = 2.0f * (float)M_PI * RANDOM_RATE();
    float length = 0.9f * (point.mRadius * sinf(0.5f * ((float)M_PI * RANDOM_RATE())));
    atn::Vector3 result(point.mPosition.x + length * cosf(angle), point.mPosition.y,
                        point.mPosition.z + length * sinf(angle));
    return result;
}

atn::Vector3 GameScene::GetRandomMovePosition(int no, const atn::Vector3& direction) const {
    const gs::MovePoint& point = mMovePointList[no - 1];
    atn::Vector3 result(point.mPosition.x, point.mPosition.y, point.mPosition.z);
    atn::Vector3 offset;
    do {
        float angle = 2.0f * (float)M_PI * RANDOM_RATE();
        float length = 0.9f * (point.mRadius * sinf(0.5f * ((float)M_PI * RANDOM_RATE())));
        offset = atn::Vector3(length * cosf(angle), 0.0f, length * sinf(angle));
    } while (direction.Dot(offset) < 0.0f);
    result += offset;
    return result;
}

int GameScene::FindMovePoint(const atn::Vector3& position, int colliMask, int areaId, int type, float minRadius,
                             int checkWay) const {
    // The four nearest points that fit.
    struct Candidate {
        Candidate() : mSquareLength(1e16f), mHeight(1e16f), mNo(0) {}

        float mSquareLength;     // +0x00, square of the distance, the height counts twice
        float mHeight;           // +0x04
        int mNo;                 // +0x08
        atn::Vector3 mPosition;  // +0x0C
    };
    Candidate candidates[4];
    int farthest = 0;
    for (int i = 0; i < mMovePointNum; i++) {
        const gs::MovePoint& point = mMovePointList[i];
        if (point.mEnable != 0 && (areaId <= 0 || point.mAreaID == areaId) && point.mType == type &&
            !(point.mRadius < minRadius)) {
            float height = point.mPosition.y - position.y;
            float squareLength = height * height + (point.mPosition - position).GetSquareLength();
            if (candidates[farthest].mSquareLength > squareLength) {
                candidates[farthest].mSquareLength = squareLength;
                candidates[farthest].mHeight = height;
                candidates[farthest].mNo = i + 1;
                candidates[farthest].mPosition = point.mPosition;
                farthest = 0;
                float max = candidates[0].mSquareLength;
                for (int j = 1; j < 4; j++) {
                    if (candidates[j].mSquareLength > max) {
                        max = candidates[j].mSquareLength;
                        farthest = j;
                    }
                }
            }
        }
    }
    int result = 0;
    float nearest = 1e16f;
    atn::Vector3 offset(0.0f, 3.0f, 0.0f);
    for (int i = 0; i < 4; i++) {
        if (candidates[i].mNo != 0 && nearest > candidates[i].mSquareLength) {
            if (checkWay == 0 ||
                !atn::ColliList::instance_->FindSegmentHit(0, position + offset, candidates[i].mPosition + offset,
                                                           colliMask | atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                nearest = candidates[i].mSquareLength;
                result = candidates[i].mNo;
            }
        }
    }
    if (result == 0) {
        result = candidates[0].mNo;
    }
    return result;
}

int GameScene::GetMovePointNo(int id) const {
    for (int i = 0; i < mMovePointNum; i++) {
        const gs::MovePoint& point = mMovePointList[i];
        if (point.mId == id) {
            return i + 1;
        }
    }
    return 0;
}

int GameScene::GetHidePointNo(int id) const {
    for (int i = 0; i < mHidePointNum; i++) {
        const gs::HidePoint& point = mHidePointList[i];
        if (point.mId == id) {
            return i + 1;
        }
    }
    return 0;
}

const gs::AiArea* GameScene::FindAiArea(int id) const {
    for (unsigned int i = 0; i < mAiAreaList.size(); i++) {
        if (mAiAreaList[i].mIsBaseArea == 0 && id == mAiAreaList[i].mAreaID) {
            return &mAiAreaList[i];
        }
    }
    return 0;
}

const gs::InteractionPointConnect* GameScene::FindInteractionConnect(int kind, int id) const {
    for (unsigned int i = 0; i < mInteractionConnectionList.size(); i++) {
        const gs::InteractionPointConnect& connect = mInteractionConnectionList[i];
        const gs::InteractionPoint& from = mInteractionPointList[connect.mFrom];
        const gs::InteractionPoint& to = mInteractionPointList[connect.mTo];
        if (from.mKind == kind && to.mKind == kind && from.mId == id) {
            return &connect;
        }
    }
    return 0;
}

void GameScene::Execute() {
    UpdateCameraBox();
    UpdateBgmBox();
    for (unsigned int i = 0; i < mConstrainModelList.size(); i++) {
        gs::ConstrainModel& model = mConstrainModelList[i];
        if (model.mMatrix != 0 && model.mVisible != 0) {
            atn::Matrix3x4 matrix = atn::EulerMatrix(model.mRotation);
            matrix.PreMultiply(*model.mMatrix);
            model.mModel->SetMatrix(matrix);
            model.mModel->CalcMatrixStack(0);
        }
    }
}

void GameScene::UpdateCameraBox() {
    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    if (player == 0) {
        return;
    }
    for (unsigned int i = 0; i < mCameraBoxList.size(); i++) {
        gs::CameraBox& box = mCameraBoxList[i];
        box.mEnable = box.mCondition.Check() && box.mConditionSub.Check();
    }
    const gs::CameraBox* box = FindCameraBox(mCameraBoxList, player);
    if (box != 0) {
        if (box->mCameraId != mMap->GetCameraId()) {
            mMap->SetCameraId(box->mCameraId, box->mCameraFadeFrame, box->mCameraKind, box);
        }
    } else if (mMap->IsCameraIdChanged()) {
        mMap->SetCameraId(mMap->mDefaultCameraId, -1, -1, 0);
    }
}

void GameScene::UpdateBgmBox() {
    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    if (player == 0) {
        return;
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->GetState() == GameTask::STATE_EVENT) {
        return;
    }
    for (unsigned int i = 0; i < mBgmBoxList.size(); i++) {
        gs::BgmBox& box = mBgmBoxList[i];
        box.mEnable = box.mCondition.Check() && box.mConditionSub.Check();
    }
    if (GameBgm::instance_ == 0) {
        return;
    }
    const gs::BgmBox* box = FindBgmBox(mBgmBoxList, player);
    if (box != 0) {
        if (box != mBgmBox && box->mBgmNo != GameBgm::instance_->GetNumber()) {
            GameBgm::instance_->ChangeBgm(box->mBgmNo, box->mVolume, box->mFrame, 1, 0);
        }
    } else if (mBgmBox != 0 && mBgmBox->mBgmNo == GameBgm::instance_->GetNumber()) {
        GameBgm::instance_->ChangeBgm(0, 1.0f, 60, 1, 0);
    }
    mBgmBox = box;
}

const gs::CameraBox* GameScene::FindCameraBox(const CharaTask* chara) {
    const gs::CameraBox* box = FindCameraBox(mCameraBoxList, chara);
    if (box != 0 &&
        (box->mCameraKind == gs::CameraBox::CAMERA_KIND_FIX ||
         box->mCameraKind == gs::CameraBox::CAMERA_KIND_FIX_ROT_Y)) {
        return box;
    }
    return 0;
}

const gs::CameraBox* GameScene::FindCameraBox(const atn::SimpleArray<gs::CameraBox>& list, const CharaTask* chara) {
    if (chara == 0) {
        return 0;
    }
    const gs::CameraBox* result = 0;
    float min = 1e16f;
    for (unsigned int i = 0; i < list.size(); i++) {
        const gs::CameraBox& box = list[i];
        if (box.mEnable != 0) {
            atn::Box colliBox;
            colliBox.mMatrix = atn::RotMatrix('y', box.mRotationY);
            atn::Vector3 center = box.mPosition;
            center.y += box.mSize.y;
            colliBox.mMatrix.SetTranslation(center);
            colliBox.mHalfSize = box.mSize;
            atn::Sphere sphere;
            sphere.mCenter = chara->GetPosition();
            sphere.mCenter.y += chara->GetCollisionRadius();
            sphere.mRadius = 0.0f;
            if (atn::IsOverlap(sphere, colliBox)) {
                float size = box.mSize.GetSquareLength();
                if (size < min) {
                    min = size;
                    result = &box;
                }
            }
        }
    }
    return result;
}

// Is the shape in the view of the camera. Inlined in GameScene::Draw, the names are descriptive.
static int IsSphereVisible(const atn::Frustum& frustum, const atn::Vector3& center, float radius) {
    static atn::Sphere sphere;
    sphere.mCenter = center;
    sphere.mRadius = radius;
    return frustum.IsInside(sphere);
}

static int IsBoxVisible(const atn::Frustum& frustum, const atn::Vector3& min, const atn::Vector3& max) {
    static atn::AABB box;
    // BUG: the callers give two points that are not sorted by coordinate.
    box.mMin = min;
    box.mMax = max;
    return frustum.IsVisible(box);
}

void GameScene::Draw() {
    Config::SceneConfig config = Config::instance_->mScene;
    if (config.enabled != 0) {
        const atn::Camera& camera = atn::RenderManager::instance_->GetCamera();
        const atn::Frustum& frustum = camera.GetFrustum();
        float limit = 250000.0f;
        if (config.attentionPoint != 0) {
            for (unsigned int i = 0; i < mAttentionPointList.size(); i++) {
                if (mAttentionPointList[i].mEnable != 0 &&
                    (mAttentionPointList[i].mPosition - camera.GetPosition()).GetSquareLength() < limit &&
                    IsSphereVisible(frustum, mAttentionPointList[i].mPosition, mAttentionPointList[i].mRadius)) {
                    atn::DrawHelper::instance_->DrawLineSphere(mAttentionPointList[i].mPosition,
                                                               mAttentionPointList[i].mRadius, 0.0f, 0xFF00FF00);
                }
            }
        }
        if (config.warpPoint != 0) {
            for (unsigned int i = 0; i < mWarpPointList.size(); i++) {
                if (mWarpPointList[i].mEnable != 0 && IsSphereVisible(frustum, mWarpPointList[i].mPosition, 5.0f)) {
                    atn::DrawHelper::instance_->DrawCylinderArrow(
                        mWarpPointList[i].mPosition.x, mWarpPointList[i].mPosition.y, mWarpPointList[i].mPosition.z,
                        0.0f, 5.0f, 3.0f, mWarpPointList[i].mRotationY, 10, 0xFFFF8000);
                }
            }
        }
        if (config.eventBox != 0) {
            for (unsigned int i = 0; i < mEventBoxList.size(); i++) {
                atn::Matrix3x4 matrix = atn::RotMatrix('y', mEventBoxList[i].mRotationY);
                atn::Vector3 position = mEventBoxList[i].mPosition;
                atn::Vector3 size = mEventBoxList[i].mSize;
                position.y += size.y;
                int no = mEventBoxList[i].mParent >= 0 ? mEventBoxList[i].mParent : i;
                if (IsSphereVisible(frustum, position, size.GetLength())) {
                    int enabled = mEventScript->mBoxes[no].mPage >= 0;
                    atn::DrawHelper::instance_->DrawBox(position, size, 0.0f, enabled ? 0xFF0080FF : 0xFF00407F,
                                                        &matrix);
                    if (mEventBoxList[i].mIsFrontOnly != 0) {
                        atn::Vector3 start(0.0f, 0.0f, size.z);
                        atn::Vector3 end(0.0f, 0.0f, -size.z);
                        start.Transform(matrix);
                        end.Transform(matrix);
                        start.y += size.y;
                        end.y += size.y;
                        atn::DrawHelper::instance_->DrawArrow(start + position, end + position, 0.0f, -1.0f,
                                                              enabled ? 0x770080FF : 0x7700407F);
                    }
                }
            }
        }
        if (config.eventSphere != 0) {
            for (unsigned int i = 0; i < mEventSphereList.size(); i++) {
                int no = mEventSphereList[i].mParent >= 0 ? mEventSphereList[i].mParent : i;
                if (IsSphereVisible(frustum, mEventSphereList[i].mPosition, mEventSphereList[i].mRadius)) {
                    unsigned int color = mEventScript->mSpheres[no].mPage >= 0 ? 0xFF0080FF : 0xFF00407F;
                    atn::DrawHelper::instance_->DrawLineSphere(mEventSphereList[i].mPosition,
                                                               mEventSphereList[i].mRadius, 0.0f, color);
                }
            }
        }
        const unsigned int colors[3] = {0xFFA55757, 0xFF5B7F00, 0xFFB79900};
        if (config.movePoint != 0) {
            for (unsigned int i = 0; i < mMovePointList.size(); i++) {
                if (GetMovePoint(i).mEnable != 0 &&
                    (GetMovePoint(i).mPosition - camera.GetPosition()).GetSquareLength() < limit &&
                    IsSphereVisible(frustum, GetMovePoint(i).mPosition, GetMovePoint(i).mRadius)) {
                    unsigned int color = 0xFF0000FF;
                    if (config.aiArea != 0 && GetMovePoint(i).mAreaID > 0) {
                        color = colors[GetMovePoint(i).mAreaID % 3];
                    }
                    atn::DrawHelper::instance_->DrawCircle(
                        GetMovePoint(i).mPosition.x, GetMovePoint(i).mPosition.y + 0.2f, GetMovePoint(i).mPosition.z,
                        0.0f, GetMovePoint(i).mRadius, 12, color);
                }
            }
            for (unsigned int i = 0; i < mPointConnectList.size(); i++) {
                for (unsigned int j = 0; j < mPointConnectList[i].mPointNum; j++) {
                    int from = GetMovePoint(i).mAreaID;
                    int to = GetMovePoint(j).mAreaID;
                    unsigned int color = 0xFF0000FF;
                    if (config.aiArea != 0 && from > 0 && to > 0 && from == to) {
                        color = colors[from % 3];
                    }
                    if (mPointConnectList[i].GetNextNo(j) == j + 1 &&
                        IsBoxVisible(frustum, GetMovePoint(i).mPosition, GetMovePoint(j).mPosition)) {
                        atn::Vector3 start = GetMovePoint(i).mPosition;
                        atn::Vector3 end = GetMovePoint(j).mPosition;
                        start.y += 1.0f;
                        end.y += 1.0f;
                        if ((start - camera.GetPosition()).GetSquareLength() < limit &&
                            (end - camera.GetPosition()).GetSquareLength() < limit) {
                            atn::DrawHelper::instance_->DrawLine(start, end, 0.0f, color);
                        }
                    }
                }
            }
        }
        if (config.hidePoint != 0) {
            for (unsigned int i = 0; i < mHidePointList.size(); i++) {
                if (GetHidePoint(i).mEnable != 0 &&
                    (GetHidePoint(i).mPosition - camera.GetPosition()).GetSquareLength() < limit &&
                    IsSphereVisible(frustum, GetHidePoint(i).mPosition, 3.0f)) {
                    atn::DrawHelper::instance_->DrawCircle(GetHidePoint(i).mPosition.x,
                                                           GetHidePoint(i).mPosition.y + 1.0f,
                                                           GetHidePoint(i).mPosition.z, 0.0f, 3.0f, 8, 0xFFFF00FF);
                }
            }
            for (unsigned int i = 0; i < mHideWallList.size(); i++) {
                const gs::HidePointConnectCenter& connect = mHideWallList[i];
                if (connect.mEnable != 0 &&
                    IsBoxVisible(frustum, GetHidePoint(connect.mFrom).mPosition, GetHidePoint(connect.mTo).mPosition)) {
                    atn::Vector3 start = GetHidePoint(connect.mFrom).mPosition;
                    atn::Vector3 end = GetHidePoint(connect.mTo).mPosition;
                    start.y += 1.0f;
                    end.y += 1.0f;
                    if ((start - camera.GetPosition()).GetSquareLength() < limit &&
                        (end - camera.GetPosition()).GetSquareLength() < limit) {
                        atn::DrawHelper::instance_->DrawLine(start, end, 0.0f, 0xFFFF00FF);
                    }
                }
            }
            for (unsigned int i = 0; i < mHideWayList.size(); i++) {
                const gs::HidePointConnect& connect = mHideWayList[i];
                if (connect.mEnable != 0 &&
                    IsBoxVisible(frustum, GetHidePoint(connect.mFrom).mPosition, GetHidePoint(connect.mTo).mPosition)) {
                    atn::Vector3 start = GetHidePoint(connect.mFrom).mPosition;
                    atn::Vector3 end = GetHidePoint(connect.mTo).mPosition;
                    start.y += 1.0f;
                    end.y += 1.0f;
                    if ((start - camera.GetPosition()).GetSquareLength() < limit &&
                        (end - camera.GetPosition()).GetSquareLength() < limit) {
                        atn::DrawHelper::instance_->DrawLine(start, end, 0.0f, 0xFF00FF00);
                    }
                }
            }
        }
        if (config.interactionPoint != 0) {
            for (unsigned int i = 0; i < mInteractionPointList.size(); i++) {
                if (mInteractionPointList[i].mEnable != 0 &&
                    (mInteractionPointList[i].mPosition - camera.GetPosition()).GetSquareLength() < limit &&
                    IsSphereVisible(frustum, mInteractionPointList[i].mPosition, 3.0f)) {
                    atn::DrawHelper::instance_->DrawCircle(
                        mInteractionPointList[i].mPosition.x, mInteractionPointList[i].mPosition.y + 1.0f,
                        mInteractionPointList[i].mPosition.z, 0.0f, 3.0f, 8, 0xFF804000);
                }
            }
            for (unsigned int i = 0; i < mInteractionConnectionList.size(); i++) {
                const gs::InteractionPointConnect& connect = mInteractionConnectionList[i];
                if (mInteractionPointList[connect.mFrom].mEnable != 0 &&
                    IsBoxVisible(frustum, mInteractionPointList[connect.mFrom].mPosition,
                                 mInteractionPointList[connect.mTo].mPosition)) {
                    atn::Vector3 start = mInteractionPointList[connect.mFrom].mPosition;
                    atn::Vector3 end = mInteractionPointList[connect.mTo].mPosition;
                    start.y += 1.0f;
                    end.y += 1.0f;
                    if ((start - camera.GetPosition()).GetSquareLength() < limit &&
                        (end - camera.GetPosition()).GetSquareLength() < limit) {
                        atn::DrawHelper::instance_->DrawLine(start, end, 0.0f, 0xFF804000);
                    }
                }
            }
        }
        if (config.aiArea != 0) {
            for (unsigned int i = 0; i < mAiAreaList.size(); i++) {
                atn::Matrix3x4 matrix = atn::RotMatrix('y', mAiAreaList[i].mRotationY);
                atn::Vector3 position = mAiAreaList[i].mPosition;
                position.y += mAiAreaList[i].mSize.y;
                unsigned int color = colors[mAiAreaList[i].mAreaID % 3];
                if (mAiAreaList[i].mIsBaseArea != 0) {
                    color = 0xFFAFFF00;
                }
                if (IsSphereVisible(frustum, position, mAiAreaList[i].mSize.GetLength())) {
                    atn::DrawHelper::instance_->DrawBox(position, mAiAreaList[i].mSize, 0.0f, color, &matrix);
                }
            }
        }
        if (config.gimmick != 0) {
            for (unsigned int i = 0; i < mGimmickList.size(); i++) {
                if (mGimmickList[i].mEnable != 0 &&
                    (mGimmickList[i].mPosition - camera.GetPosition()).GetSquareLength() < limit &&
                    IsSphereVisible(frustum, mGimmickList[i].mPosition, 5.0f)) {
                    atn::DrawHelper::instance_->DrawCylinderArrow(
                        mGimmickList[i].mPosition.x, mGimmickList[i].mPosition.y, mGimmickList[i].mPosition.z, 0.0f,
                        5.0f, 3.0f, mGimmickList[i].mRotationY, 12, 0xFF8000FF);
                }
            }
        }
        if (config.cameraBox != 0) {
            for (unsigned int i = 0; i < mCameraBoxList.size(); i++) {
                if (mCameraBoxList[i].mEnable != 0) {
                    atn::Matrix3x4 matrix = atn::RotMatrix('y', mCameraBoxList[i].mRotationY);
                    atn::Vector3 position = mCameraBoxList[i].mPosition;
                    position.y += mCameraBoxList[i].mSize.y;
                    if (IsSphereVisible(frustum, position, mCameraBoxList[i].mSize.GetLength())) {
                        atn::DrawHelper::instance_->DrawBox(position, mCameraBoxList[i].mSize, 0.0f, 0xFFFF8000,
                                                            &matrix);
                    }
                }
            }
        }
        if (config.bgmBox != 0) {
            for (unsigned int i = 0; i < mBgmBoxList.size(); i++) {
                if (mBgmBoxList[i].mEnable != 0) {
                    atn::Matrix3x4 matrix = atn::RotMatrix('y', mBgmBoxList[i].mRotationY);
                    atn::Vector3 position = mBgmBoxList[i].mPosition;
                    position.y += mBgmBoxList[i].mSize.y;
                    if (IsSphereVisible(frustum, position, mBgmBoxList[i].mSize.GetLength())) {
                        atn::DrawHelper::instance_->DrawBox(position, mBgmBoxList[i].mSize, 0.0f, 0xFF80FF00, &matrix);
                    }
                }
            }
        }
    }
    for (unsigned int i = 0; i < mConstrainModelList.size(); i++) {
        const gs::ConstrainModel& model = mConstrainModelList[i];
        if (model.mVisible != 0 && model.mTask != 0 && !model.mTask->IsFreezeTask() && model.mMatrix != 0) {
            model.mModel->DrawRegister();
        }
    }
}

void GameScene::ReadLocation(gs::BaseLocation& location, atn::Csv& csv) {
    location.mId = atoi(csv.GetNextCell());
    location.mPosition.x = atn::atof(csv.GetNextCell());
    location.mPosition.y = atn::atof(csv.GetNextCell());
    location.mPosition.z = atn::atof(csv.GetNextCell());
}

void GameScene::ReadPointCondition(gs::PointCondition& condition, atn::Csv& csv) {
    condition.mEnabled = atoi(csv.GetNextCell());
    condition.mType = atoi(csv.GetNextCell());
    condition.mFlagNo = atoi(csv.GetNextCell());
    condition.mValue = atoi(csv.GetNextCell());
}

void GameScene::ReadPointCondition(gs::PointConditionSub& condition, atn::Csv& csv) {
    condition.mEnabled = atoi(csv.GetNextCell());
    condition.mStart = atoi(csv.GetNextCell());
    condition.mEnd = atoi(csv.GetNextCell());
    if (condition.mStart < 0 || condition.mEnd <= 0 || condition.mStart > condition.mEnd) {
        condition.mEnabled = 0;
    }
}

typedef boost::tokenizer<boost::char_separator<char> > Tokenizer;

// Matrix that LoadScene fills with the connections of the points. The names are descriptive.
template <typename T>
class ConnectMatrix {
public:
    ConnectMatrix() : mData(0), mRows(0), mColumns(0) {}
    ~ConnectMatrix() {
        if (mData != 0) {
            delete[] mData;
        }
    }

    void Create(int rows, int columns) {
        if (mData != 0) {
            delete[] mData;
        }
        mRows = rows;
        mColumns = columns;
        mData = new (MEMORY_TAG_0, "", "", 0) T[rows * columns];
    }

    T* operator[](int row) { return &mData[row * mColumns]; }

private:
    T* mData;      // +0x00
    int mRows;     // +0x04
    int mColumns;  // +0x08
};

// Index of the element with the id, -1 if there is none. 0x803C5FE4 and 0x803C6028; the name is descriptive.
template <typename T>
int FindIndex(const atn::SimpleArray<T>& list, int id) {
    for (unsigned int i = 0; i < list.size(); i++) {
        if (id == list[i].mId) {
            return i;
        }
    }
    return -1;
}

template <typename T>
T* GameScene::FindById(atn::SimpleArray<T>& points, int id) {
    for (unsigned int i = 0; i < points.size(); i++) {
        if (id == points[i].mId) {
            return &points[i];
        }
    }
    return 0;
}

template <typename T>
void GameScene::LoadPointGroup(atn::SimpleArray<gs::PointGroup<T> >& groups, atn::SimpleArray<T>& points,
                               atn::Csv& csv) {
    unsigned int index = 0;
    if (groups.GetData() == 0) {
        groups.Create(atoi(csv.GetNextCell()), MEMORY_TAG_1, "ScenePointGroup");
    } else {
        index = groups.size();
        groups.Resize(index + atoi(csv.GetNextCell()), MEMORY_TAG_1, "ScenePointGroup");
    }
    while (csv.NextLine()) {
        std::string word(csv.GetNextCell());
        if (word == "end") {
            break;
        }
        if (word[0] == ';') {
            continue;
        }
        ReadLocation(groups[index], csv);
        int pointNum = 0;
        memset(groups[index].mPoints, 0, sizeof(groups[index].mPoints));
        std::string list(csv.GetNextCell());
        Tokenizer tokens(list, boost::char_separator<char>(":"));
        for (Tokenizer::iterator it = tokens.begin(); it != tokens.end(); ++it) {
            T* point = FindById(points, atoi(it->c_str()));
            if (point != 0) {
                groups[index].mPoints[pointNum] = point;
                pointNum++;
                if (pointNum >= 32) {
                    break;
                }
            }
        }
        groups[index].mLeader = FindById(points, atoi(csv.GetNextCell()));
        index++;
    }
}

template <typename T>
void GameScene::LoadCharaPointGroup(atn::SimpleArray<gs::CharaPointGroup<T> >& groups, atn::SimpleArray<T>& points,
                                    atn::Csv& csv) {
    unsigned int index = 0;
    if (groups.GetData() == 0) {
        groups.Create(atoi(csv.GetNextCell()), MEMORY_TAG_1, "SceneCharaGroup");
    } else {
        index = groups.size();
        groups.Resize(index + atoi(csv.GetNextCell()), MEMORY_TAG_1, "SceneCharaGroup");
    }
    while (csv.NextLine()) {
        std::string word(csv.GetNextCell());
        if (word == "end") {
            break;
        }
        if (word[0] == ';') {
            continue;
        }
        ReadLocation(groups[index], csv);
        int pointNum = 0;
        memset(groups[index].mPoints, 0, sizeof(groups[index].mPoints));
        std::string list(csv.GetNextCell());
        Tokenizer tokens(list, boost::char_separator<char>(":"));
        for (Tokenizer::iterator it = tokens.begin(); it != tokens.end(); ++it) {
            T* point = FindById(points, atoi(it->c_str()));
            if (point != 0) {
                groups[index].mPoints[pointNum] = point;
                pointNum++;
                if (pointNum >= 32) {
                    break;
                }
            }
        }
        groups[index].mLeaderId = atoi(csv.GetNextCell());
        groups[index].mLeader = FindById(points, groups[index].mLeaderId);
        groups[index].mAIType = atoi(csv.GetNextCell());
        csv.GetNextCell();
        groups[index].mPageMode = atoi(csv.GetNextCell());
        index++;
    }
}

template <typename T>
void GameScene::LoadCharaPoint(atn::SimpleArray<T>& list, atn::Csv& csv, int no) {
    unsigned int base = 0;
    if (list.GetData() == 0) {
        list.Create(atoi(csv.GetNextCell()), MEMORY_TAG_1, "SceneCharaPoint");
    } else {
        base = list.size();
        list.Resize(base + atoi(csv.GetNextCell()), MEMORY_TAG_1, "SceneCharaPoint");
    }
    unsigned int index = base;
    while (csv.NextLine()) {
        std::string word(csv.GetNextCell());
        if (word == "end") {
            break;
        }
        if (word[0] == ';') {
            continue;
        }
        list[index].mNumber = base + atoi(word.c_str());
        ReadLocation(list[index], csv);
        list[index].mRotationY = atn::atof(csv.GetNextCell());
        list[index].mFlag = atoi(csv.GetNextCell());
        list[index].mAiNo = atoi(csv.GetNextCell());
        list[index].mCharaId = atoi(csv.GetNextCell());
        std::string text(csv.GetNextCell());
        std::vector<int> scripts;
        Tokenizer tokens(text, boost::char_separator<char>(":"));
        for (Tokenizer::iterator it = tokens.begin(); it != tokens.end(); ++it) {
            scripts.push_back(atoi(it->c_str()));
        }
        list[index].mPages.Create(scripts.size(), MEMORY_TAG_3, "SceneScript");
        for (unsigned int i = 0; i < scripts.size(); i++) {
            if (no > 0) {
                scripts[i] += no * 10000;
            }
            list[index].mPages[i] = scripts[i];
        }
        csv.GetNextCell();
        list[index].mPageAiNo = atoi(csv.GetNextCell());
        list[index].mWaitMotionNo = atoi(csv.GetNextCell());
        strncpy(list[index].mUserData, csv.GetNextCell(), sizeof(list[index].mUserData) - 1);
        list[index].mUserData[sizeof(list[index].mUserData) - 1] = '\0';
        list[index].mFlags = atoi(csv.GetNextCell());
        for (int i = 0; i < 3; i++) {
            list[index].mUnk130[i] = atoi(csv.GetNextCell());
        }
        list[index].mPageMode = atoi(csv.GetNextCell());
        index++;
    }
}

void GameScene::LoadScene(const char* text, unsigned int size, int no) {
    atn::Csv csv(text, size);
    std::string word;
    int version = 0;
    unsigned int eventBox = 0;
    unsigned int eventSphere = 0;
    do {
        word = csv.GetNextCell();
        if (word == "begin") {
            word = csv.GetNextCell();
            if (word == "Header" && no <= 0) {
                while (csv.NextLine()) {
                    word = csv.GetNextCell();
                    if (word == "end") {
                        break;
                    }
                    if (word == "Version") {
                        version = atoi(csv.GetNextCell());
                    }
                }
            } else if (word == "MainSetting") {
                while (csv.NextLine()) {
                    word = csv.GetNextCell();
                    if (word == "end") {
                        break;
                    }
                    if (word == "NpcNum" && no <= 0) {
                        mNpcNum = atoi(csv.GetNextCell());
                    } else if (word == "EnemyNum" && no <= 0) {
                        mEnemyNum = atoi(csv.GetNextCell());
                    } else if (word == "PlayerStartPoint" && no <= 0) {
                        mPlayerStartPoint = atoi(csv.GetNextCell());
                    } else if (word == "NpcAiNum" && no <= 0) {
                        mNpcAiList.Create(atoi(csv.GetNextCell()), MEMORY_TAG_3, "NpcAi");
                        for (unsigned int i = 0; i < mNpcAiList.size(); i++) {
                            if (!csv.NextLine()) {
                                break;
                            }
                            word = csv.GetNextCell();
                            if (word[0] == ';') {
                                i--;
                                continue;
                            }
                            mNpcAiList[i].mAiNo = atoi(csv.GetNextCell());
                            mNpcAiList[i].mNum = atoi(csv.GetNextCell());
                            mNpcAiList[i].mMoveSpeed = atn::atof(csv.GetNextCell());
                            mNpcAiList[i].mCharaId = atoi(csv.GetNextCell());
                            mNpcAiList[i].mAreaID = atoi(csv.GetNextCell());
                            mNpcAiList[i].mChapterMin = atoi(csv.GetNextCell());
                            mNpcAiList[i].mChapterMax = atoi(csv.GetNextCell());
                        }
                    } else if (word == "ConstrainModelNum") {
                        unsigned int index = 0;
                        if (mConstrainModelList.GetData() == 0) {
                            mConstrainModelList.Create(atoi(csv.GetNextCell()), MEMORY_TAG_3, "SceneCosntrainModel");
                        } else {
                            index = mConstrainModelList.size();
                            mConstrainModelList.Resize(index + atoi(csv.GetNextCell()), MEMORY_TAG_3,
                                                       "SceneCosntrainModel");
                        }
                        for (; index < mConstrainModelList.size(); index++) {
                            if (!csv.NextLine()) {
                                break;
                            }
                            word = csv.GetNextCell();
                            if (word[0] == ';') {
                                index--;
                                continue;
                            }
                            mConstrainModelList[index].mId = atoi(word.c_str());
                            mConstrainModelList[index].mModel = new (MEMORY_TAG_12, "", "", 0) atn::Model(0x100, 0x20);
                            mConstrainModelList[index].mModel->LoadRequest(csv.GetNextCell(), 0);
                        }
                    }
                }

            } else if (word == "WarpPoint") {
                word = csv.GetNextCell();
                unsigned int base = 0;
                if (mWarpPointList.GetData() == 0) {
                    mWarpPointList.Create(atoi(word.c_str()), MEMORY_TAG_3, "SceneWarpPoint");
                } else {
                    base = mWarpPointList.size();
                    mWarpPointList.Resize(base + atoi(word.c_str()), MEMORY_TAG_3, "SceenWarpPoint");
                }
                unsigned int index = base;
                while (csv.NextLine()) {
                    word = csv.GetNextCell();
                    if (word == "end") {
                        break;
                    }
                    if (word[0] == ';') {
                        continue;
                    }
                    mWarpPointList[index].mNumber = base + atoi(word.c_str());
                    ReadLocation(mWarpPointList[index], csv);
                    mWarpPointList[index].mRotationY = atn::atof(csv.GetNextCell());
                    ReadPointCondition(mWarpPointList[index].mCondition, csv);
                    mWarpPointList[index].mEnable = 1;
                    index++;
                }
            } else if (word == "NpcSetPoint") {
                LoadCharaPoint(mNpcSetPointList, csv, no);
            } else if (word == "EnemySetPoint") {
                LoadCharaPoint(mEnemySetPointList, csv, no);
            } else if (word == "FriendSetPoint") {
                LoadCharaPoint(mFriendSetPointList, csv, no);
            } else if (word == "MovePoint" && no <= 0) {
                word = csv.GetNextCell();
                mMovePointNum = atoi(word.c_str());
                mMovePointList.Create(mMovePointNum, MEMORY_TAG_3, "SceneMovePoint");
                unsigned int index = 0;
                while (csv.NextLine()) {
                    word = csv.GetNextCell();
                    if (word == "end") {
                        break;
                    }
                    if (word[0] == ';') {
                        continue;
                    }
                    mMovePointList[index].mNumber = atoi(word.c_str());
                    ReadLocation(mMovePointList[index], csv);
                    mMovePointList[index].mRadius = atn::atof(csv.GetNextCell());
                    mMovePointList[index].mFlag = atoi(csv.GetNextCell());
                    mMovePointList[index].mPopular = atoi(csv.GetNextCell());
                    mMovePointList[index].mAreaID = atoi(csv.GetNextCell());
                    gs::PointCondition condition;  // not used
                    ReadPointCondition(condition, csv);
                    mMovePointList[index].mEnable = 1;
                    mMovePointList[index].mBaseAreaID = atoi(csv.GetNextCell());
                    mMovePointList[index].mType = atoi(csv.GetNextCell());
                    index++;
                }
            } else if (word == "HidePoint" && no <= 0) {
                word = csv.GetNextCell();
                mHidePointNum = atoi(word.c_str());
                mHidePointList.Create(mHidePointNum, MEMORY_TAG_3, "SceneHidePoint");
                unsigned int index = 0;
                while (csv.NextLine()) {
                    word = csv.GetNextCell();
                    if (word == "end") {
                        break;
                    }
                    if (word[0] == ';') {
                        continue;
                    }
                    mHidePointList[index].mNumber = atoi(word.c_str());
                    ReadLocation(mHidePointList[index], csv);
                    mHidePointList[index].mCrouch = atoi(csv.GetNextCell());
                    mHidePointList[index].mPeekAt = atoi(csv.GetNextCell());
                    mHidePointList[index].mAreaID = atoi(csv.GetNextCell());
                    ReadPointCondition(mHidePointList[index].mCondition, csv);
                    mHidePointList[index].mEnable = 1;
                    mHidePointList[index].mBaseAreaID = atoi(csv.GetNextCell());
                    mHidePointList[index].mIsPlayerOnly = atoi(csv.GetNextCell());
                    mHidePointList[index].mIsUsed = 0;
                    index++;
                }
            } else if (word == "InteractionPoint" && no <= 0) {
                mInteractionPointList.Create(atoi(csv.GetNextCell()), MEMORY_TAG_3, "SceneInteractPoint");
                unsigned int index = 0;
                while (csv.NextLine()) {
                    word = csv.GetNextCell();
                    if (word == "end") {
                        break;
                    }
                    if (word[0] == ';') {
                        continue;
                    }
                    mInteractionPointList[index].mNumber = atoi(word.c_str());
                    ReadLocation(mInteractionPointList[index], csv);
                    mInteractionPointList[index].mKind = atoi(csv.GetNextCell());
                    ReadPointCondition(mInteractionPointList[index].mCondition, csv);
                    mInteractionPointList[index].mCliffhangKind = atoi(csv.GetNextCell());
                    mInteractionPointList[index].mEnable = 1;
                    index++;
                }
            } else if (word == "AttentionPoint") {
                unsigned int base = 0;
                if (mAttentionPointList.GetData() == 0) {
                    mAttentionPointList.Create(atoi(csv.GetNextCell()), MEMORY_TAG_3, "SceneAttentionPoint");
                } else {
                    base = mAttentionPointList.size();
                    mAttentionPointList.Resize(base + atoi(csv.GetNextCell()), MEMORY_TAG_3, "SceneAttentionPoint");
                }
                unsigned int index = base;
                while (csv.NextLine()) {
                    word = csv.GetNextCell();
                    if (word == "end") {
                        break;
                    }
                    if (word[0] == ';') {
                        continue;
                    }
                    mAttentionPointList[index].mNumber = base + atoi(word.c_str());
                    ReadLocation(mAttentionPointList[index], csv);
                    mAttentionPointList[index].mRadius = atn::atof(csv.GetNextCell());
                    mAttentionPointList[index].mPopular = atoi(csv.GetNextCell());
                    ReadPointCondition(mAttentionPointList[index].mCondition, csv);
                    mAttentionPointList[index].mLinkId = atoi(csv.GetNextCell());
                    ReadPointCondition(mAttentionPointList[index].mConditionSub, csv);
                    mAttentionPointList[index].mEnable = 1;
                    index++;
                }
            } else if (word == "EventBox") {
                eventBox = 0;
                if (mEventBoxList.GetData() == 0) {
                    mEventBoxList.Create(atoi(csv.GetNextCell()), MEMORY_TAG_3, "SceneEventBox");
                } else {
                    eventBox = mEventBoxList.size();
                    mEventBoxList.Resize(eventBox + atoi(csv.GetNextCell()), MEMORY_TAG_3, "SceneEventBox");
                }
                unsigned int index = eventBox;
                while (csv.NextLine()) {
                    word = csv.GetNextCell();
                    if (word == "end") {
                        break;
                    }
                    if (word[0] == ';') {
                        continue;
                    }
                    gs::EventBox& box = mEventBoxList[index];
                    box.mNumber = eventBox + atoi(word.c_str());
                    ReadLocation(box, csv);
                    box.mRotationY = atn::atof(csv.GetNextCell());
                    csv.GetNextCell();
                    box.mSize.x = atn::atof(csv.GetNextCell());
                    box.mSize.y = atn::atof(csv.GetNextCell());
                    box.mSize.z = atn::atof(csv.GetNextCell());
                    std::string list(csv.GetNextCell());
                    std::vector<int> scripts;
                    Tokenizer tokens(list, boost::char_separator<char>(":"));
                    for (Tokenizer::iterator it = tokens.begin(); it != tokens.end(); ++it) {
                        scripts.push_back(atoi(it->c_str()));
                    }
                    box.mPages.Create(scripts.size(), MEMORY_TAG_3, "SceneScript");
                    for (unsigned int i = 0; i < scripts.size(); i++) {
                        if (no > 0) {
                            scripts[i] += no * 10000;
                        }
                        box.mPages[i] = scripts[i];
                    }
                    box.mParent = atoi(csv.GetNextCell());
                    box.mHasTreasure = atoi(csv.GetNextCell()) == 1;
                    box.mAttribute = atoi(csv.GetNextCell());
                    box.mAttributeId = atoi(csv.GetNextCell());
                    box.mTreasureNo = atoi(csv.GetNextCell());
                    box.mIsFrontOnly = atoi(csv.GetNextCell());
                    box.mPageMode = atoi(csv.GetNextCell());
                    index++;
                }
            } else if (word == "EventSphere") {
                eventSphere = 0;
                if (mEventSphereList.GetData() == 0) {
                    mEventSphereList.Create(atoi(csv.GetNextCell()), MEMORY_TAG_3, "SceneEventSphere");
                } else {
                    eventSphere = mEventSphereList.size();
                    mEventSphereList.Resize(eventSphere + atoi(csv.GetNextCell()), MEMORY_TAG_3, "SceneEventSphere");
                }
                unsigned int index = eventSphere;
                while (csv.NextLine()) {
                    word = csv.GetNextCell();
                    if (word == "end") {
                        break;
                    }
                    if (word[0] == ';') {
                        continue;
                    }
                    gs::EventSphere& sphere = mEventSphereList[index];
                    sphere.mNumber = eventSphere + atoi(word.c_str());
                    ReadLocation(sphere, csv);
                    sphere.mRadius = atn::atof(csv.GetNextCell());
                    csv.GetNextCell();
                    std::string list(csv.GetNextCell());
                    std::vector<int> scripts;
                    Tokenizer tokens(list, boost::char_separator<char>(":"));
                    for (Tokenizer::iterator it = tokens.begin(); it != tokens.end(); ++it) {
                        scripts.push_back(atoi(it->c_str()));
                    }
                    sphere.mPages.Create(scripts.size(), MEMORY_TAG_3, "SceneScript");
                    for (unsigned int i = 0; i < scripts.size(); i++) {
                        if (no > 0) {
                            scripts[i] += no * 10000;
                        }
                        sphere.mPages[i] = scripts[i];
                    }
                    sphere.mParent = atoi(csv.GetNextCell());
                    csv.GetNextCell();
                    csv.GetNextCell();
                    sphere.mPageMode = atoi(csv.GetNextCell());
                    index++;
                }
            } else if (word == "AiArea" && no <= 0) {
                mAiAreaList.Create(atoi(csv.GetNextCell()), MEMORY_TAG_3, "SceneAiArea");
                unsigned int index = 0;
                while (csv.NextLine()) {
                    word = csv.GetNextCell();
                    if (word == "end") {
                        break;
                    }
                    if (word[0] == ';') {
                        continue;
                    }
                    mAiAreaList[index].mNumber = atoi(word.c_str());
                    ReadLocation(mAiAreaList[index], csv);
                    mAiAreaList[index].mRotationY = atn::atof(csv.GetNextCell());
                    csv.GetNextCell();
                    mAiAreaList[index].mSize.x = atn::atof(csv.GetNextCell());
                    mAiAreaList[index].mSize.y = atn::atof(csv.GetNextCell());
                    mAiAreaList[index].mSize.z = atn::atof(csv.GetNextCell());
                    mAiAreaList[index].mAreaID = atoi(csv.GetNextCell());
                    mAiAreaList[index].mShootAreaID = atoi(csv.GetNextCell());
                    mAiAreaList[index].mIsBaseArea = atoi(csv.GetNextCell()) == 1;
                    index++;
                }
            } else if (word == "MovePointGroup") {
                LoadPointGroup(mMovePointGroupList, mMovePointList, csv);
            } else if (word == "HidePointGroup") {
                LoadPointGroup(mHidePointGroupList, mHidePointList, csv);
            } else if (word == "WarpPointGroup") {
                LoadPointGroup(mWarpPointGroupList, mWarpPointList, csv);
            } else if (word == "NpcGroup") {
                // The groups of the npcs are not used.
            } else if (word == "EnemyGroup") {
                LoadCharaPointGroup(mEnemyGroupList, mEnemySetPointList, csv);
            } else if (word == "FriendGroup") {
                LoadCharaPointGroup(mFriendGroupList, mFriendSetPointList, csv);
            } else if (word == "Gimmick") {
                word = csv.GetNextCell();
                unsigned int base = 0;
                if (mGimmickList.GetData() == 0) {
                    mGimmickList.Create(atoi(word.c_str()), MEMORY_TAG_3, "SceneGimmick");
                } else {
                    base = mGimmickList.size();
                    mGimmickList.Resize(base + atoi(word.c_str()), MEMORY_TAG_3, "SceneGimmick");
                }
                unsigned int index = base;
                while (csv.NextLine()) {
                    word = csv.GetNextCell();
                    if (word == "end") {
                        break;
                    }
                    if (word[0] == ';') {
                        continue;
                    }
                    mGimmickList[index].mNumber = base + atoi(word.c_str());
                    ReadLocation(mGimmickList[index], csv);
                    mGimmickList[index].mRotationY = atn::atof(csv.GetNextCell());
                    csv.GetNextCell();
                    mGimmickList[index].mGimmickId = atoi(csv.GetNextCell());
                    mGimmickList[index].mNo = atoi(csv.GetNextCell());
                    for (int i = 0; i < 8; i++) {
                        mGimmickList[index].mIntParams[i] = atoi(csv.GetNextCell());
                    }
                    for (int i = 0; i < 8; i++) {
                        mGimmickList[index].mFloatParams[i] = atn::atof(csv.GetNextCell());
                    }
                    ReadPointCondition(mGimmickList[index].mCondition, csv);
                    ReadPointCondition(mGimmickList[index].mConditionSub, csv);
                    mGimmickList[index].mEnable = 1;
                    index++;
                }
            } else if (word == "CameraBox") {
                word = csv.GetNextCell();
                unsigned int base = 0;
                if (mCameraBoxList.GetData() == 0) {
                    mCameraBoxList.Create(atoi(word.c_str()), MEMORY_TAG_3, "SceneCameraBox");
                } else {
                    base = mCameraBoxList.size();
                    mCameraBoxList.Resize(base + atoi(word.c_str()), MEMORY_TAG_3, "SceneCameraBox");
                }
                unsigned int index = base;
                while (csv.NextLine()) {
                    word = csv.GetNextCell();
                    if (word == "end") {
                        break;
                    }
                    if (word[0] == ';') {
                        continue;
                    }
                    mCameraBoxList[index].mNumber = base + atoi(word.c_str());
                    ReadLocation(mCameraBoxList[index], csv);
                    mCameraBoxList[index].mRotationY = atn::atof(csv.GetNextCell());
                    csv.GetNextCell();
                    mCameraBoxList[index].mSize.x = atn::atof(csv.GetNextCell());
                    mCameraBoxList[index].mSize.y = atn::atof(csv.GetNextCell());
                    mCameraBoxList[index].mSize.z = atn::atof(csv.GetNextCell());
                    ReadPointCondition(mCameraBoxList[index].mCondition, csv);
                    mCameraBoxList[index].mCameraId = atoi(csv.GetNextCell());
                    mCameraBoxList[index].mCameraFadeFrame = atoi(csv.GetNextCell());
                    mCameraBoxList[index].mCameraKind = atoi(csv.GetNextCell());
                    mCameraBoxList[index].mViewDistance = atoi(csv.GetNextCell());
                    mCameraBoxList[index].mFlags = atoi(csv.GetNextCell());
                    ReadPointCondition(mCameraBoxList[index].mConditionSub, csv);
                    mCameraBoxList[index].mEnable = 1;
                    index++;
                }
            } else if (word == "BgmBox") {
                word = csv.GetNextCell();
                unsigned int base = 0;
                if (mBgmBoxList.GetData() == 0) {
                    mBgmBoxList.Create(atoi(word.c_str()), MEMORY_TAG_3, "SceneBgmBox");
                } else {
                    base = mBgmBoxList.size();
                    mBgmBoxList.Resize(base + atoi(word.c_str()), MEMORY_TAG_3, "SceneBgmBox");
                }
                unsigned int index = base;
                while (csv.NextLine()) {
                    word = csv.GetNextCell();
                    if (word == "end") {
                        break;
                    }
                    if (word[0] == ';') {
                        continue;
                    }
                    mBgmBoxList[index].mNumber = base + atoi(word.c_str());
                    ReadLocation(mBgmBoxList[index], csv);
                    mBgmBoxList[index].mRotationY = atn::atof(csv.GetNextCell());
                    csv.GetNextCell();
                    mBgmBoxList[index].mSize.x = atn::atof(csv.GetNextCell());
                    mBgmBoxList[index].mSize.y = atn::atof(csv.GetNextCell());
                    mBgmBoxList[index].mSize.z = atn::atof(csv.GetNextCell());
                    ReadPointCondition(mBgmBoxList[index].mCondition, csv);
                    mBgmBoxList[index].mBgmNo = atoi(csv.GetNextCell());
                    mBgmBoxList[index].mVolume = atn::atof(csv.GetNextCell());
                    mBgmBoxList[index].mFrame = atoi(csv.GetNextCell());
                    ReadPointCondition(mBgmBoxList[index].mConditionSub, csv);
                    mBgmBoxList[index].mEnable = 1;
                    index++;
                }
            } else if (word == "MovePointConnection" && no <= 0) {
                ConnectMatrix<unsigned short> matrix;
                matrix.Create(mMovePointNum, mMovePointNum);
                int row = 0;
                while (csv.NextLine()) {
                    word = csv.GetNextCell();
                    if (word == "end") {
                        break;
                    }
                    if (word[0] == ';') {
                        continue;
                    }
                    for (int i = 0; i < mMovePointNum; i++) {
                        matrix[row][i] = atoi(csv.GetNextCell());
                    }
                    row++;
                }
                atn::MemoryManager::Instance()->SetAllocMode(1, 0x20);
                mPointConnectList.Create(mMovePointNum, MEMORY_TAG_3, "ScenePointConnect");
                for (unsigned int i = 0; i < mPointConnectList.size(); i++) {
                    mPointConnectList[i].SetRow(matrix[i], mPointConnectList.size());
                }
                atn::MemoryManager::Instance()->ResetAllocMode();
            } else if (word == "MovePointConnectionPack" && no <= 0) {
                mPointConnectList.Create(mMovePointNum, MEMORY_TAG_3, "ScenePointConnect");
                unsigned int index = 0;
                while (csv.NextLine()) {
                    word = csv.GetNextCell();
                    if (word == "end") {
                        break;
                    }
                    if (word[0] == ';') {
                        continue;
                    }
                    mPointConnectList[index].ReadRow(csv, mMovePointNum);
                    index++;
                }
            } else if (word == "HideVsHideConnection" && no <= 0) {
                if (version >= 7) {
                    std::vector<gs::HidePointConnectCenter> walls;
                    std::vector<gs::HidePointConnect> ways;
                    while (csv.NextLine()) {
                        word = csv.GetNextCell();
                        if (word == "end") {
                            break;
                        }
                        if (word[0] == ';') {
                            continue;
                        }
                        atoi(csv.GetCurrentCell());
                        int from = atoi(csv.GetNextCell());
                        int to = atoi(csv.GetNextCell());
                        int flags = atoi(csv.GetNextCell());
                        if ((flags & gs::HidePointConnect::CONNECTION_WALL) == gs::HidePointConnect::CONNECTION_WALL) {
                            gs::HidePointConnectCenter wall;
                            wall.mFrom = from;
                            wall.mTo = to;
                            wall.mEnable = 1;
                            wall.mCenter = (mHidePointList[from].mPosition + mHidePointList[to].mPosition) * 0.5f;
                            walls.push_back(wall);
                        }
                        if ((flags & gs::HidePointConnect::CONNECTION_WAY) == gs::HidePointConnect::CONNECTION_WAY) {
                            gs::HidePointConnect way;
                            way.mFrom = from;
                            way.mTo = to;
                            way.mEnable = 1;
                            ways.push_back(way);
                        }
                    }
                    mHideWallList.Create(walls.size(), MEMORY_TAG_3, "ScenePointConnect");
                    for (unsigned int i = 0; i < walls.size(); i++) {
                        mHideWallList[i] = walls[i];
                    }
                    mHideWayList.Create(ways.size(), MEMORY_TAG_3, "ScenePointConnect");
                    for (unsigned int i = 0; i < ways.size(); i++) {
                        mHideWayList[i] = ways[i];
                    }
                } else {
                    word = csv.GetNextCell();
                    ConnectMatrix<unsigned char> matrix;
                    matrix.Create(mHidePointNum, mHidePointNum);
                    int row = 0;
                    while (csv.NextLine()) {
                        word = csv.GetNextCell();
                        if (word == "end") {
                            break;
                        }
                        if (word[0] == ';') {
                            continue;
                        }
                        for (int i = 0; i < mHidePointNum; i++) {
                            matrix[row][i] = atoi(csv.GetNextCell());
                        }
                        row++;
                    }
                    std::vector<gs::HidePointConnectCenter> walls;
                    std::vector<gs::HidePointConnect> ways;
                    for (unsigned int i = 0; i < mHidePointList.size(); i++) {
                        for (unsigned int j = 0; j < mHidePointList.size(); j++) {
                            if ((matrix[i][j] & 1) == 1) {
                                gs::HidePointConnectCenter wall;
                                wall.mFrom = i;
                                wall.mTo = j;
                                wall.mEnable = 1;
                                wall.mCenter = (mHidePointList[i].mPosition + mHidePointList[j].mPosition) * 0.5f;
                                walls.push_back(wall);
                            }
                            if ((matrix[i][j] & 4) == 4) {
                                gs::HidePointConnect way;
                                way.mFrom = i;
                                way.mTo = j;
                                way.mEnable = 1;
                                ways.push_back(way);
                            }
                        }
                    }
                    mHideWallList.Create(walls.size(), MEMORY_TAG_3, "ScenePointConnect");
                    for (unsigned int i = 0; i < walls.size(); i++) {
                        mHideWallList[i] = walls[i];
                    }
                    mHideWayList.Create(ways.size(), MEMORY_TAG_3, "ScenePointConnect");
                    for (unsigned int i = 0; i < ways.size(); i++) {
                        mHideWayList[i] = ways[i];
                    }
                }
            } else if (word == "InteractionConnection" && no <= 0) {
                mInteractionConnectionList.Create(atoi(csv.GetNextCell()), MEMORY_TAG_3, "ScenePointConnect");
                unsigned int index = 0;
                while (csv.NextLine()) {
                    word = csv.GetNextCell();
                    if (word == "end") {
                        break;
                    }
                    if (word[0] == ';') {
                        continue;
                    }
                    mInteractionConnectionList[index].mFrom = atoi(word.c_str());
                    mInteractionConnectionList[index].mTo = atoi(csv.GetNextCell());
                    index++;
                }
            } else if (word == "EventIdList") {
                int num = atoi(csv.GetNextCell());
                int index = 0;
                if (mEventIdList.GetData() == 0) {
                    mEventIdList.Create(num, MEMORY_TAG_3, "SceneEventIdList");
                } else {
                    index = mEventIdList.size();
                    mEventIdList.Resize(index + num, MEMORY_TAG_3, "SceneEventIdList");
                }
                if (csv.NextLine()) {
                    for (; index < (int)mEventIdList.size(); index++) {
                        mEventIdList[index] = abs(atoi(csv.GetNextCell()));
                    }
                }
            }
        }
    } while (csv.NextLine());

    for (unsigned int i = eventBox; i < mEventBoxList.size(); i++) {
        if (mEventBoxList[i].mParent > 0) {
            mEventBoxList[i].mParent = FindIndex(mEventBoxList, mEventBoxList[i].mParent);
        } else {
            mEventBoxList[i].mParent = -1;
        }
    }
    for (unsigned int i = eventSphere; i < mEventSphereList.size(); i++) {
        if (mEventSphereList[i].mParent > 0) {
            mEventSphereList[i].mParent = FindIndex(mEventSphereList, mEventSphereList[i].mParent);
        } else {
            mEventSphereList[i].mParent = -1;
        }
    }
}


void GameScene::CreateTeams() {
    int teamNo = 0;
    int count = 0;
    for (unsigned int i = 0; i < mFriendGroupList.size(); i++) {
        int mode = mFriendGroupList[i].mPageMode;
        if (CheckBits(mode)) {
            count++;
        }
    }
    mFriendTeamList.Create(count, MEMORY_TAG_3, "");
    for (unsigned int i = 0; i < mFriendGroupList.size(); i++) {
        int mode = mFriendGroupList[i].mPageMode;
        if (CheckBits(mode)) {
            const gs::CharaPointGroup<gs::NpcSetPoint>& group = mFriendGroupList[i];
            gs::CharaTeam& team = mFriendTeamList[teamNo];
            team.mType = CharaTask::TYPE_FRIEND;
            team.mId = group.mId;
            memset(team.mMembers, 0, sizeof(team.mMembers));
            unsigned int j = 0;
            for (; group.mPoints[j] != 0; j++) {
                team.mMembers[j] = PlayerManager::instance_->FindByScriptId(group.mPoints[j]->mId);
            }
            if (group.mLeader != 0) {
                team.mLeader = PlayerManager::instance_->FindByScriptId(group.mLeader->mId);
            } else if (group.mLeaderId == -1) {
                PlayerTask* player = PlayerManager::instance_->GetCharaTop();
                if (j < 32) {
                    team.mMembers[j] = player;
                    team.mLeader = player;
                }
            } else {
                team.mLeader = 0;
            }
            team.mAIType = group.mAIType;
            teamNo++;
        }
    }
    if (mFriendTeamList.size() == 0) {
        mFriendTeamList.Create(1, MEMORY_TAG_3, "");
        mFriendTeamList[0].mType = CharaTask::TYPE_FRIEND;
        mFriendTeamList[0].mId = 1;
        memset(mFriendTeamList[0].mMembers, 0, sizeof(mFriendTeamList[0].mMembers));
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        mFriendTeamList[0].mMembers[0] = player;
        mFriendTeamList[0].mLeader = player;
    }

    teamNo = 0;
    count = 0;
    for (unsigned int i = 0; i < mEnemyGroupList.size(); i++) {
        int mode = mEnemyGroupList[i].mPageMode;
        if (CheckBits(mode)) {
            count++;
        }
    }
    mEnemyTeamList.Create(count, MEMORY_TAG_3, "");
    for (unsigned int i = 0; i < mEnemyGroupList.size(); i++) {
        int mode = mEnemyGroupList[i].mPageMode;
        if (CheckBits(mode)) {
            const gs::CharaPointGroup<gs::NpcSetPoint>& group = mEnemyGroupList[i];
            gs::CharaTeam& team = mEnemyTeamList[teamNo];
            team.mType = CharaTask::TYPE_ENEMY;
            team.mId = group.mId;
            memset(team.mMembers, 0, sizeof(team.mMembers));
            for (unsigned int j = 0; group.mPoints[j] != 0; j++) {
                team.mMembers[j] = EnemyManager::instance_->FindByScriptId(group.mPoints[j]->mId);
            }
            if (group.mLeader != 0) {
                team.mLeader = EnemyManager::instance_->FindByScriptId(group.mLeader->mId);
            } else {
                team.mLeader = 0;
            }
            team.mAIType = group.mAIType;
            teamNo++;
        }
    }
}

void GameScene::CreateGimmicks() {
    if (mMap != 0) {
        for (unsigned int i = 0; i < mGimmickList.size(); i++) {
            GimmickCommon::SetTask(this, &mGimmickList[i]);
        }
        if (mMap->GetMapType() == MapTask::MAP_TYPE_TOWN && GameTask::instance_ != 0) {
            if (mMap->GetMapId() != 3) {
                GimmickCommon::SetTask(this, 60000, 1);
            }
            GimmickCommon::SetTask(this, 61000, 1);
            GimmickCommon::SetTask(this, 64000, 1);
        }
    }
}

void GameScene::CreateTreasureBoxes() {
    // GLOBAL_FLAG_VISITED_SUB_MAPS has the sub ids of the last eight maps, four bits for each.
    int isNew = 0;
    if (GameTask::instance_ != 0) {
        if (GameTask::instance_->mIsDungeonFinished != 0) {
            isNew = 1;
            int visitedMaps = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_VISITED_SUB_MAPS);
            int subId = mMap->GetMapSubId();
            for (int i = 0; i < 8; i++) {
                if (subId == (visitedMaps & 0xF)) {
                    isNew = 0;
                    break;
                }
                visitedMaps >>= 4;
            }
            if (isNew) {
                GameTask::instance_->SetGlobalFlag(
                    GLOBAL_FLAG_VISITED_SUB_MAPS,
                    (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_VISITED_SUB_MAPS) << 4) | (subId & 0xF), 1);
            }
        } else {
            GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_VISITED_SUB_MAPS, 0, 1);
        }
    }

    // BUG: no parent is -1, this also takes the boxes with the parent 0.
    int count = 0;
    for (unsigned int i = 0; i < mEventBoxList.size(); i++) {
        const gs::EventBox& box = mEventBoxList[i];
        if (box.mParent <= 0 && box.mHasTreasure != 0) {
            count++;
        }
    }
    mEventBoxGimmicks.Create(count, MEMORY_TAG_3, "");
    count = 0;
    for (unsigned int i = 0; i < mEventBoxList.size(); i++) {
        gs::EventBox& box = mEventBoxList[i];
        if (box.mParent <= 0 && box.mHasTreasure != 0) {
            int boxId = box.mId;
            int gimmickId = 21000;
            const db::TreasureTable* param = db::GetTreasureTable(box.mTreasureNo);
            if (param != 0) {
                gimmickId = param->mGimmickNo + 21000;
            }
            GimmickCommon* gimmick = GimmickCommon::SetTask(this, gimmickId, boxId);
            if (gimmick != 0) {
                atn::Vector3 position(0.0f, 0.0f, 2.8f + -box.mSize.z);
                position.Transform(atn::RotMatrix('y', box.mRotationY));
                position += box.mPosition;
                atn::Vector3 rotation(0.0f, box.mRotationY, 0.0f);
                gimmick->SetPosition(position);
                gimmick->SetRotation(rotation);
                gimmick->SetScale(atn::Vector3(1.0f, 1.0f, 1.0f));
                gimmick->Slot24(0, box.mTreasureNo);
                mEventBoxGimmicks[count] = gimmick;
                count++;
                atn::Vector3 size(4.5f, 6.0f, 8.0f);
                atn::Vector3 center(0.0f, 0.0f, 1.0f + (size.z - 2.8f));
                center.Transform(atn::RotMatrix('y', box.mRotationY));
                center += position;
                box.mPosition = center;
                box.mSize = size;
                box.mIsFrontOnly = 0;
                if (gimmickId % 1000 == 1 && isNew && param != 0 && GameTask::instance_ != 0) {
                    GameTask::instance_->SetGlobalFlag(param->mFlagNo, 0, 1);
                }
            }
        }
    }
}

void GameScene::CheckPointConditions() {
    if (GameTask::instance_ == 0) {
        return;
    }
    for (unsigned int i = 0; i < mHidePointList.size(); i++) {
        gs::HidePoint& point = mHidePointList[i];
        point.mEnable = point.mCondition.Check();
    }
    for (unsigned int i = 0; i < mHideWallList.size(); i++) {
        gs::HidePointConnectCenter& connect = mHideWallList[i];
        if (mHidePointList[connect.mFrom].mEnable != 0 && mHidePointList[connect.mTo].mEnable != 0) {
            connect.mEnable = 1;
        } else {
            connect.mEnable = 0;
        }
    }
    for (unsigned int i = 0; i < mHideWayList.size(); i++) {
        gs::HidePointConnect& connect = mHideWayList[i];
        if (mHidePointList[connect.mFrom].mEnable != 0 && mHidePointList[connect.mTo].mEnable != 0) {
            connect.mEnable = 1;
        } else {
            connect.mEnable = 0;
        }
    }
    for (unsigned int i = 0; i < mWarpPointList.size(); i++) {
        gs::WarpPoint& point = mWarpPointList[i];
        point.mEnable = point.mCondition.Check();
    }
    for (unsigned int i = 0; i < mInteractionPointList.size(); i++) {
        gs::InteractionPoint& point = mInteractionPointList[i];
        point.mEnable = point.mCondition.Check();
    }
    for (unsigned int i = 0; i < mAttentionPointList.size(); i++) {
        gs::AttentionPoint& point = mAttentionPointList[i];
        point.mEnable = CheckConditions(point.mCondition, point.mConditionSub);
    }
    for (unsigned int i = 0; i < mGimmickList.size(); i++) {
        gs::GimmickPoint& point = mGimmickList[i];
        point.mEnable = CheckConditions(point.mCondition, point.mConditionSub);
    }
}

void GameScene::SetHideWall(HideWall* wall, const gs::HidePointConnectCenter& connect) const {
    const gs::HidePoint& from = mHidePointList[connect.mFrom];
    const gs::HidePoint& to = mHidePointList[connect.mTo];
    wall->mDirection = (to.mPosition - from.mPosition).GetNormalize();
    wall->mNormal = wall->mDirection.Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
    wall->mStart = from.mPosition;
    wall->mEnd = to.mPosition;
    wall->mKind = from.mCrouch;
    wall->mFlags = 0;
    wall->mFlags |= from.mPeekAt != 0 ? HideWall::FLAG_START_EDGE : 0;
    wall->mFlags |= to.mPeekAt != 0 ? HideWall::FLAG_END_EDGE : 0;
    if (wall->mKind == 1 || wall->mKind == 2) {
        wall->mFlags |= HideWall::FLAG_LOOK_OVER;
    }
    wall->mStartNo = connect.mFrom + 1;
    wall->mEndNo = connect.mTo + 1;
}

int GameScene::FindHideWall(HideWall* wall, const CharaTask* chara, int onlyFront, int pointNo) const {
    atn::ColliResult unused;  // not used in the game either, only its constructor is there
    atn::Vector3 front(0.0f, 0.0f, 1.0f);
    front.Transform(atn::RotMatrix('y', chara->GetRotation().y));
    const gs::HidePointConnectCenter* nearestWall = 0;
    float reach = 4.0f * chara->GetInertia();
    float min = 1e16f;
    pointNo--;
    for (unsigned int i = 0; i < mHideWallList.size(); i++) {
        const gs::HidePointConnectCenter& connect = mHideWallList[i];
        const gs::HidePoint& from = mHidePointList[connect.mFrom];
        const gs::HidePoint& to = mHidePointList[connect.mTo];
        if (connect.mEnable == 0) {
            continue;
        }
        if (pointNo >= 0 && connect.mFrom != pointNo && connect.mTo != pointNo) {
            continue;
        }
        if ((connect.mCenter - chara->mColliSphere.mCenter).GetSquareLength() > 10000.0f) {
            continue;
        }
        atn::Segment segment;
        segment.mStart = from.mPosition;
        segment.mEnd = to.mPosition;
        segment.mStart.y += chara->mColliOffset.y + chara->mColliSphere.mRadius;
        segment.mEnd.y += chara->mColliOffset.y + chara->mColliSphere.mRadius;
        atn::Vector3 direction = segment.mEnd - segment.mStart;
        direction.Normalize();
        atn::Vector3 normal = direction.Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
        float dot = normal.Dot(front);
        if (onlyFront != 0 && dot < 0.5f) {
            continue;
        }
        atn::Sphere sphere;
        sphere = chara->mColliSphere;
        sphere.mRadius = MAX(sphere.mRadius, 16.0f);
        sphere.mRadius += dot * reach;
        atn::Vector3 nearest;
        float squareLength = atn::GetSquareDistance(sphere.mCenter, segment, &nearest);
        if (squareLength < sphere.mRadius * sphere.mRadius && squareLength < min) {
            atn::Vector3 difference = nearest - chara->mColliSphere.mCenter;
            difference.y = 0.0f;
            if (!(difference.GetSquareLength() < 4.0f) && !(difference.GetNormalize().Dot(front) > 0.5f)) {
                continue;
            }
            int hit = 0;
            if (pointNo < 0) {
                atn::ColliResult entry;
                if (atn::ColliList::GetInstance()->FindSegmentHit(
                        &entry, sphere.mCenter, nearest, chara->GetColliMask() | atn::ColliList::QUERY_NO_CHARA, 0,
                        0)) {
                    hit = 1;
                }
                if (fabsf(nearest.y - chara->GetPosition().y) > 8.0f) {
                    hit = 1;
                }
            }
            if (!hit) {
                min = squareLength;
                nearestWall = &connect;
            }
        }
    }
    if (nearestWall != 0) {
        SetHideWall(wall, *nearestWall);
        return 1;
    }
    return 0;
}

int GameScene::FindNextHideWall(HideWall* wall, const CharaTask* chara, int pointIndex, int excludedIndex) const {
    for (unsigned int i = 0; i < mHideWallList.size(); i++) {
        const gs::HidePointConnectCenter& connect = mHideWallList[i];
        if (connect.mEnable == 0 || (connect.mFrom != pointIndex && connect.mTo != pointIndex) ||
            connect.mFrom == excludedIndex || connect.mTo == excludedIndex) {
            continue;
        }
        const gs::HidePoint& from = mHidePointList[connect.mFrom];
        const gs::HidePoint& to = mHidePointList[connect.mTo];
        atn::Vector3 direction = to.mPosition - from.mPosition;
        direction.Normalize();
        atn::Vector3 normal = direction.Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
        if (normal.Dot(atn::GetFront(chara->GetRotation())) < 0.70710677f) {
            continue;
        }
        SetHideWall(wall, connect);
        return 1;
    }
    return 0;
}

int GameScene::FindHideWay(HideWall* wall, CharaTask* chara) {
    int no = chara->mHideStartNo - 1;
    if (chara->FindHideSide() == CharaPointMove::HIDE_SIDE_END) {
        no = chara->mHideEndNo - 1;
    }
    for (unsigned int i = 0; i < mHideWayList.size(); i++) {
        if (mHideWayList[i].mEnable != 0) {
            if (no != mHideWayList[i].mFrom) {
                continue;
            }
            int to = mHideWayList[i].mTo;
            atn::Vector3 direction = mHidePointList[to].mPosition - chara->GetPosition();
            atn::Vector3 side = mHidePointList[to].mPosition - mHidePointList[no].mPosition;
            wall->mDirection = direction;
            wall->mNormal = side.Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
            wall->mStart = mHidePointList[to].mPosition;
            wall->mEnd = mHidePointList[to].mPosition;
            wall->mKind = mHidePointList[to].mCrouch;
            wall->mFlags = 0;
            wall->mFlags |= mHidePointList[to].mPeekAt != 0 ? HideWall::FLAG_START_EDGE : 0;
            wall->mFlags |= mHidePointList[to].mPeekAt != 0 ? HideWall::FLAG_END_EDGE : 0;
            wall->mStartNo = to + 1;
            return 1;
        }
    }
    return 0;
}

int GameScene::StartInteraction(const atn::Vector3& position, const atn::Vector3& direction, CharaTask* chara) {
    atn::Sphere sphere = chara->GetColliSphere(position);
    atn::ColliResult entry;
    atn::Vector3 front = direction;
    front.Normalize();
    for (unsigned int i = 0; i < mInteractionConnectionList.size(); i++) {
        const gs::InteractionPoint& from = mInteractionPointList[mInteractionConnectionList[i].mFrom];
        const gs::InteractionPoint& to = mInteractionPointList[mInteractionConnectionList[i].mTo];
        if (from.mEnable == 0) {
            continue;
        }
        if (chara->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM) {
            if (chara->GetCtrlModeSub() == CharaTask::CTRL_SUB_CHASE_FOLLOW) {
                if (from.mKind != gs::InteractionPoint::KIND_BUMP_HEAD) {
                    continue;
                }
            } else if (from.mKind != gs::InteractionPoint::KIND_FALL_DEAD) {
                continue;
            } else if (!chara->IsEnemy()) {
                continue;
            }
        } else if (from.mKind == gs::InteractionPoint::KIND_FALL_DEAD) {
            continue;
        }
        if ((from.mPosition - sphere.mCenter).GetSquareLength() > 10000.0f) {
            continue;
        }
        atn::Vector3 side = to.mPosition - from.mPosition;
        side.Normalize();
        atn::Vector3 normal;
        switch (from.mKind) {
            case gs::InteractionPoint::KIND_DUCK_UNDER_A:
            case gs::InteractionPoint::KIND_DUCK_UNDER_B:
            case gs::InteractionPoint::KIND_DUCK_JOIST:
            case gs::InteractionPoint::KIND_CLIMB_DECK:
                normal = side.Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
                if (front.Dot(normal) < 0.7f) {
                    continue;
                }
                break;
            case gs::InteractionPoint::KIND_FALL_DEAD:
                normal = side.Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
                if (front.Dot(normal) < 0.6f) {
                    continue;
                }
                break;
            case gs::InteractionPoint::KIND_ALLEY_WAY:
            case gs::InteractionPoint::KIND_CONSTRICT:
            case gs::InteractionPoint::KIND_BUMP_HEAD:
            case gs::InteractionPoint::KIND_STEP_ON:
            case gs::InteractionPoint::KIND_THROUGH_ROPE:
                normal = side;
                if (fabsf(front.Dot(normal)) < 0.7f) {
                    continue;
                }
                break;
            case gs::InteractionPoint::KIND_CRAWLING:
                normal = side;
                if (front.Dot(normal) < 0.7f) {
                    continue;
                }
                break;
            case gs::InteractionPoint::KIND_LADDER:
                if (from.mCliffhangKind == 1 && chara->IsPlayer()) {
                    continue;
                }
                normal = side;
                normal.y = 0.0f;
                normal.Normalize();
                if (fabsf(front.Dot(normal)) < 0.7f) {
                    continue;
                }
                break;
        }
        atn::Segment segment;
        segment.mStart = from.mPosition;
        segment.mEnd = to.mPosition;
        segment.mStart.y += chara->mColliOffset.y + sphere.mRadius;
        segment.mEnd.y += chara->mColliOffset.y + sphere.mRadius;
        atn::Sphere range;
        range.mCenter = sphere.mCenter;
        range.mRadius = sphere.mRadius;
        if (from.mKind == gs::InteractionPoint::KIND_LADDER) {
            range.mRadius += 2.0f;
        }
        if (!atn::HitSegmentSphere(&entry, segment, range)) {
            continue;
        }
        atn::Vector3 rotation = atn::GetRotationFromDirection(normal);
        switch (from.mKind) {
            case gs::InteractionPoint::KIND_DUCK_UNDER_A:
                chara->SetRotation(rotation);
                chara->StartDuckUnderA();
                break;
            case gs::InteractionPoint::KIND_DUCK_UNDER_B:
                chara->SetRotation(rotation);
                chara->StartDuckUnderB(from.mPosition, to.mPosition);
                break;
            case gs::InteractionPoint::KIND_FALL_DEAD:
                if (MP::Manager2::instance_ == 0) {
                    chara->StartFallDead(rotation);
                }
                break;
            case gs::InteractionPoint::KIND_DUCK_JOIST:
                chara->StartDuckJoist(rotation);
                break;
            case gs::InteractionPoint::KIND_CLIMB_DECK:
                chara->StartClimbDeck(rotation);
                break;
            case gs::InteractionPoint::KIND_ALLEY_WAY:
            case gs::InteractionPoint::KIND_CONSTRICT:
            case gs::InteractionPoint::KIND_BUMP_HEAD:
            case gs::InteractionPoint::KIND_STEP_ON:
            case gs::InteractionPoint::KIND_THROUGH_ROPE:
            case gs::InteractionPoint::KIND_LADDER: {
                atn::Vector3 start;
                atn::Vector3 end;
                float fromSquareLength = (from.mPosition - chara->GetPosition()).GetSquareLength();
                float toSquareLength = (to.mPosition - chara->GetPosition()).GetSquareLength();
                int found = 0;
                if (front.Dot(normal) > 0.0f) {
                    if (fromSquareLength < toSquareLength) {
                        start = from.mPosition;
                        end = to.mPosition;
                        found = 1;
                    }
                } else if (fromSquareLength > toSquareLength) {
                    start = to.mPosition;
                    end = from.mPosition;
                    found = 1;
                }
                if (found) {
                    if (from.mKind == gs::InteractionPoint::KIND_ALLEY_WAY) {
                        chara->StartAlleyWay(start, end);
                    } else if (from.mKind == gs::InteractionPoint::KIND_CONSTRICT) {
                        float speed = 0.5f;
                        if (mMap != 0 && mMap->GetMapType() == MapTask::MAP_TYPE_DUNGEON &&
                            mMap->GetMapId() == db::DUNGEON_LIZARD_CAVE && mMap->GetMapSubId() == 1) {
                            if ((start - atn::Vector3(1260.05f, 0.04f, 205.73f)).GetSquareLength() < 1.0f) {
                                start.Set(1259.11f, 0.1f, 204.26f);
                                speed = 0.7f;
                                end.Set(1277.34f, 0.1f, 194.88f);
                            }
                        }
                        chara->StartConstrict(start, end, speed);
                    } else if (from.mKind == gs::InteractionPoint::KIND_BUMP_HEAD) {
                        chara->StartBumpHead(start, end);
                    } else if (from.mKind == gs::InteractionPoint::KIND_STEP_ON) {
                        chara->StartStepOn(start, end);
                    } else if (from.mKind == gs::InteractionPoint::KIND_THROUGH_ROPE) {
                        chara->StartThroughRope(start, end);
                    } else if (from.mKind == gs::InteractionPoint::KIND_LADDER) {
                        chara->StartLadder(start, end);
                    }
                }
                break;
            }
            case gs::InteractionPoint::KIND_CRAWLING: {
                float fromSquareLength = (from.mPosition - chara->GetPosition()).GetSquareLength();
                float toSquareLength = (to.mPosition - chara->GetPosition()).GetSquareLength();
                if (front.Dot(normal) > 0.0f && fromSquareLength < toSquareLength &&
                    from.mKind == gs::InteractionPoint::KIND_CRAWLING) {
                    chara->StartCrawling(from.mPosition, to.mPosition);
                }
                break;
            }
        }
        return 1;
    }
    return 0;
}

int GameScene::IsNearLowWall(const atn::Vector3& position, const atn::Vector3& direction,
                             const CharaTask* chara) const {
    return IsNearLowWall(position, direction, chara->mColliSphere.mRadius, 0.5f);
}

int GameScene::IsNearLowWall(const atn::Vector3& position, const atn::Vector3& direction, float radius,
                             float dot) const {
    for (unsigned int i = 0; i < mHideWallList.size(); i++) {
        const gs::HidePointConnectCenter& connect = mHideWallList[i];
        if (connect.mEnable == 0 || mHidePointList[connect.mFrom].mCrouch != 1 ||
            (connect.mCenter - position).GetSquareLength() > 10000.0f) {
            continue;
        }
        atn::Segment segment;
        segment.mStart = mHidePointList[connect.mFrom].mPosition;
        segment.mEnd = mHidePointList[connect.mTo].mPosition;
        atn::Vector3 normal = segment.mEnd - segment.mStart;
        normal.Normalize();
        normal = normal.Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
        if (normal.Dot(direction) < dot) {
            continue;
        }
        if (atn::GetSquareDistance(position, segment, 0) > radius * radius) {
            continue;
        }
        return 1;
    }
    return 0;
}

int GameScene::IsNearHighWall(const atn::Vector3& position, const atn::Vector3& direction,
                              const CharaTask* chara) const {
    float dot = cosf((float)M_PI / 3.0f);
    float radius = chara->mColliSphere.mRadius;
    for (unsigned int i = 0; i < mHideWallList.size(); i++) {
        const gs::HidePointConnectCenter& connect = mHideWallList[i];
        if (connect.mEnable == 0 || mHidePointList[connect.mFrom].mCrouch != 0 ||
            (connect.mCenter - position).GetSquareLength() > 10000.0f) {
            continue;
        }
        atn::Segment segment;
        segment.mStart = mHidePointList[connect.mFrom].mPosition;
        segment.mEnd = mHidePointList[connect.mTo].mPosition;
        atn::Vector3 normal = segment.mEnd - segment.mStart;
        normal.Normalize();
        normal = normal.Cross(atn::Vector3(0.0f, 1.0f, 0.0f));
        if (normal.Dot(direction) < dot) {
            continue;
        }
        if (atn::GetSquareDistance(position, segment, 0) > radius * radius) {
            continue;
        }
        return 1;
    }
    return 0;
}

int GameScene::GetNpcCharaId(int type, int id) const {
    if (type == 1) {
        for (int i = 0; i < (int)mNpcSetPointList.size(); i++) {
            if (id == mNpcSetPointList[i].mId) {
                return mNpcSetPointList[i].mCharaId;
            }
        }
    } else if (type == 2) {
        for (int i = 0; i < (int)mEnemySetPointList.size(); i++) {
            if (id == mEnemySetPointList[i].mId) {
                return mEnemySetPointList[i].mCharaId;
            }
        }
    } else if (type == 3) {
        for (int i = 0; i < (int)mFriendSetPointList.size(); i++) {
            if (id == mFriendSetPointList[i].mId) {
                return mFriendSetPointList[i].mCharaId;
            }
        }
    }
    return -1;
}

const GameMessage* GameScene::GetMessage(int id) {
    if (id < 10000) {
        return mMessages.GetMessage(id);
    }
    return GameTask::instance_->mSystemMessages.GetMessage(id);
}

gs::ConstrainModel* GameScene::FindConstrainModel(int id) {
    for (unsigned int i = 0; i < mConstrainModelList.size(); i++) {
        if (id == mConstrainModelList[i].mId) {
            return &mConstrainModelList[i];
        }
    }
    return 0;
}

void GameScene::SetConstrainModelVisible(const atn::Task* chara, int visible) {
    for (unsigned int i = 0; i < mConstrainModelList.size(); i++) {
        gs::ConstrainModel& model = mConstrainModelList[i];
        if (model.mTask == chara) {
            model.mVisible = visible;
        }
    }
}

atn::Vector3 GameScene::GetNpcPosition(int index) const {
    return mNpcSetPointList[index].mPosition;
}

void GameScene::CancelPointMove(const CharaTask* chara) {
    mEventScript->CancelPointMove(chara);
}

int GameScene::CountLookTargets() const {
    int result = 0;
    if (mEventScript != 0) {
        result = mEventScript->CountLookTargets();
    }
    if (EnemyManager::instance_ != 0) {
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            if (enemy->IsLiving() && !enemy->IsUntargetable()) {
                result += enemy->IsLookTarget();
            }
        }
    }
    if (GimmickManager::instance_ != 0) {
        GimmickCommon* gimmick = GimmickManager::instance_->FindGimmick(61000, 1);
        if (gimmick != 0) {
            result += static_cast<gmk::RandomItem*>(gimmick)->HasUnseenItem();
        }
        gimmick = GimmickManager::instance_->FindGimmick(64000, 1);
        if (gimmick != 0) {
            result += static_cast<gmk::WindyItem*>(gimmick)->GetVisibleItemNum();
        }
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_NO_LOOK_TARGETS) > 0) {
        result = 0;
    }
    return result;
}

int GameScene::CountSeekTargets() const {
    int result = 0;
    if (mEventScript != 0) {
        result = mEventScript->CountSeekTargets();
    }
    if (EnemyManager::instance_ != 0) {
        for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
            if (enemy->IsLiving() && !enemy->IsUntargetable()) {
                result += enemy->IsLookTarget();
            }
        }
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_NO_LOOK_TARGETS) > 0) {
        result = 0;
    }
    return result;
}

bool GameScene::IsCameraOnHostileSphere(const CharaTask* chara) {
    if (mEventScript != 0) {
        return mEventScript->IsCameraOnHostileSphere();
    }
    return false;
}

bool GameScene::HasCameraPage(const CharaTask* chara) {
    if (mEventScript != 0) {
        return mEventScript->HasLookPage(chara);
    }
    return false;
}

bool GameScene::IsCameraOnChara(const CharaTask* chara, int checkTime, float length) {
    if (mEventScript != 0) {
        return mEventScript->IsLookedAt(chara, 0, checkTime, length);
    }
    return false;
}

int GameScene::GetNpcSetPoint(const CharaTask* chara, atn::Vector3* position, atn::Vector3* rotation) const {
    if (chara == 0) {
        return 0;
    }
    switch (chara->mType) {
        case CharaTask::TYPE_NPC:
            for (unsigned int i = 0; i < mNpcSetPointList.size(); i++) {
                const gs::NpcSetPoint& point = mNpcSetPointList[i];
                if (point.mId == chara->GetScriptId()) {
                    if (position != 0) {
                        *position = point.mPosition;
                    }
                    if (rotation != 0) {
                        *rotation = atn::Vector3(0.0f, point.mRotationY, 0.0f);
                    }
                    return 1;
                }
            }
            break;
        case CharaTask::TYPE_ENEMY:
            for (unsigned int i = 0; i < mEnemySetPointList.size(); i++) {
                const gs::NpcSetPoint& point = mEnemySetPointList[i];
                if (point.mId == chara->GetScriptId()) {
                    if (position != 0) {
                        *position = point.mPosition;
                    }
                    if (rotation != 0) {
                        *rotation = atn::Vector3(0.0f, point.mRotationY, 0.0f);
                    }
                    return 1;
                }
            }
            break;
        case CharaTask::TYPE_FRIEND:
            for (unsigned int i = 0; i < mFriendSetPointList.size(); i++) {
                const gs::NpcSetPoint& point = mFriendSetPointList[i];
                if (point.mId == chara->GetScriptId()) {
                    if (position != 0) {
                        *position = point.mPosition;
                    }
                    if (rotation != 0) {
                        *rotation = atn::Vector3(0.0f, point.mRotationY, 0.0f);
                    }
                    return 1;
                }
            }
            break;
    }
    return 0;
}

bool GameScene::IsEventRunning() const {
    return mEventScript != 0 && mEventScript->mIsRunning != 0;
}

void GameScene::SetEventWaitFrames(int waitFrames) {
    if (mEventScript != 0) {
        mEventScript->mWaitFrames = waitFrames;
    }
}

void GameScene::AddFreezeParam(int type, int id) {
    ComEvFreezeParam param;
    param.mType = type;
    param.mId = id;
    mComEvFreezeParams.push_back(param);
}

void GameScene::ApplyFreezeParams() {
    for (unsigned int i = 0; i < mComEvFreezeParams.size(); i++) {
        CharaTask* chara = 0;
        switch (mComEvFreezeParams[i].mType) {
            case CharaTask::TYPE_PLAYER:
                chara = PlayerManager::instance_->FindByScriptId(mComEvFreezeParams[i].mId);
                break;
            case CharaTask::TYPE_NPC:
                chara = NpcManager::instance_->FindByScriptId(mComEvFreezeParams[i].mId);
                break;
            case CharaTask::TYPE_ENEMY:
                chara = EnemyManager::instance_->FindByScriptId(mComEvFreezeParams[i].mId);
                break;
            case CharaTask::TYPE_FRIEND:
                chara = PlayerManager::instance_->FindByScriptId(mComEvFreezeParams[i].mId);
                break;
        }
        if (chara != 0) {
            chara->SetVisible(1);
        }
    }
    mComEvFreezeParams.clear();
}

void GameScene::EndStoppedEvent() {
    if (mEventScript != 0) {
        mEventScript->EndStoppedEvent();
    }
}

const gs::BgmBox* GameScene::FindBgmBox(const atn::SimpleArray<gs::BgmBox>& list, const CharaTask* chara) {
    if (chara == 0) {
        return 0;
    }
    const gs::BgmBox* result = 0;
    float min = 1e16f;
    for (unsigned int i = 0; i < list.size(); i++) {
        const gs::BgmBox& box = list[i];
        if (box.mEnable != 0) {
            atn::Box colliBox;
            colliBox.mMatrix = atn::RotMatrix('y', box.mRotationY);
            atn::Vector3 center = box.mPosition;
            center.y += box.mSize.y;
            colliBox.mMatrix.SetTranslation(center);
            colliBox.mHalfSize = box.mSize;
            atn::Sphere sphere;
            sphere.mCenter = chara->GetPosition();
            sphere.mCenter.y += chara->GetCollisionRadius();
            sphere.mRadius = 0.0f;
            if (atn::IsOverlap(sphere, colliBox)) {
                float size = box.mSize.GetSquareLength();
                if (size < min) {
                    min = size;
                    result = &box;
                }
            }
        }
    }
    return result;
}
