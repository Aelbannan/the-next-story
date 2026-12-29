#ifndef ATN_SEQUENCECONTROL_H
#define ATN_SEQUENCECONTROL_H

#include "atn/SequenceHolder.h"
#include "atn/Task.h"

namespace atn {

// Runs one sequence of a SequenceHolder at a time, sizeof 0x60 (0x800C3610). Vtable 0x807792C0. The names of the
// methods that are not in the RTTI or in atn::Task are descriptive.
class SequenceControl : public Task {
public:
    static SequenceControl* SetTask(Task* parent, SequenceHolder* holder);  // 0x800C3610

    SequenceControl(Task* parent, SequenceHolder* holder)
        : Task(parent), mCurrent(0), mHolder(holder), mNextId(0), mNext(0) {
        m_pSequenceControl = this;
    }
    virtual ~SequenceControl();                 // 0x800C36B8
    virtual bool Query();                       // 0x800C3718
    virtual void Execute();                     // 0x800C3720
    virtual void Draw();                        // 0x800C37E0
    virtual void DeleteCallBack(Task* task);    // 0x800C37E4

    int GetSequenceId(const char* name);        // 0x800C37FC, 0 if there is no such sequence
    void SetNextId(int id) { mNextId = id; }
    // For the tests of the port (src/tns/test_rpc)
    Task* GetCurrentTask() const { return mCurrent; }
    const char* GetCurrentName() const { return mCurrent != 0 ? mCurrentName : ""; }

    static SequenceControl* m_pSequenceControl;  // 0x8087EFC0

private:
    Task* mCurrent;                           // +0x48: task of the running sequence
    SequenceHolder* mHolder;                  // +0x4C
    // +0x50: started when the current task has ended, the first one of the holder if there is none
    int mNextId;
    SequenceHolder::SequenceUnitBase* mNext;  // +0x54: the same, before mNextId; nothing sets it
    const char* mCurrentName;                 // +0x58
};

}  // namespace atn

#endif  // ATN_SEQUENCECONTROL_H
