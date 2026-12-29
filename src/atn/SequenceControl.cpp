#include "atn/SequenceControl.h"

#include "MemoryTag.h"

namespace atn {

SequenceControl* SequenceControl::m_pSequenceControl;

SequenceControl* SequenceControl::SetTask(Task* parent, SequenceHolder* holder) {
    if (m_pSequenceControl == 0) {
        return new (MEMORY_TAG_1, "", "", 0) SequenceControl(parent, holder);
    }
    return m_pSequenceControl;
}

SequenceControl::~SequenceControl() {
    m_pSequenceControl = 0;
}

bool SequenceControl::Query() {
    return true;
}

void SequenceControl::Execute() {
    if (mCurrent != 0) {
        return;
    }
    SequenceHolder::SequenceUnitBase* unit = mNext;
    if (unit == 0) {
        SequenceHolder::SequenceUnitBase* found = mHolder->Find(mNextId);
        if (found != 0) {
            mNextId = 0;
            unit = found;
        } else {
            unit = mHolder->FindSequenceIndex(0);
        }
    } else {
        mNext = 0;
    }
    mCurrent = unit->Create(this);
    mCurrentName = unit->GetName().c_str();
    SetDeleteCallBack(mCurrent);
}

void SequenceControl::Draw() {}

void SequenceControl::DeleteCallBack(Task* task) {
    if (mCurrent == task) {
        mCurrent = 0;
    }
}

int SequenceControl::GetSequenceId(const char* name) {
    SequenceHolder::SequenceUnitBase* unit = mHolder->Find(name);
    if (unit != 0) {
        return unit->GetId();
    }
    return 0;
}

}  // namespace atn
