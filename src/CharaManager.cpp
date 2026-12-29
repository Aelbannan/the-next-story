#include "CharaManager.h"
#include "db/CharaParam.h"

template <>
CharaManager<PlayerTask>::CharaManager(atn::Task* parent) : atn::Task(parent) {
    mHead = 0;
    mCount = 0;
    mLastId = 0;
}

template <>
void CharaManager<PlayerTask>::Execute() {
    PlayerTask* task = mHead;
    while (task != 0) {
        if (task->GetModel()->mReloadTextures) {
            task->GetModel()->IsLoading();
        }
        if (task->IsFreezeTask()) {
            task->mFreezeFrame++;
        } else {
            task->mFreezeFrame = 0;
        }
        task = task->GetNext();
    }
}

template <>
void CharaManager<PlayerTask>::Draw() {
    PlayerTask* task = mHead;
    while (task != 0) {
        if (task->mReleaseTextures) {
            task->GetModel()->mMaterialSet.ReleaseTextures();
            task->mReleaseTextures = 0;
        }
        task = task->GetNext();
    }
}

template <>
void CharaManager<PlayerTask>::AddChara(PlayerTask* task) {
    mCount++;
    if (mHead != 0) {
        mHead->LinkTail(task);
    } else {
        mHead = task;
    }
}

template <>
void CharaManager<PlayerTask>::RemoveChara(PlayerTask* task) {
    mCount--;
    if (task == mHead) {
        mHead = mHead->GetNext();
    } else {
        mHead->Unlink(task);
    }
}

template <>
void CharaManager<PlayerTask>::StartAll() {
    PlayerTask* task = mHead;
    while (task != 0) {
        task->SetControlMode(CharaTask::CONTROL_MODE_AI);
        task->SetTaskPause(0);
        task = task->GetNext();
    }
}

template <>
void CharaManager<PlayerTask>::DeleteAll() {
    PlayerTask* task = mHead;
    while (task != 0) {
        task->DeleteTask();
        task = task->GetNext();
    }
}

template <>
PlayerTask* CharaManager<PlayerTask>::GetCharaBottom() {
    PlayerTask* last = 0;
    PlayerTask* task = mHead;
    // BUG: a character that is the only one is not found.
    if (task != 0 && task->GetNext() != 0) {
        last = task;
        while (last->GetNext() != 0) {
            last = last->GetNext();
        }
    }
    return last;
}

template <>
PlayerTask* CharaManager<PlayerTask>::FindByCharaId(int value) {
    PlayerTask* task = mHead;
    while (task != 0) {
        if (value == task->GetCharaId()) {
            return task;
        }
        task = task->GetNext();
    }
    return 0;
}

template <>
PlayerTask* CharaManager<PlayerTask>::FindByScriptId(int value) {
    PlayerTask* task = mHead;
    while (task != 0) {
        if (value == task->GetScriptId()) {
            return task;
        }
        task = task->GetNext();
    }
    return 0;
}

template <>
PlayerTask* CharaManager<PlayerTask>::GetIndexChara(int index) {
    PlayerTask* task = mHead;
    int i = 0;
    while (task != 0) {
        if (index == i) {
            return task;
        }
        task = task->GetNext();
        i++;
    }
    return 0;
}

