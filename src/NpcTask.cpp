#include "NpcTask.h"

#include "MemoryTag.h"
#include "NpcManager.h"

inline NpcTask::NpcTask(atn::Task* parent, int charaId)
    : CharaTask(parent, TYPE_NPC, charaId), mNext(0), mIsTpc(0), mCrowdTypeNo(-1) {
    if (NpcManager::instance_ != 0) {
        mUnique = NpcManager::instance_->GetNewId();
        NpcManager::instance_->AddChara(this);
    }
}

NpcTask* NpcTask::SetTask(atn::Task* parent, int charaId) {
    if (parent != 0) {
        return new (MEMORY_TAG_3, "", "", 0) NpcTask(parent, charaId);
    }
    return 0;
}

NpcTask::~NpcTask() {
    if (NpcManager::instance_ != 0) {
        NpcManager::instance_->RemoveChara(this);
    }
}

bool NpcTask::Query() {
    return !IsLoading();
}

void NpcTask::Execute() {
    ControlAction();
    Update();
}

void NpcTask::Draw() {
    DrawRegister();
}

void NpcTask::LinkTail(NpcTask* task) {
    NpcTask* last = this;
    while (last->mNext != 0) {
        last = last->mNext;
    }
    last->mNext = task;
}

void NpcTask::Unlink(NpcTask* task) {
    NpcTask* prev = 0;
    NpcTask* current = this;
    while (current != task) {
        prev = current;
        current = current->mNext;
    }
    if (current == task && prev != 0) {
        prev->mNext = current->mNext;
    }
}

NpcTask* NpcTask::GetPrev() {
    if (NpcManager::instance_ != 0) {
        NpcTask* task = NpcManager::instance_->GetCharaTop();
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
