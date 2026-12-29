#include "NpcManager.h"

#include "MemoryTag.h"

NpcManager* NpcManager::instance_;

NpcManager* NpcManager::SetTask(atn::Task* parent) {
    if (parent != 0 && instance_ == 0) {
        instance_ = new (MEMORY_TAG_3, "", "", 0) NpcManager(parent);
    }
    return instance_;
}

NpcManager::NpcManager(atn::Task* parent) : CharaManager<NpcTask>(parent), mMindowsFolder(0) {
    for (unsigned int i = 0; i < mTpcs.size(); i++) {
        mTpcs[i] = 0;
    }
}

NpcManager::~NpcManager() {
    instance_ = 0;
}

bool NpcManager::Query() {
    if (IsChildTaskAllQueried()) {
        mMindowsFolder = mFolder.CreateFolder("NpcManager");
        return true;
    }
    return false;
}

void NpcManager::CreateNpcs() {
    for (int i = 1; i < 7; i++) {
        NpcTask*& npc = mTpcs[i - 1];
        if (npc == 0 && i != 4) {
            NpcTask* task = NpcTask::SetTask(this, 100001 + i * 100);
            task->SetTaskPause(1);
            task->mIsTpc = 1;
            task->SetScriptId(-i * 100);
            task->GetAIData()->mIsAssigned = 1;
            npc = task;
        }
    }
}

void NpcManager::DeleteNpcs() {
    for (unsigned int i = 0; i < mTpcs.size(); i++) {
        NpcTask*& npc = mTpcs[i];
        if (npc != 0) {
            npc->DeleteTask();
        }
        npc = 0;
    }
}

void NpcManager::DeleteOtherNpcs() {
    NpcTask* task = mHead;
    while (task != 0) {
        bool found = false;
        for (unsigned int i = 0; i < mTpcs.size(); i++) {
            NpcTask*& npc = mTpcs[i];
            if (npc == task) {
                found = true;
                break;
            }
        }
        if (!found) {
            task->DeleteTask();
        }
        task = task->GetNext();
    }
}

int NpcManager::IsNpcsLoading() {
    int loading = 0;
    for (unsigned int i = 0; i < mTpcs.size(); i++) {
        NpcTask*& npc = mTpcs[i];
        if (npc != 0 && !npc->IsFreezeTask()) {
            if (npc->IsQueriedTask()) {
                npc->SetTaskPause(0);
                npc->FreezeTask();
                for (unsigned int j = 0; j < npc->GetModel()->GetMotionMax(); j++) {
                    npc->GetModel()->ReleaseMotion(j);
                }
                npc->mMotionSet.Release();
            } else {
                loading = 1;
            }
        }
    }
    return loading;
}
