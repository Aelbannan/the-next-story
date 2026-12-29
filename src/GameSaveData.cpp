#include "GameSaveData.h"

#include <stdlib.h>
#include <string.h>

#include "ChaseManager.h"
#include "Config.h"
#include "EnemyManager.h"
#include "EnvSeManager.h"
#include "GameBgm.h"
#include "GameEventScript.h"
#include "GameLoadTask.h"
#include "GameSaveLoadCommon.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GameTextMessageWindow.h"
#include "GameTimer.h"
#include "GameUI.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "MP/Manager2.h"
#include "MapPartsLocatorSet.h"
#include "MapTask.h"
#include "NpcManager.h"
#include "PlayerManager.h"
#include "TeamAIManager.h"
#include "atn/Matrix3x4.h"
#include "db/CharaParam.h"
#include "db/EquipParam.h"
#include "db/Item.h"
#include "tns/save_format.hpp"

// Global flags that a new game takes over from the finished one. The name is descriptive.
static int sNewGameFlags[] = {
    30, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 156, 157, 158, 159, 160, 161,
    162, 163, 164, 165, 166, 167, 168, 169, 171, 173, 174, 175, 176, 177, 178, 179, 180, 181, 182, 183, 184, 185, 186,
    187, 188, 189, 190, 191, 192, 193, 194, 195, 196, 197, 198, 218, 219, 220, 221, 222, 223, 224, 225, 226, 227, 228,
    229, 230, 231, 232, 233, 234, 235, 236, 237, 238, 239, 240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251,
    252, 253, 254, 255, 256, 257, 258, 259, 260, 261, 262, 263, 264, 265, 266, 267, 268, 269, 270, 271, 272, 273, 274,
    275, 276, 277, 278, 279, 280, 300, 301, 302, 303, 304, 305, 306, 307, 308, 309, 310, 311, 312, 313, 314, 315, 316,
    317, 318, 319, 320, 321, 322, 323, 324, 325, 326, 327, 328, 329, 330, 331, 332, 333, 334, 335, 336, 337, 338, 339,
    340, 341, 342, 343, 344, 345, 346, 347, 348, 349, 350, 351, 352, 353, 354, 355, 356, 357, 358, 359, 360, 361, 362,
    363, 364, 365, 366, 367, 368, 369, 370, 371, 372, 373, 374, 375, 376, 377, 378, 379, 380, 400, 401, 402, 403, 404,
    405, 406, 407, 408, 409, 410, 411, 412, 413, 414, 415, 416, 417, 418, 419, 430, 431, 432, 433, 434, 435, 436, 437,
    438, 439, 440, 441, 442, 443, 444, 445, 446, 447, 448, 449, 470, 471, 472, 473, 474, 475, 476, 477, 478, 479, 480,
    481, 482, 483, 484, 485, 486, 487, 488, 489, 490, 491, 492, 493, 494, 495, 496, 497, 498, 499, 500,
};

// Is the flag in that list. The name is descriptive.
static inline bool IsNewGameFlag(int no) {
    for (int i = 0; i < ARRAY_SIZE(sNewGameFlags); i++) {
        if (no == sNewGameFlags[i]) {
            return true;
        }
    }
    return false;
}

// 0x803B9804
void GameSceneSaveData::Save() {
    GameTask* task = GameTask::instance_;
    mChapterNo = task->GetChapterNo();
    for (int i = 0; i < GLOBAL_FLAG_NUM; i++) {
        mGlobalFlag[i] = task->GetGlobalFlag(i);
    }
    for (int i = 0; i < LOCAL_FLAG_NUM; i++) {
        mLocalFlag[i] = task->GetLocalFlag(i);
    }

    MapTask* map = task->GetCurrentMap();
    mMapInfo.mType = map->GetMapType();
    mMapInfo.mId = map->GetMapId();
    mMapInfo.mSubId = map->GetMapSubId();

    GameScene* scene = task->GetCurrentScene();
    GameEventScript* script = scene->GetEventScript();
    int eventNum = 0;
    const std::map<int, bool>& events = script->mStartedPages;
    for (std::map<int, bool>::const_iterator it = events.begin(); it != events.end(); ++it) {
        if (!script->IsUnsavedPage(it->first)) {
            mEvents[eventNum] = it->first;
            eventNum++;
        }
    }
    mEventNum = eventNum;

    // The flag that is set when the message is closed
    if (GameUI::instance_ != 0) {
        GameTextMessageWindow* window = GameUI::instance_->GetTextMessageWindow();
        if (window != 0 && window->mHasEndFlag) {
            if (window->mIsEndFlagGlobal == 1) {
                mGlobalFlag[window->mEndFlagNo] = 1;
            } else if (window->mIsEndFlagGlobal == 0) {
                mLocalFlag[window->mEndFlagNo] = 1;
            }
        }
    }

    // Orders of the teams that set a flag and are not done yet
    TeamAIManager* teamManager = TeamAIManager::instance_;
    if (teamManager != 0) {
        for (unsigned int i = 0; i < teamManager->GetTeamNum(); i++) {
            const TeamAI::RingBuffer<TeamAI::Command, 32>& orders = teamManager->GetTeam(i).GetCommands();
            for (const TeamAI::Command* order = orders.GetLast(); order != 0; order = orders.GetPrev(order)) {
                if (order->mType == TeamAI::COMMAND_FLAG) {
                    int value = order->mData.mFlag.mValue;
                    if (order->mData.mFlag.mValueType == TeamAI::FlagCommand::VALUE_GLOBAL) {
                        value = mGlobalFlag[value];
                    } else if (order->mData.mFlag.mValueType == TeamAI::FlagCommand::VALUE_LOCAL) {
                        value = mLocalFlag[value];
                    } else if (order->mData.mFlag.mValueType == TeamAI::FlagCommand::VALUE_RANDOM) {
                        value = rand() % order->mData.mFlag.mValue + 1;
                    }
                    if (order->mData.mFlag.mFlagType == TeamAI::FlagCommand::FLAG_GLOBAL) {
                        mGlobalFlag[order->mData.mFlag.mIndex] = value;
                    } else if (order->mData.mFlag.mFlagType == TeamAI::FlagCommand::FLAG_LOCAL) {
                        mLocalFlag[order->mData.mFlag.mIndex] = value;
                    }
                }
            }
        }
    }

    if (ChaseManager::GetInstance() != 0) {
        mGlobalFlag[GLOBAL_FLAG_SAVED_CHASE_TARGET] = ChaseManager::GetInstance()->GetTargetPointId();
        mGlobalFlag[GLOBAL_FLAG_SAVED_CHASE_DIRECTION] = ChaseManager::GetInstance()->GetDirectionDraw();
    }

    int num = 0;
    for (unsigned int i = 0; i < scene->mNpcSetPointList.size(); i++) {
        if (num >= CHARA_MAX) {
            break;
        }
        NpcTask* npc = NpcManager::instance_->FindByScriptId(scene->mNpcSetPointList[i].mId);
        if (npc != 0) {
            mCharas[num].mId = scene->mNpcSetPointList[i].mId;
            mCharas[num].mType = CharaTask::TYPE_NPC;
            mCharas[num].mHasTextures = npc->mTexturesLoaded;
            num++;
        }
    }
    for (unsigned int i = 0; i < scene->GetEnemySetPointList().size(); i++) {
        if (num >= CHARA_MAX) {
            break;
        }
        EnemyTask* enemy = EnemyManager::instance_->FindByScriptId(scene->GetEnemySetPointList()[i].mId);
        if (enemy != 0) {
            mCharas[num].mId = scene->GetEnemySetPointList()[i].mId;
            mCharas[num].mType = CharaTask::TYPE_ENEMY;
            mCharas[num].mHasTextures = enemy->mTexturesLoaded;
            num++;
        }
    }
    for (unsigned int i = 0; i < scene->mFriendSetPointList.size(); i++) {
        if (num >= CHARA_MAX) {
            break;
        }
        PlayerTask* player = PlayerManager::instance_->FindByScriptId(scene->mFriendSetPointList[i].mId);
        if (player != 0) {
            mCharas[num].mId = scene->mFriendSetPointList[i].mId;
            mCharas[num].mType = CharaTask::TYPE_FRIEND;
            mCharas[num].mHasTextures = player->mTexturesLoaded;
            num++;
        }
    }
    mCharaNum = num;

    mPlayerId = PlayerManager::instance_->GetCharaTop()->GetScriptId();
    memcpy(mMapParts, script->mMapPartsInfos, sizeof(mMapParts));
}

