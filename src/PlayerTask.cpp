#include "PlayerTask.h"

#include "CoopPlayers.h"
#include "FriendArganan.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "SpecialEnemyBase.h"
#include "db/CharaParam.h"

PlayerTask* PlayerTask::SetTask(atn::Task* parent, int type, int charaId) {
    if (parent != 0) {
        const db::CharaIdTable* record = db::GetCharaIdTableFromCharaId(charaId);
        if (record != 0 && record->mSpecialType == SpecialEnemyBase::TYPE_FR_ARGANAN) {
            return new (MEMORY_TAG_3, "", "", 0) FriendArganan(parent, type, charaId);
        }
        return new (MEMORY_TAG_3, "", "", 0) PlayerTask(parent, type, charaId);
    }
    return 0;
}

PlayerTask::PlayerTask(atn::Task* parent, int type, int charaId) : BattleCharaTask(parent, type, charaId), mNext(0) {
    mUnique = PlayerManager::instance_->GetNewId();
    PlayerManager::instance_->AddChara(this);
    SetTeam(0);
}

PlayerTask::~PlayerTask() {
    CoopPlayers::Forget(this);
    if (PlayerManager::instance_ != 0) {
        PlayerManager::instance_->RemoveChara(this);
    }
}

void PlayerTask::Execute() {
    CoopPlayers::Execution execution(this);
    CoopPlayers::Scope scope(this == CoopPlayers::GetPlayer(CoopPlayers::PLAYER_SECOND));
    ExecuteChara();
}

void PlayerTask::LinkTail(PlayerTask* task) {
    PlayerTask* last = this;
    while (last->mNext != 0) {
        last = last->mNext;
    }
    last->mNext = task;
}

void PlayerTask::Unlink(PlayerTask* task) {
    PlayerTask* prev = 0;
    PlayerTask* current = this;
    while (current != task) {
        prev = current;
        current = current->mNext;
    }
    if (current == task && prev != 0) {
        prev->mNext = current->mNext;
    }
}

PlayerTask* PlayerTask::GetPrev() {
    if (PlayerManager::instance_ != 0) {
        PlayerTask* task = PlayerManager::instance_->GetCharaTop();
        if (task != 0) {
            if (this == task) {
                while (task->mNext != 0) {
                    task = task->mNext;
                }
            } else {
                while (task->mNext != this) {
                    task = task->mNext;
                }
            }
            return task;
        }
    }
    return 0;
}