template <>
PlayerTask* CharaManager<PlayerTask>::FindByPlayerType(int playerType) {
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

template <>
CharaManager<EnemyTask>::CharaManager(atn::Task* parent) : atn::Task(parent) {
    mHead = 0;
    mCount = 0;
    mLastId = 0;
}

template <>
void CharaManager<EnemyTask>::Execute() {
    EnemyTask* task = mHead;
    while (task != 0) {
        if (task->GetModel()->mReloadTextures) {
            task->GetModel()->IsLoading();
        }
        if (task->IsFreezeTask()) {
            task->mFreezeFrame++;
        } else {
            task->mFreezeFrame = 0;
        }
        task = task->GetNext();
    }
}

template <>
void CharaManager<EnemyTask>::Draw() {
    EnemyTask* task = mHead;
    while (task != 0) {
        if (task->mReleaseTextures) {
            task->GetModel()->mMaterialSet.ReleaseTextures();
            task->mReleaseTextures = 0;
        }
        task = task->GetNext();
    }
}

template <>
void CharaManager<EnemyTask>::AddChara(EnemyTask* task) {
    mCount++;
    if (mHead != 0) {
        mHead->LinkTail(task);
    } else {
        mHead = task;
    }
}

template <>
void CharaManager<EnemyTask>::RemoveChara(EnemyTask* task) {
    mCount--;
    if (task == mHead) {
        mHead = mHead->GetNext();
    } else {
        mHead->Unlink(task);
    }
}

template <>
void CharaManager<EnemyTask>::StartAll() {
    EnemyTask* task = mHead;
    while (task != 0) {
        task->SetControlMode(CharaTask::CONTROL_MODE_AI);
        task->SetTaskPause(0);
        task = task->GetNext();
    }
}

template <>
void CharaManager<EnemyTask>::DeleteAll() {
    EnemyTask* task = mHead;
    while (task != 0) {
        task->DeleteTask();
        task = task->GetNext();
    }
}

template <>
EnemyTask* CharaManager<EnemyTask>::GetCharaBottom() {
    EnemyTask* last = 0;
    EnemyTask* task = mHead;
    // BUG: a character that is the only one is not found.
    if (task != 0 && task->GetNext() != 0) {
        last = task;
        while (last->GetNext() != 0) {
            last = last->GetNext();
        }
    }
    return last;
}

template <>
EnemyTask* CharaManager<EnemyTask>::FindByScriptId(int value) {
    EnemyTask* task = mHead;
    while (task != 0) {
        if (value == task->GetScriptId()) {
            return task;
        }
        task = task->GetNext();
    }
    return 0;
}

template <>
CharaManager<NpcTask>::CharaManager(atn::Task* parent) : atn::Task(parent) {
    mHead = 0;
    mCount = 0;
    mLastId = 0;
}

template <>
void CharaManager<NpcTask>::Execute() {
    NpcTask* task = mHead;
    while (task != 0) {
        if (task->GetModel()->mReloadTextures) {
            task->GetModel()->IsLoading();
        }
        if (task->IsFreezeTask()) {
            task->mFreezeFrame++;
        } else {
            task->mFreezeFrame = 0;
        }
        task = task->GetNext();
    }
}

template <>
void CharaManager<NpcTask>::Draw() {
    NpcTask* task = mHead;
    while (task != 0) {
        if (task->mReleaseTextures) {
            task->GetModel()->mMaterialSet.ReleaseTextures();
            task->mReleaseTextures = 0;
        }
        task = task->GetNext();
    }
}

template <>
void CharaManager<NpcTask>::AddChara(NpcTask* task) {
    mCount++;
    if (mHead != 0) {
        mHead->LinkTail(task);
    } else {
        mHead = task;
    }
}

template <>
void CharaManager<NpcTask>::RemoveChara(NpcTask* task) {
    mCount--;
    if (task == mHead) {
        mHead = mHead->GetNext();
    } else {
        mHead->Unlink(task);
    }
}

template <>
void CharaManager<NpcTask>::StartAll() {
    NpcTask* task = mHead;
    while (task != 0) {
        task->SetControlMode(CharaTask::CONTROL_MODE_AI);
        task->SetTaskPause(0);
        task = task->GetNext();
    }
}

template <>
NpcTask* CharaManager<NpcTask>::GetCharaBottom() {
    NpcTask* last = 0;
    NpcTask* task = mHead;
    // BUG: a character that is the only one is not found.
    if (task != 0 && task->GetNext() != 0) {
        last = task;
        while (last->GetNext() != 0) {
            last = last->GetNext();
        }
    }
    return last;
}

template <>
NpcTask* CharaManager<NpcTask>::FindByScriptId(int value) {
    NpcTask* task = mHead;
    while (task != 0) {
        if (value == task->GetScriptId()) {
            return task;
        }
        task = task->GetNext();
    }
    return 0;
}