// 0x803B9C98
void GameSceneSaveData::LoadFlags() {
    GameTask* task = GameTask::instance_;
    if (task != 0) {
        task->SetChapterNo(mChapterNo);
        task->SetGlobalFlag(GLOBAL_FLAG_SECOND_PLAYTHROUGH, 0, 1);
        for (int i = 0; i < GLOBAL_FLAG_NUM; i++) {
            if (i == 30) {
                task->SetGlobalFlag(i, 1, 1);
            } else {
                task->SetGlobalFlag(i, mGlobalFlag[i], 1);
            }
        }
        if (mGlobalFlag[GLOBAL_FLAG_SECOND_PLAYTHROUGH] > 0) {
            Config::instance_->mCurrentLevel = Config::LEVEL_VERY_HARD;
        } else {
            Config::instance_->mCurrentLevel = Config::LEVEL_NORMAL;
        }
    }
}

// 0x803B9D78
void GameSceneSaveData::LoadMap() {
    GameTask* task = GameTask::instance_;
    for (int i = 0; i < LOCAL_FLAG_NUM; i++) {
        task->SetLocalFlag(i, mLocalFlag[i]);
    }

    GameScene* scene = task->GetCurrentScene();
    GameEventScript* script = scene->GetEventScript();
    script->GetPages().clear();
    for (int i = 0; i < mEventNum; i++) {
        script->GetPages()[mEvents[i]] = true;
    }

    if (mPlayerId != -1 && PlayerManager::instance_->FindByScriptId(mPlayerId) != 0) {
        PlayerManager* players = PlayerManager::instance_;
        players->SetLeader(players->FindByScriptId(mPlayerId), 0);
    }

    if (ChaseManager::GetInstance() != 0) {
        ChaseManager::GetInstance()->SetTarget(task->GetGlobalFlag(GLOBAL_FLAG_SAVED_CHASE_TARGET));
        ChaseManager::GetInstance()->SetDirectionDraw(task->GetGlobalFlag(GLOBAL_FLAG_SAVED_CHASE_DIRECTION));
    }

    memcpy(script->mMapPartsInfos, mMapParts, sizeof(mMapParts));
    for (int i = 0; i < PARTS_NUM; i++) {
        if (mMapParts[i].mName == 0) {
            break;
        }
        if ((mMapParts[i].mFlags & GameEventScript::MapPartsInfo::FLAG_VISIBLE_SET) ==
            GameEventScript::MapPartsInfo::FLAG_VISIBLE_SET) {
            scene->GetMap()->SetPartsVisible(mMapParts[i].mName,
                                             mMapParts[i].mFlags & GameEventScript::MapPartsInfo::FLAG_VISIBLE);
        }
        if ((mMapParts[i].mFlags & GameEventScript::MapPartsInfo::FLAG_REFLECT_SET) ==
            GameEventScript::MapPartsInfo::FLAG_REFLECT_SET) {
            MapPartsLocatorSet* parts =
                static_cast<MapPartsLocatorSet*>(scene->GetMap()->FindParts(4, mMapParts[i].mName));
            if (parts != 0) {
                int flags = parts->GetModelFlags();
                if ((mMapParts[i].mFlags & GameEventScript::MapPartsInfo::FLAG_REFLECT) ==
                    GameEventScript::MapPartsInfo::FLAG_REFLECT) {
                    flags |= atn::ModelBase::ATTRIBUTE_REFLECT;
                } else {
                    flags &= ~atn::ModelBase::ATTRIBUTE_REFLECT;
                }
                parts->SetModelFlags(flags);
            }
        }
    }
}

