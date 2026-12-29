#include "atn/TaskBase.h"

namespace atn {

// 0x807C75D0, the mark of every living task
static const unsigned long long sTaskTag = *(const unsigned long long*)"XTASKTAG";

TaskInfo gTaskInfo;

TaskBase::TaskBase(int unused) {
    mId = ++gTaskInfo.mLastId;
    mKey = sTaskTag;
}

TaskBase::~TaskBase() {
    mId = 0;
    mKey = 0;
}

int TaskBase::IsLivingTask(const TaskBase* task) {
    if (task != 0 && task->mKey == sTaskTag && task->mId != 0) {
        return 1;
    }
    return 0;
}

}  // namespace atn
