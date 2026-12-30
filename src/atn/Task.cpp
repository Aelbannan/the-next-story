#include "atn/Task.h"

#include "atn/RenderManager.h"

namespace atn {

// 0x8087EFF0, set by DeleteTask() so that DestroyDeletedRoot() searches the tree for tasks to delete.
static int sDeleteRequested;

// The result is not used in this build; probably what is left of an assertion.
static inline Task* CheckTask(Task* task) {
    if (task != 0) {
        TaskBase::IsLivingTask(task);
    }
    return task;
}

static inline Task* GetNext(Task* task) {
    if (task != 0) {
        task = task->GetNextSibling();
    }
    return task;
}

Task::Task(Task* parent) : TaskBase(0) {
    Init(parent);
}

void Task::Init(Task* parent) {
    mFirstChild = 0;
    mNextSibling = 0;
    mFlags = 0;
    if (parent != 0) {
        CheckTask(parent)->AddChild(this);
        mRoot = parent->mRoot;
        if (mRoot != parent) {
            parent->mChildCount++;
        }
    } else {
        mRoot = this;
        mParent = 0;
        mFlags |= 0x52;
    }
    mChildCount = 0;
    mDeleteCallBackTask = 0;
    mDeleteCallBackId = 0;
    mDeleteDelay = 0;
    mRoot->mChildCount++;
    gTaskInfo.mCount++;
    mDeleteFunc = 0;
}

Task::~Task() {
    DestroyChildren();
    if (mParent != 0) {
        mParent->RemoveChild(this);
    }
    gTaskInfo.mCount--;
    mRoot->mChildCount--;
    // BUG: RemoveChild has set mParent to 0, so this never happens and mChildCount of the parent never gets smaller.
    if (mParent != 0 && mRoot != mParent) {
        mRoot->mChildCount--;
    }
    mFlags = 0;
}

void Task::DeleteTask() {
    CheckTask(this);
    if (!IsDeleteRequestedTask()) {
        mDeleteDelay = 1;
        sDeleteRequested = 1;
        mFlags |= TASK_FLAG_DELETE;
    }
}

void Task::Destroy() {
    mFlags |= 0x40;
    if (mDeleteCallBackTask != 0 && IsLivingTask(mDeleteCallBackTask) &&
        mDeleteCallBackId == mDeleteCallBackTask->mId) {
        mDeleteCallBackTask->DeleteCallBack(this);
        mDeleteCallBackTask = 0;
        mDeleteCallBackId = 0;
    }
    if (mDeleteFunc == 0) {
        delete this;
    } else {
        mDeleteFunc(this);
    }
}

void Task::SetTaskPause(int pause) {
    if (pause != 0) {
        mFlags |= TASK_FLAG_PAUSE;
    } else {
        mFlags &= ~TASK_FLAG_PAUSE;
    }
}

void Task::LoopExecute() {
    CheckTask(this);
    if (mParent != 0 && (mFlags & TASK_FLAG_ROOT) == 0) {
        return;
    }
    if (IsDeleteRequestedTask()) {
        return;
    }
    if (!IsPausedTask()) {
        ExecuteChildren();
    } else {
        QueryChildren();
    }
}

void Task::QueryChildren() {
    Task* task = GetFirstChild();
    if (task != 0) {
        do {
            unsigned int flags = task->GetFlags();
            if ((flags & TASK_FLAG_DELETE) == TASK_FLAG_DELETE || (flags & TASK_FLAG_FREEZE)) {
                continue;
            }
            if (!(flags & TASK_FLAG_QUERIED)) {
                if (task->Query()) {
                    task->mFlags |= TASK_FLAG_QUERIED;
                }
                flags = task->GetFlags();
            }
            if (!(flags & (TASK_FLAG_DELETE | TASK_FLAG_FREEZE))) {
                task->QueryChildren();
            }
        } while ((task = GetNext(task)) != 0);
    }
}

void Task::ExecuteChildren() {
    Task* task = GetFirstChild();
    if (task != 0) {
        do {
            unsigned int flags = task->GetFlags();
            if ((flags & TASK_FLAG_DELETE) == TASK_FLAG_DELETE || (flags & TASK_FLAG_FREEZE)) {
                continue;
            }
            if (!(flags & TASK_FLAG_QUERIED)) {
                if (task->Query()) {
                    task->mFlags |= TASK_FLAG_QUERIED;
                }
                flags = task->GetFlags();
            }
            if ((flags & (TASK_FLAG_DELETE | TASK_FLAG_PAUSE | TASK_FLAG_QUERIED |
                          TASK_FLAG_FREEZE)) == TASK_FLAG_QUERIED) {
                task->Execute();
                task->mFlags |= TASK_FLAG_EXECUTED;
            }
            if (!(task->mFlags & (TASK_FLAG_DELETE | TASK_FLAG_FREEZE))) {
                if (!task->IsPausedTask()) {
                    task->ExecuteChildren();
                } else {
                    task->QueryChildren();
                }
            }
        } while ((task = GetNext(task)) != 0);
    }
}

void Task::DrawRoot() {
    CheckTask(this);
    if (mParent != 0 && (mFlags & TASK_FLAG_ROOT) == 0) {
        return;
    }
    if (IsDeleteRequestedTask() || IsFreezeTask()) {
        return;
    }
    DrawChildren();
}

void Task::DrawTree() {
    if (mFlags & (TASK_FLAG_DELETE | TASK_FLAG_FREEZE)) {
        return;
    }
    if ((mFlags & (TASK_FLAG_QUERIED | TASK_FLAG_EXECUTED)) == (TASK_FLAG_QUERIED | TASK_FLAG_EXECUTED)) {
        Draw();
    }
    if (!(mFlags & (TASK_FLAG_DELETE | TASK_FLAG_FREEZE))) {
        DrawChildren();
    }
}

void Task::DrawChildren() {
    Task* task = GetFirstChild();
    if (task != 0) {
        do {
            const unsigned int views = task->mFlags & TASK_FLAG_VIEWS;
            if (views != TASK_FLAG_VIEW_SECOND) {
                int& ownViews = RenderManager::instance_->mOwnViews;
                const int parentViews = ownViews;
                if (views != 0) {
                    ownViews = (views & TASK_FLAG_VIEW_SECOND) != 0 ? RenderManager::VIEW_BOTH : RenderManager::VIEW_FIRST;
                }
                task->DrawTree();
                ownViews = parentViews;
            }
            task = task->GetNextSibling();
        } while (task != 0);
    }
}

void Task::DestroyDeletedRoot() {
    CheckTask(this);
    if (mParent != 0 && (mFlags & TASK_FLAG_ROOT) == 0) {
        return;
    }
    if (sDeleteRequested != 0) {
        DestroyDeletedChildren();
    }
    sDeleteRequested = 0;
}

void Task::DestroyDeletedChildren() {
    Task* task = GetFirstChild();
    if (task != 0) {
        do {
            if (task->IsDeleteRequestedTask()) {
                task->mDeleteDelay--;
                if (task->mDeleteDelay <= 0) {
                    task->DestroyChildren();
                    Task* next = task->GetNextSibling();
                    task->Destroy();
                    task = next;
                }
            } else if (task != 0) {
                task->DestroyDeletedChildren();
                task = task->GetNextSibling();
            }
        } while (task != 0);
    }
}

void Task::DestroyChildren() {
    if (mFirstChild != 0) {
        mFirstChild->DestroySiblings();
    }
}

void Task::DestroySiblings() {
    CheckTask(this);
    Task* next = GetNextSibling();
    if (next != 0) {
        next->DestroySiblings();
    }
    Task* child = GetFirstChild();
    if (child != 0) {
        child->DestroySiblings();
    }
    Destroy();
}

void Task::SetDeleteCallBack(Task* task) {
    if (task != 0) {
        CheckTask(task);
        task->mDeleteCallBackTask = this;
        task->mDeleteCallBackId = mId;
    } else if (mDeleteCallBackTask != 0) {
        mDeleteCallBackTask = 0;
        mDeleteCallBackId = 0;
    }
}

bool Task::IsChildTaskAllQueried() {
    Task* child = mFirstChild;
    if (child != 0) {
        return child->IsQueriedAll();
    }
    return true;
}

bool Task::IsQueriedAll() {
    bool queried = true;
    if (!IsQueriedTask()) {
        return false;
    }
    if (mFirstChild != 0) {
        queried = CheckTask(mFirstChild)->IsQueriedAll();
    }
    if (queried && mNextSibling != 0) {
        queried = CheckTask(mNextSibling)->IsQueriedAll();
    }
    return queried;
}

void Task::FreezeChildTasks() {
    if (mFirstChild != 0) {
        mFirstChild->FreezeSiblingTasks();
    }
}

void Task::FreezeSiblingTasks() {
    if (mFirstChild != 0) {
        CheckTask(mFirstChild)->FreezeSiblingTasks();
    }
    if (mNextSibling != 0) {
        CheckTask(mNextSibling)->FreezeSiblingTasks();
    }
    FreezeTask();
}

void Task::MeltChildTasks() {
    if (mFirstChild != 0) {
        mFirstChild->MeltSiblingTasks();
    }
}

void Task::MeltSiblingTasks() {
    if (mFirstChild != 0) {
        CheckTask(mFirstChild)->MeltSiblingTasks();
    }
    if (mNextSibling != 0) {
        CheckTask(mNextSibling)->MeltSiblingTasks();
    }
    MeltTask();
}

}  // namespace atn