// 0x803BA0CC
const GameSceneSaveData::CharaLoadInfo* GameSceneSaveData::FindCharaLoadInfo(int type, int id) const {
    for (unsigned int i = 0; i < mCharaNum; i++) {
        if (type == mCharas[i].mType && id == mCharas[i].mId) {
            return &mCharas[i];
        }
    }
    return 0;
}

// 0x803BA120
void GameSceneSaveData::InitNewGame(int type) {
    if (type == 2) {
        int count = mGlobalFlag[GLOBAL_FLAG_SECOND_PLAYTHROUGH];
        mChapterNo = 101000;
        for (int i = 0; i < GLOBAL_FLAG_NUM; i++) {
            if (!IsNewGameFlag(i)) {
                mGlobalFlag[i] = 0;
            }
        }
        mGlobalFlag[GLOBAL_FLAG_SECOND_PLAYTHROUGH] = count + 1 > 1 ? 1 : count + 1;
        mGlobalFlag[GLOBAL_FLAG_SAVED_AREA_INDEX] = 0;
        mGlobalFlag[GLOBAL_FLAG_SAVED_AREA_BLEND] = 0;
        mGlobalFlag[GLOBAL_FLAG_SAVED_LAYER_4] = 1;
        mGlobalFlag[GLOBAL_FLAG_SAVED_TIMER_END] = 0;
        mGlobalFlag[GLOBAL_FLAG_SAVED_TIMER_STATE] = 0;
        mGlobalFlag[GLOBAL_FLAG_SAVED_BGM_NO] = 0;
        mGlobalFlag[GLOBAL_FLAG_SAVED_BGM_VOLUME] = 100;
        mGlobalFlag[GLOBAL_FLAG_SAVED_CHASE_TARGET] = 0;
        mGlobalFlag[GLOBAL_FLAG_SAVED_CHASE_DIRECTION] = 0;
        mGlobalFlag[0] = 1;
        mGlobalFlag[30] = 1;
        mGlobalFlag[GLOBAL_FLAG_TENSION] = 1;
        memset(mLocalFlag, 0, sizeof(mLocalFlag));
        memset(mEvents, 0, sizeof(mEvents));
        mEventNum = 0;
        mMapInfo.mType = MapTask::MAP_TYPE_DUNGEON;
        mMapInfo.mId = db::DUNGEON_LIZARD_CAVE;
        mMapInfo.mSubId = 1;
        for (int i = 0; i < CHARA_MAX; i++) {
            mCharas[i].mId = 0;
        }
        mCharaNum = 0;
        mPlayerId = -1;
        for (int i = 0; i < PARTS_NUM; i++) {
            mMapParts[i].mName = 0;
        }
    }
}

// 0x803BA408
void PlayerSaveData::Save() {
    Clear();
    int i = 0;
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        mPlayers[i].mFlags |= FLAG_VALID;
        if (player->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
            mPlayers[i].mFlags |= FLAG_DEAD;
        }
        if (player->GetHide()) {
            mPlayers[i].mFlags |= FLAG_HIDE;
        }
        if (player->IsUntargetable()) {
            mPlayers[i].mFlags |= FLAG_UNTARGETABLE;
        }
        mPlayers[i].mId = player->GetScriptId();
        mPlayers[i].mPosition = player->GetPosition();
        mPlayers[i].mRotation = player->GetRotation();
        mPlayers[i].mBattleMode = player->GetAIData()->mBattleMode;
        mPlayers[i].mAreaID = player->GetAIData()->mAreaID;
        mPlayers[i].mArms = player->mArmsNo;
        if (player->GetCtrlMode() == CharaTask::CONTROL_MODE_POINT_MOVE ||
            (player->GetCtrlMode() == CharaTask::CONTROL_MODE_PROGRAM &&
             player->GetPrevCtrlMode() == CharaTask::CONTROL_MODE_POINT_MOVE)) {
            mPlayers[i].mFlags |= FLAG_POINT_MOVE;
            GameScene* scene = GameTask::instance_ != 0 ? GameTask::instance_->GetCurrentScene() : 0;
            if (scene != 0) {
                mPlayers[i].mMoveType = player->mPointMove.mDestKind;
                mPlayers[i].mMoveFlags = player->mPointMove.mFlags;
                switch (player->mPointMove.mDestKind) {
                case CharaPointMove::MOVE_POINT:
                    mPlayers[i].mMoveId = scene->mMovePointList[player->mPointMove.mDest - 1].mId;
                    break;
                case CharaPointMove::MOVE_HIDE_POINT:
                    mPlayers[i].mMoveId = scene->mHidePointList[player->mPointMove.mHide - 1].mId;
                    break;
                case CharaPointMove::MOVE_WARP_POINT:
                    mPlayers[i].mMoveId = player->mPointMove.mWarpPointId;
                    break;
                case CharaPointMove::MOVE_TARGET_DISTANCE: {
                    CharaTask* target = player->mPointMove.mTarget;
                    if (target != 0 &&
                        (target->IsPlayer() || player->IsFriend())) {
                        mPlayers[i].mMoveId = target->GetScriptId();
                        mPlayers[i].mMoveDistance = player->mPointMove.mGoalDistance;
                    }
                    break;
                }
                }
            }
        }
        i++;
    }
}

