#include "atn/SequenceHolder.h"

#include <algorithm>
#include <boost/lambda/bind.hpp>
#include <boost/lambda/lambda.hpp>

#include "MemoryTag.h"

namespace atn {

SequenceHolder::SequenceHolder() : mLastId(0) {
    mUnits.reserve(0x80);
}

// Removed by the linker. Reconstructed from the string "vector length error" at 0x8073385C, which stands before the
// empty string of AddUnit, and from the weak destructor of SequenceUnitBase between the constructor and AddUnit
// (0x800C3950); the name and body are not proven.
void SequenceHolder::Reset(int num) {
    for (std::vector<SequenceUnitBase*>::iterator it = mUnits.begin(); it != mUnits.end(); ++it) {
        delete *it;
    }
    mUnits.clear();
    mUnits.reserve(num);
}

int SequenceHolder::AddUnit(const SequenceUnit& unit) {
    SequenceUnitBase* copy = new (MEMORY_TAG_1, "", "", 0) SequenceUnit(unit);
    copy->SetId(++mLastId);
    mUnits.push_back(copy);
    return copy->GetId();
}

template <typename P>
inline SequenceHolder::SequenceUnitBase* SequenceHolder::FindIf(P predicate) {
    std::vector<SequenceUnitBase*>::iterator it = std::find_if(mUnits.begin(), mUnits.end(), predicate);
    if (it != mUnits.end()) {
        return *it;
    }
    return 0;
}

SequenceHolder::SequenceUnitBase* SequenceHolder::Find(const char* name) {
    return FindIf(*boost::lambda::_1 == name);
}

SequenceHolder::SequenceUnitBase* SequenceHolder::Find(int id) {
    return FindIf(boost::lambda::bind(&SequenceUnitBase::GetId, boost::lambda::_1) == id);
}

SequenceHolder::SequenceUnitBase* SequenceHolder::FindSequenceIndex(int index) {
    int i = 0;
    for (std::vector<SequenceUnitBase*>::iterator it = mUnits.begin(); it != mUnits.end(); ++it, ++i) {
        if (i == index) {
            return *it;
        }
    }
    return 0;
}

Task* SequenceHolder::SequenceUnit::Create(Task* parent) {
    return mCreator(parent);
}

}  // namespace atn
