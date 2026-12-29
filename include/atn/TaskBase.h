#ifndef ATN_TASK_BASE_H
#define ATN_TASK_BASE_H

namespace atn {

// Counters of all tasks (0x807C75D8); the names are descriptive.
struct TaskInfo {
    unsigned long long mCount;   // +0x00, number of living tasks (Task::Init, ~Task)
    unsigned long long mLastId;  // +0x08, last number given to TaskBase::mId (0x800D5618)
};

extern TaskInfo gTaskInfo;

// sizeof 0x18 (constructor 0x800D5618, destructor 0x800D5670).
// Base class of atn::Task. The vtable at 0x807796F0 has the destructor only; Query() and the
// others start with atn::Task (0x807796D0).
class TaskBase {
public:
    explicit TaskBase(int unused);  // not used; atn::Task gives 0 (0x800D1D54)
    virtual ~TaskBase();
    // 1 if the reference is not null and points to a living task (see mKey). The name is descriptive.
    static int IsLivingTask(const TaskBase* task);  // 0x800D56C4

protected:
    // +0x04 is alignment padding for the 64-bit members; nothing writes it.
    // A task reference is valid (TaskBase::IsLivingTask) when mKey matches the global key at
    // 0x807C75D0 and mId is not zero. The destructor clears both.
    unsigned long long mKey;  // +0x08, copy of the global key, "XTASKTAG"
    unsigned long long mId;   // +0x10, unique number from the counter at 0x807C75E0
};

} // namespace atn

#endif // ATN_TASK_BASE_H