// 0x803BA620
void PlayerSaveData::Load() {
    if (PlayerManager::instance_ == 0) {
        return;
    }
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        int index = -1;
        for (int i = 0; i < PLAYER_MAX; i++) {
            if (mPlayers[i].IsValid() && mPlayers[i].IsChara(player)) {
                index = i;
                break;
            }
        }
        if (index < 0) {
            for (int i = 0; i < PLAYER_MAX; i++) {
                if (mPlayers[i].IsValid() && mPlayers[i].mId == 0 && player->GetScriptId() == -1) {
                    index = i;
                    break;
                }
            }
        }
        if (index < 0) {
            continue;
        }

        player->SetPosition(mPlayers[index].mPosition);
        player->SetRotation(mPlayers[index].mRotation);
        player->GetAIData()->mBattleMode = mPlayers[index].mBattleMode;
        player->GetAIData()->mAreaID = mPlayers[index].mAreaID;
        player->StoreActionMode(CharaTask::ACTION_MODE_NORMAL);
        if ((mPlayers[index].mFlags & FLAG_DEAD) == FLAG_DEAD) {
            player->SetDead();
            player->StartKnockdown(-player->GetDirection(), -1, 0);
        }
        if (mPlayers[index].mArms >= 0) {
            player->ChangeArms(player->GetCharaId() == db::CHARA_ID_ELZA ? 0 : mPlayers[index].mArms, 0, 0);
        } else {
            player->RemoveArms(0);
        }
        if ((mPlayers[index].mFlags & FLAG_HIDE) == FLAG_HIDE) {
            player->Update();
            GameScene::HideWall wall;
            if (GameTask::instance_->FindHideWall(&wall, player, 1, 0)) {
                player->StartHide(wall, 0);
            }
        }
        if ((mPlayers[index].mFlags & FLAG_UNTARGETABLE) == FLAG_UNTARGETABLE) {
            player->SetFlag(CharaTask::CHARA_FLAG_UNTARGETABLE);
        }
        if ((mPlayers[index].mFlags & FLAG_POINT_MOVE) == FLAG_POINT_MOVE) {
            switch (mPlayers[index].mMoveType) {
            case CharaPointMove::MOVE_POINT:
                player->MoveToMovePoint(mPlayers[index].mMoveId, mPlayers[index].mMoveFlags);
                break;
            case CharaPointMove::MOVE_HIDE_POINT:
                player->MoveToHidePoint(mPlayers[index].mMoveId, mPlayers[index].mMoveFlags);
                break;
            case CharaPointMove::MOVE_WARP_POINT:
                player->MoveToWarpPoint(mPlayers[index].mMoveId, mPlayers[index].mMoveFlags);
                break;
            case CharaPointMove::MOVE_TARGET_DISTANCE:
                player->MoveToCharaDistance(PlayerManager::instance_->FindByScriptId(mPlayers[index].mMoveId),
                                            mPlayers[index].mMoveFlags, mPlayers[index].mMoveDistance);
                break;
            }
        }
    }
}

PlayerStatusSaveData::PlayerStatusSaveData() : mSavedMembers(0) {}

// 0x803BAAE0
void PlayerStatusSaveData::Save() {
    for (unsigned int i = 0; i < Inventory::PARTY_MAX; i++) {
        PlayerTask* player = PlayerManager::instance_->GetPlayerByType(i);
        if (player != 0) {
            mStatus[i] = player->mStatus;
            mSavedMembers |= 1 << i;
        } else {
            mStatus[i] = Inventory::instance_->GetPlayerStatusInfo(i);
            mSavedMembers |= 1 << i;
        }
    }
}

// Number of the member; three other characters stand for the second one. The name is descriptive.
static inline int GetMemberNo(int charaId) {
    int no = db::GetPlayerTypeFromCharaId(charaId);
    if (no == db::PLAYER_TYPE_AL || no == db::PLAYER_TYPE_KANAN_TORN_DRESS || no == db::PLAYER_TYPE_KANAN_BALL_DRESS) {
        no = db::PLAYER_TYPE_KANAN;
    }
    return no;
}

// 0x803BAD6C
void PlayerStatusSaveData::LoadSceneMembers() {
    if (PlayerManager::instance_ == 0) {
        return;
    }
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        int no = GetMemberNo(player->GetCharaId());
        if (0 <= no && no < Inventory::PARTY_MAX && (mSavedMembers & (1 << no)) == 1 << no) {
            player->GetStatus()->Copy(mStatus[no]);
            player->GetStatus()->SetOwner(player);
            player->GetStatus()->SetLevelOffset(0);
            player->GetStatus()->CalcNakedParam();
            player->GetStatus()->CalcBaseParam();
            player->GetStatus()->ResetHpMp();
            player->GetStatus()->mLife = player->GetStatus()->mBaseParam.mMaxLife;
        }
    }
}

// 0x803BAE54
bool PlayerStatusSaveData::GetEquipData(MP::EquipData& data, int charaId, int slot) const {
    if (data.mBase.mHasColors) {
        int no = db::GetPlayerTypeFromCharaId(charaId);
        if (0 <= no && no < Inventory::PARTY_MAX) {
            const CharaStatusBase& status = mStatus[no];
            data.mBase.mIsHidden = (status.mHiddenArmor & (1 << slot)) == 1 << slot;
            data.mBase.mArmorEffect = status.mArmorEffect;
            return true;
        }
    }
    return false;
}

// 0x803BAEF8
void EnemySaveData::Save() {
    Clear();
    Info* data = mEnemies;
    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
        data->mFlags |= FLAG_VALID;
        if (enemy->GetStatus()->CheckCondition(CharaStatus::COND_DEAD)) {
            data->mFlags |= FLAG_DEAD;
        }
        if (enemy->GetHide()) {
            data->mFlags |= FLAG_HIDE;
        }
        if (enemy->IsUntargetable()) {
            data->mFlags |= FLAG_UNTARGETABLE;
        }
        if ((enemy->mPointFlags & gs::NpcSetPoint::FLAG_NO_TEXTURES) == gs::NpcSetPoint::FLAG_NO_TEXTURES &&
            (enemy->mTexturesLoaded || enemy->GetModel()->GetMaterialSet().HasValidTexture())) {
            data->mFlags |= FLAG_TEXTURES_LOADED;
        }
        if ((enemy->mPointFlags & gs::NpcSetPoint::FLAG_NO_TEXTURES) != gs::NpcSetPoint::FLAG_NO_TEXTURES &&
            (enemy->mReleaseTextures || !enemy->GetModel()->GetMaterialSet().HasValidTexture())) {
            data->mFlags |= FLAG_TEXTURES_RELEASED;
        }
        if (enemy->GetDeadDone()) {
            data->mFlags |= FLAG_DEAD_DONE;
        }
        data->mId = enemy->GetScriptId();
        data->mBattleMode = enemy->GetAIData()->mBattleMode;
        data->mAreaID = enemy->GetAIData()->mAreaID;
        data->mArms = enemy->mArmsNo;
        data++;
    }
}

