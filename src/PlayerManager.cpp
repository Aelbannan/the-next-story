#include "PlayerManager.h"

#include "GameScene.h"
#include "GameTask.h"
#include "MapTask.h"
#include "MP/Manager2.h"
#include "MemoryTag.h"
#include "TeamAIManager.h"
#include "db/CharaParam.h"

PlayerManager* PlayerManager::instance_;

PlayerManager* PlayerManager::SetTask(atn::Task* parent) {
    if (parent != 0 && instance_ == 0) {
        instance_ = new (MEMORY_TAG_3, "", "", 0) PlayerManager(parent);
    }
    return instance_;
}

PlayerManager::PlayerManager(atn::Task* parent)
    : CharaManager<PlayerTask>(parent), mFirstPlayer(0), mFolder(), mMindowsFolder(0) {
    mMindowsFolder = mFolder.CreateFolder("PlayerManager");
}

PlayerManager::~PlayerManager() {
    instance_ = 0;
}

bool PlayerManager::Query() {
    return IsChildTaskAllQueried() != 0;
}

void PlayerManager::CreatePlayer(int mapType) {
    if (mapType == MapTask::MAP_TYPE_MP_COOP || mapType == MapTask::MAP_TYPE_MP_PVP) {
        int charaId = db::CHARA_ID_MP_ELZA;
        MP::PlayerInfo* info = MP::Manager2::instance_->GetMyPlayerInfo();
        if (info != 0) {
            charaId += info->mSetting.mChara;
        }
        PlayerTask* player = PlayerTask::SetTask(this, CharaTask::TYPE_PLAYER, charaId);
        player->SetTaskPause(1);
        player->SetScriptId(-1);
        while (player != mHead) {
            PlayerTask* head = mHead;
            RemoveChara(head);
            head->SetNext(0);
            AddChara(head);
        }
    } else {
        PlayerTask* player = PlayerTask::SetTask(this, CharaTask::TYPE_PLAYER, db::CHARA_ID_ELZA);
        player->SetTaskPause(1);
        player->SetScriptId(-1);
    }
    mFirstPlayer = mHead;
}

void PlayerManager::StartAll() {
    GameTask::instance_->GetCurrentMap();  // the result is not used
    PlayerTask* player = mHead;
    while (player != 0) {
        if (mHead == player) {
            player->SetType(CharaTask::TYPE_PLAYER);
        } else {
            player->SetType(CharaTask::TYPE_FRIEND);
        }
        player->ResetControl(0, 0, 0);
        player->SetTaskPause(0);
        player->Activate();
        player = player->GetNext();
    }
}

void PlayerManager::SetLeader(PlayerTask* player, int swapScriptId) {
    if (mHead == player) {
        return;
    }
    mHead->SetType(CharaTask::TYPE_FRIEND);
    player->SetType(CharaTask::TYPE_PLAYER);
    if (player->IsFreezeTask()) {
        player->Activate();
    }
    if (GameTask::instance_ != 0) {
        GameTask::instance_->SetGamePausePlayer(player);
    }
    if (swapScriptId != 0) {
        SwapScriptIds(mHead, player);
    }
    if (mHead->GetCharaId() == db::CHARA_ID_ELZA) {
        mHead->ResetStrategyAi(0, atn::constant::VEC3_ZERO, 0.0f);
        if (swapScriptId == 0) {
            mHead->Deactivate();
        }
    }
    if (player->GetCharaId() == db::CHARA_ID_ELZA) {
        player->SetScriptId(-1);
        if (swapScriptId == 0) {
            player->Activate();
        }
    }
    RemoveChara(player);
    player->SetNext(mHead);
    mHead = player;
    mCount++;
}

// Inlined in PlayerManager::SetLeader, the name is descriptive.
void PlayerManager::SwapScriptIds(PlayerTask* a, PlayerTask* b) {
    int scriptId = a->GetScriptId();
    a->SetScriptId(b->GetScriptId());
    b->SetScriptId(scriptId);

    GameScene* scene = GameTask::instance_->GetCurrentScene();
    for (unsigned int i = 0; i < scene->mFriendTeamList.size(); i++) {
        if (scene->mFriendTeamList[i].mLeader == a) {
            scene->mFriendTeamList[i].mLeader = b;
        } else if (scene->mFriendTeamList[i].mLeader == b) {
            scene->mFriendTeamList[i].mLeader = a;
        }
        for (int j = 0; j < 32; j++) {
            if (scene->mFriendTeamList[i].mMembers[j] == a) {
                scene->mFriendTeamList[i].mMembers[j] = b;
            } else if (scene->mFriendTeamList[i].mMembers[j] == b) {
                scene->mFriendTeamList[i].mMembers[j] = a;
            }
        }
    }

    int i;
    TeamAIManager* teamManager = TeamAIManager::instance_;
    for (i = 0; i < (int)teamManager->GetTeamNum(); i++) {
        teamManager->GetTeam(i).FindMembers();
    }
}

PlayerTask* PlayerManager::MoveToFront(PlayerTask* player) {
    PlayerTask* previous = 0;
    for (PlayerTask* task = mHead; task != player; task = task->GetNext()) {
        if (task == 0) {
            return 0;  // not in the list
        }
        previous = task;
    }
    if (previous != 0) {
        previous->SetNext(player->GetNext());
        player->SetNext(mHead);
        mHead = player;
    }
    return previous;
}

void PlayerManager::MoveBehind(PlayerTask* player, PlayerTask* previous) {
    if (player != 0 && previous != 0) {
        mHead = player->GetNext();
        player->SetNext(previous->GetNext());
        previous->SetNext(player);
    }
}

PlayerTask* PlayerManager::GetPlayerByType(int playerType) {
    int charaId = db::GetCharaIdFromPlayerType(playerType);
    PlayerTask* task = mHead;
    while (task != 0) {
        if (charaId == task->GetCharaId()) {
            return task;
        }
        task = task->GetNext();
    }
    return 0;
}

void PlayerManager::DeleteMembers() {
    PlayerTask* task = mHead->GetNext();
    while (task != 0) {
        task->DeleteTask();
        task = task->GetNext();
    }
}