// 0x803BB0E0
void EnemySaveData::Load() {
    Info* data = mEnemies;
    for (EnemyTask* enemy = EnemyManager::instance_->GetCharaTop(); enemy != 0; enemy = enemy->GetNext()) {
        if ((data->mFlags & FLAG_VALID) == FLAG_VALID) {
            enemy->GetAIData()->mBattleMode = data->mBattleMode;
            enemy->GetAIData()->mAreaID = data->mAreaID;
            if ((data->mFlags & FLAG_DEAD) == FLAG_DEAD) {
                enemy->GetStatus()->SetDead();
                enemy->Deactivate();
            }
            enemy->ChangeArms(data->mArms, 0, 0);
            if ((data->mFlags & FLAG_HIDE) == FLAG_HIDE) {
                enemy->Update();
                GameScene::HideWall wall;
                if (GameTask::instance_->FindHideWall(&wall, enemy, 1, 0)) {
                    enemy->StartHide(wall, 0);
                }
            }
            if ((data->mFlags & FLAG_UNTARGETABLE) == FLAG_UNTARGETABLE) {
                enemy->SetFlag(CharaTask::CHARA_FLAG_UNTARGETABLE);
            }
            if ((data->mFlags & FLAG_TEXTURES_LOADED) == FLAG_TEXTURES_LOADED) {
                enemy->mTexturesLoaded = 1;
                enemy->GetModel()->LoadTexturesOrSkip(0);
            }
            if ((data->mFlags & FLAG_TEXTURES_RELEASED) == FLAG_TEXTURES_RELEASED) {
                enemy->mReleaseTextures = 1;
                enemy->mTexturesLoaded = 0;
            }
            if ((data->mFlags & FLAG_DEAD_DONE) == FLAG_DEAD_DONE) {
                enemy->SetDeadDone(1);
            }
            data++;
        }
    }
}

// 0x803BB248
void GimmickSaveData::Save() {
    Clear();
    int num = 0;
    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0 && num < GIMMICK_MAX;
         gimmick = gimmick->GetNext()) {
        switch (gimmick->GetKind()) {
        case GimmickCommon::KIND_FRAGILE_OBJECT:
        case GimmickCommon::KIND_AUTOMATIC_DOOR:
        case GimmickCommon::KIND_PLAY_EFFECT:
        case GimmickCommon::KIND_ON_OFF:
        case GimmickCommon::KIND_REINFORCE_POINT:
        case GimmickCommon::KIND_ITEM:
        case GimmickCommon::KIND_CANNON:
        case GimmickCommon::KIND_TREASURE_BOX:
        case GimmickCommon::KIND_HEAL_POINT:
        case GimmickCommon::KIND_FALLING_TOWER:
        case GimmickCommon::KIND_MOTION_OBJECT:
        case GimmickCommon::KIND_WAIT_OBJECT:
        case GimmickCommon::KIND_COURTYARD:
        case GimmickCommon::KIND_ARENA_FLOOR:
        case GimmickCommon::KIND_ATTRACT_HATE_POINT:
        case GimmickCommon::KIND_DOOR_SEAL:
        case GimmickCommon::KIND_ROTARY_ROOM:
        case GimmickCommon::KIND_MAP_LIFT:
            mGimmicks[num].mFlags |= FLAG_VALID;
            mGimmicks[num].mState = gimmick->GetState();
            mGimmicks[num].mId = gimmick->GetId();
            mGimmicks[num].mNo = gimmick->GetNo();
            num++;
            break;
        case GimmickCommon::KIND_CANNONBALL:
            if (gimmick->GetId() % 1000 == 1) {
                mGimmicks[num].mFlags |= FLAG_VALID;
                mGimmicks[num].mState = gimmick->GetState();
                mGimmicks[num].mId = gimmick->GetId();
                mGimmicks[num].mNo = gimmick->GetNo();
                num++;
            }
            break;
        }
    }
}

CostumeEditParamSet::CostumeEditParamSet() : mUnk000(-1), mUnk004(-1), mUnk008(-1) {}

// 0x803BB584
void InventorySaveData::Save() {
    Inventory* inventory = Inventory::instance_;
    mMoney = inventory->mMoney;
    for (int i = 0; i < ITEM_MAX; i++) {
        const Inventory::ItemStruct* item = inventory->GetItemStructForIndex(i);
        if (item != 0) {
            mItems[i].mId = item->mId;
            mItems[i].mNum = item->mNum;
            mItems[i].mOrder = item->mOrder;
            mItems[i].mFlags = item->mFlags;
        }
    }
    for (int i = 0; i < 16; i++) {
        mSavedColors[i] = inventory->GetSavedColors(i);
    }
    for (int i = 0; i < Inventory::PARTY_MAX; i++) {
        mColors[i] = inventory->mColors[i];
    }
    for (int i = 0; i < 28; i++) {
        mCostumeEditParams[i] = inventory->GetCostumeEditParams(i);
    }
    for (int i = 0; i < Inventory::PARTY_MAX; i++) {
        mEquipInfos[i] = inventory->GetEquipInfo(i);
    }
    for (int i = 0; i < 0x100; i++) {
        mUnappraisedItems[i] = inventory->GetUnappraisedItem(i) - 100000;
    }
    for (int i = 0; i < Inventory::PLAYER_ORDER_MAX; i++) {
        mPlayerOrder[i] = inventory->GetPlayerOrder(i);
    }
    mPlayerOrderNum = inventory->GetPlayerOrderNum();
    if (GameTask::instance_ != 0) {
        mPlayTime = GameTask::instance_->GetPlayTime();
    }
}

// 0x803BC2D4
void InventorySaveData::Load() {
    Inventory* inventory = Inventory::instance_;
    if (inventory == 0) {
        return;
    }
    inventory->SetMoney(mMoney);

    // Removes the upgraded items
    ReleaseUpgradeItemAll();
    for (int i = 0; i < ITEM_MAX; i++) {
        Inventory::ItemStruct* item = Inventory::instance_->GetItemStructForIndex(i);
        if (item != 0 && item->mId >= UNIT) {
            item->mId = -1;
            item->mNum = 0;
            item->mOrder = 0;
        }
    }

    if (GameLoadTask::GetSaveDataVersion() < 10) {
        for (int i = 0; i < OLD_ITEM_MAX + OLD_ITEM2_MAX; i++) {
            if (i < OLD_ITEM_MAX) {
                const Inventory::ItemStruct16_old* items = mOldItems;
                Inventory::ItemStruct* item = inventory->GetItemStruct(items[i].mId);
                if (item != 0) {
                    item->mNum = items[i].mNum;
                    item->mOrder = items[i].mOrder;
                    item->mFlags = items[i].mFlags;
                }
            } else {
                const Inventory::ItemStruct16_old& data = mOldItems2[i - OLD_ITEM_MAX];
                Inventory::ItemStruct* item = inventory->GetItemStruct(data.mId);
                if (item != 0) {
                    item->mNum = data.mNum;
                    item->mOrder = data.mOrder;
                    item->mFlags = data.mFlags;
                }
            }
        }
    } else {
        for (int i = 0; i < ITEM_MAX; i++) {
            Inventory::ItemStruct* item = inventory->GetItemStruct(mItems[i].mId);
            if (item != 0) {
                item->mNum = mItems[i].mNum;
                item->mOrder = mItems[i].mOrder;
                item->mFlags = mItems[i].mFlags;
            } else if (mItems[i].mId >= UNIT) {
                const db::Item* base = db::GetItem(mItems[i].mId % UNIT);
                int id = db::CreateUpgradeItem(base, mItems[i].mId / UNIT);
                if (id > 0) {
                    item = inventory->GetItemStructForIndex(GetItemIndex(id));
                    if (item != 0) {
                        item->mId = mItems[i].mId;
                        item->mNum = mItems[i].mNum;
                        item->mOrder = mItems[i].mOrder;
                        item->mFlags = mItems[i].mFlags;
                    }
                }
            }
        }
    }

    if (GameLoadTask::GetSaveDataVersion() >= 3) {
        for (int i = 0; i < 16; i++) {
            inventory->GetSavedColors(i) = mSavedColors[i];
        }
        for (int i = 0; i < Inventory::PARTY_MAX; i++) {
            inventory->mColors[i] = mColors[i];
        }
        for (int i = 0; i < 28; i++) {
            inventory->GetCostumeEditParams(i) = mCostumeEditParams[i];
        }
        // The game copies them twice.
        for (int i = 0; i < 28; i++) {
            inventory->GetCostumeEditParams(i) = mCostumeEditParams[i];
        }
    }

    for (int i = 0; i < Inventory::PARTY_MAX; i++) {
        for (int j = 0; j < 4; j++) {
            mEquipInfos[i].mArmor[j].mColorNo = i * 4 + j;
        }
        inventory->GetEquipInfo(i) = mEquipInfos[i];
        for (int j = 0; j < 4; j++) {
            // Upgraded weapons and armor need their record
            if (mEquipInfos[i].mArmor[j].mNumber >= 1000 &&
                db::GetEquipParam(j, mEquipInfos[i].mArmor[j].mNumber) == 0) {
                const EquipParam* armor = db::GetEquipParam(j, mEquipInfos[i].mArmor[j].mNumber % 1000);
                const db::Item* item = db::GetItem(db::GetItemIdByArmor(armor));
                db::CreateUpgradeItem(item, mEquipInfos[i].mArmor[j].mNumber / 1000);
            }
            if (mEquipInfos[i].mWeapon[j].mNumber >= 1000 && GetArmsParam(0, mEquipInfos[i].mWeapon[j].mNumber) == 0) {
                const ArmsParam* weapon = GetArmsParam(0, mEquipInfos[i].mWeapon[j].mNumber % 1000);
                const db::Item* item = db::GetItem(GetItemIdByWeapon(weapon));
                db::CreateUpgradeItem(item, mEquipInfos[i].mWeapon[j].mNumber / 1000);
            }
        }
    }

    inventory->ClearUnappraisedItems();
    for (int i = 0; i < 0x100; i++) {
        inventory->AddUnappraisedWeapon(mUnappraisedItems[i] + 100000);
    }
    for (int i = 0; i < Inventory::PLAYER_ORDER_MAX; i++) {
        inventory->mPlayerOrder[i] = mPlayerOrder[i];
    }
    inventory->mPlayerOrderNum = mPlayerOrderNum;
    if (GameTask::instance_ != 0) {
        GameTask::instance_->mPlayTime = mPlayTime;
    }
}

// 0x803BD0FC
bool InventorySaveData::GetEquipData(MP::EquipData& data, int charaId, int slot) const {
    int no = db::GetPlayerTypeFromCharaId(charaId);
    if (0 <= no && no < Inventory::PARTY_MAX) {
        const PlayerEquipInfo& equipment = mEquipInfos[no];
        data.mSlot = slot;
        data.mBase.mNumber = equipment.mArmor[slot].mNumber;
        data.mBase.mHasColors = 0;
        if (equipment.mArmor[slot].mColorNo >= 0) {
            data.mBase.mOptions = mCostumeEditParams[equipment.mArmor[slot].mColorNo].mParam.mOptions;
            data.mBase.mColors = mColors[no];
            data.mBase.mHasColors = 1;
        }
        return true;
    }
    return false;
}

// 0x803BD22C
bool InventorySaveData::GetWeaponData(MP::WeaponData& data, int charaId, int slot) const {
    int no = db::GetPlayerTypeFromCharaId(charaId);
    if (0 <= no && no < Inventory::PARTY_MAX) {
        data.mSlot = slot;
        data.mWeapon = mEquipInfos[no].mWeapon[slot].mNumber;
        return true;
    }
    return false;
}

// 0x803BD2B0
int InventorySaveData::AddItem(int itemId, int num) {
    int index = GetItemIndex(itemId);
    if (index < 0) {
        return 0;
    }
    if (db::IsWeaponItemId(itemId) || db::IsArmorItemId(itemId)) {
        int count = GetItemNumAll(itemId);
        if (count + num >= 10) {
            num = 10 - count;
        }
    }
    if (num <= 0) {
        return 0;
    }
    // BUG: the limit is that of the data before version 10; now all items are in mItems.
    if (index < OLD_ITEM_MAX + OLD_ITEM2_MAX) {
        mItems[index].mNum = MIN(mItems[index].mNum + num, 99);
        for (int i = 0; i < ITEM_MAX; i++) {
            mItems[i].mOrder++;
        }
        mItems[index].mOrder = 0;
    } else {
        Inventory::ItemStruct16_old& item = mOldItems2[index - (OLD_ITEM_MAX + OLD_ITEM2_MAX)];
        item.mNum = MIN(num + item.mNum, 99);
    }
    return 1;
}

// 0x803BD49C
int InventorySaveData::GetItemNumAll(int itemId) const {
    int num = 0;
    for (int i = 0; i < ITEM_MAX; i++) {
        if (itemId == mItems[i].mId % UNIT) {
            num += mItems[i].mNum;
        }
    }
    if (db::IsWeaponItemId(itemId)) {
        for (int i = 0; i < Inventory::PARTY_MAX; i++) {
            const PlayerEquipInfo& equipment = mEquipInfos[i];
            for (int j = 0; j < 2; j++) {
                const ArmsParam* weapon = GetArmsParam(0, equipment.mWeapon[j].mNumber);
                if (i == 0 && j == 1) {
                    weapon = GetArmsParam(1, equipment.mWeapon[j].mNumber);
                }
                if (weapon != 0 && itemId == GetItemIdByWeapon(weapon) % UNIT) {
                    num++;
                }
            }
        }
    }
    if (db::IsArmorItemId(itemId)) {
        for (int i = 0; i < Inventory::PARTY_MAX; i++) {
            const PlayerEquipInfo& equipment = mEquipInfos[i];
            for (int j = 0; j < 2; j++) {
                const EquipParam* armor = db::GetEquipParam(j, equipment.mArmor[j].mNumber);
                // BUG: without % UNIT, so an upgraded armor is not counted.
                if (armor != 0 && itemId == db::GetItemIdByArmor(armor)) {
                    num++;
                }
            }
        }
    }
    return num;
}

// 0x803BD6C0
void InventorySaveData::InitNewGame(int type) {
    if (type == 2) {
        for (int i = 0; i < 4; i++) {
            mEquipInfos[2].mArmor[i].mNumber = 29;
        }
        mEquipInfos[2].mWeapon[0].mNumber = 504;  // 「エンペラー」
        for (int i = 0; i < ITEM_MAX; i++) {
            const db::Item* item = db::GetItemByIndex(i);
            if (item != 0 && item->mMenuCategory == db::Item::CATEGORY_PRECIOUS &&
                item->mId != ITEM_INVISIBLE_DYE_UPPER &&
                item->mId != ITEM_INVISIBLE_DYE_LOWER && item->mId != ITEM_DRAGON_SKIN &&
                item->mId != ITEM_LENSES) {
                // BUG: the same limit as in AddItem.
                if (i < OLD_ITEM_MAX + OLD_ITEM2_MAX) {
                    mItems[i].mNum = 0;
                } else {
                    mOldItems2[i - (OLD_ITEM_MAX + OLD_ITEM2_MAX)].mNum = 0;
                }
            }
        }
    }
}

// 0x803BD79C
void ConfigSaveData::Load() {
    if (GameLoadTask::GetSaveDataVersion() >= 7) {
        Config::PlayerConfig player = Config::instance_->GetPlayerConfig();
        player.mAlwaysBirdview = (mFlags & FLAG_ALWAYS_BIRDVIEW) == FLAG_ALWAYS_BIRDVIEW;
        Config::instance_->SetPlayerConfig(player);
        SetConfig::instance_->mController = mController;
        SetConfig::instance_->mCamera = mCamera;
        SetConfig::instance_->mBattleUI = mBattleUI;
        SetConfig::instance_->mEventUI = mEventUI;
        SetConfig::instance_->SetSound(mSound);
        SetConfig::instance_->SetBrightness(mBrightness);
    }
    // Settings of the camera that the old versions did not have
    if (GameLoadTask::GetSaveDataVersion() < 8) {
        SetConfig::CameraConfig& camera = SetConfig::instance_->mCamera;
        camera.mAttackTurnSpeed = 1.0f;
        camera.mTurnSpeed = 1.0f;
        camera.mRollbackSpeed = 0.8f;
        camera.mCameraRotSpeed = 1.0f;
        camera.mRotDelay = 31.0f;
        camera.mFlags = SetConfig::FLAG_AMBIENT_CAMERA;
    }
    if (GameLoadTask::GetSaveDataVersion() < 14) {
        SetConfig::instance_->mCamera.mTurnSpeed = 1.0f;
        SetConfig::instance_->mCamera.mRotDelay = 1.0f;
    }
    if (GameLoadTask::GetSaveDataVersion() < 15) {
        SetConfig::instance_->mCamera.mAttackTurnSpeed = 1.0f;
    }
}

GameSaveData::GameSaveData() : mIsSaved(0) {}

// Inlined in the next function, the name is descriptive.
inline void ConfigSaveData::Save() {
    mMagic = MAGIC;
    mFlags = 0;
    mFlags |= Config::instance_->GetPlayerConfig().mAlwaysBirdview != 0;
    mController = SetConfig::instance_->GetController();
    mCamera = SetConfig::instance_->GetCamera();
    mBattleUI = SetConfig::instance_->GetBattleUI();
    mEventUI = SetConfig::instance_->GetEventUI();
    mSound = SetConfig::instance_->mSound;
    mBrightness = SetConfig::instance_->mBrightness;
}

// It is that of the file, see tns/save_format.hpp.
inline unsigned int GameSaveData::CalcCrc(int version) const {
    return tns::save::calcDataCrc(*this, version);
}

// 0x803BDEE4
void GameSaveData::Save() {
    mIsSaved = 1;
    if (GameTimer::instance_ != 0) {
        GameTimer::instance_->Save();
    }
    if (GameBgm::instance_ != 0) {
        GameBgm::instance_->SaveToFlags();
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0) {
        GameTask::instance_->GetCurrentMap()->SaveAreaToFlags();
    }
    if (EnvSeManager::instance_ != 0) {
        EnvSeManager::instance_->SaveToFlags();
    }
    mMap.Save();
    mPlayerInfo.Save();
    mStatusInfo.Save();
    mEnemyInfo.Save();
    mGimmickInfo.Save();
    mInventoryInfo.Save();
    mConfigInfo.Save();

    InitNewGame(mMap.mGlobalFlag[GLOBAL_FLAG_SAVE_TYPE]);
    mCrc = CalcCrc(GameSaveDataHeader::VERSION);
}

// 0x803BE550
void GameSaveData::SetCrc(int version) {
    mCrc = CalcCrc(version);
}

// 0x803BE590
void GameSaveData::LoadCommon() {
    mInventoryInfo.Load();
    mStatusInfo.Load();
    mMap.LoadFlags();
    mConfigInfo.Load();
    if (GameTimer::instance_ != 0) {
        GameTimer::instance_->Load();
    }
    if (EnvSeManager::instance_ != 0) {
        EnvSeManager::instance_->LoadFromFlags();
    }
}

// 0x803BE670
void GameSaveData::LoadMap() {
    mMap.LoadMap();
    if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0) {
        GameTask::instance_->GetCurrentMap()->LoadAreaFromFlags();
    }
}

// Inlined in the next function, the name is descriptive.
inline void GimmickSaveData::Load() {
    for (GimmickCommon* gimmick = GimmickManager::instance_->GetHead(); gimmick != 0; gimmick = gimmick->GetNext()) {
        int i;
        for (i = 0; i < GIMMICK_MAX; i++) {
            if ((mGimmicks[i].mFlags & FLAG_VALID) != FLAG_VALID) {
                break;
            }
            if (mGimmicks[i].mId == gimmick->GetId() && mGimmicks[i].mNo == gimmick->GetNo()) {
                break;
            }
        }
        if (i != GIMMICK_MAX && (mGimmicks[i].mFlags & FLAG_VALID) == FLAG_VALID) {
            gimmick->SetGimmickState(mGimmicks[i].mState);
        }
    }
}

// 0x803BE6B8
void GameSaveData::LoadCharas() {
    mPlayerInfo.Load();
    mStatusInfo.LoadSceneMembers();
    mEnemyInfo.Load();
    mGimmickInfo.Load();
    if (GameBgm::instance_ != 0) {
        GameBgm::instance_->LoadFromFlags();
    }
}

// 0x803BE850. The byte order is changed where the file is read and written, by tns::save.
void GameSaveData::Swap() {}

// 0x803BE854
int GameSaveData::IsBroken() const {
    if (GameLoadTask::GetSaveDataVersion() >= 12 && mCrc != CalcCrc(GameLoadTask::GetSaveDataVersion())) {
        return 1;
    }
    return 0;
}

GameSaveDataHeader::GameSaveDataHeader() : mIsValid(0) {}

// 0x803BE8C0
void GameSaveDataHeader::Create(const GameSaveData& data, const OSCalendarTime& time) {
    mIsValid = 1;
    mVersion = VERSION;
    mTime = time;
    mMapInfo = data.mMap.mMapInfo;
    mPlayTime = data.mInventoryInfo.mPlayTime;
    mChapterNo = data.mMap.mChapterNo;
    mIsClear = data.mMap.mGlobalFlag[GLOBAL_FLAG_SECOND_PLAYTHROUGH];
    mStoryLogNo = data.mMap.mGlobalFlag[GLOBAL_FLAG_STORY_LOG];
    mIsDemo = Config::instance_->mIsDemo != 0;
    int num = 0;
    mMembers.Clear();
    for (PlayerTask* player = PlayerManager::instance_->GetCharaTop(); player != 0; player = player->GetNext()) {
        mMembers.mMembers[num].mCharaId = player->GetCharaId();
        mMembers.mMembers[num].mLevel = player->GetStatus()->mBaseParam.mLv;
        num++;
        if (num >= MEMBER_MAX) {
            break;
        }
    }
    SetCrc();
}

// 0x803BEA08
void GameSaveDataHeader::SetMembers(GameSaveDataHeader& other) {
    for (int i = 0; i < MEMBER_MAX; i++) {
        mMembers.mMembers[i].mCharaId = other.mMembers.mMembers[i].mCharaId;
        mMembers.mMembers[i].mLevel = other.mMembers.mMembers[i].mLevel;
    }
}

// 0x803BEA7C
void GameSaveDataHeader::SetCrc() {
    mCrc = tns::save::calcHeaderCrc(*this);
}

// 0x803BEAB4
int GameSaveDataHeader::IsEnable() const {
    if (Config::instance_->mIsDemo != 0) {
        return mIsValid != 0 && mVersion >= 9 && mIsDemo != 0;
    }
    if (mVersion >= 9) {
        return mIsValid != 0 && mVersion >= 6 && mIsDemo == 0;
    }
    return mIsValid != 0 && mVersion >= 6;
}

// 0x803BEB54
int GameSaveDataHeader::IsBroken() const {
    if (mVersion >= 13 && mCrc != tns::save::calcHeaderCrc(*this)) {
        return 1;
    }
    return 0;
}
