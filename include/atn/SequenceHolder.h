#pragma once
#ifndef ATN_SEQUENCEHOLDER_H
#define ATN_SEQUENCEHOLDER_H

#include <boost/function.hpp>

#include "MemoryTag.h"
#include "atn/static_string.h"
#include "std/vector.h"

namespace atn {

class Task;

// The sequences (title, game, load menu, ...) that a SequenceControl can start, sizeof 0x10 (0x805728C0).
// The class names are in the RTTI; the member names are descriptive.
class SequenceHolder {
public:
    // One sequence, sizeof 0x48. Vtable 0x80779330.
    class SequenceUnitBase {
    public:
        explicit SequenceUnitBase(const char* name) : mId(-1), mName(name) {}
        virtual ~SequenceUnitBase() {}                        // 0x800C3950
        virtual Task* Create(Task* parent) { return 0; }      // 0x800C37D8

        unsigned int GetId() const { return mId; }                     // 0x800C3D6C
        void SetId(unsigned int id) { mId = id; }
        const static_string<64, char>& GetName() const { return mName; }
        bool operator==(const char* name) const { return GetName() == name; }  // inlined in SequenceHolder::Find

    private:
        unsigned int mId;               // +0x04: number in the holder, -1 before it is added
        static_string<64, char> mName;  // +0x08
    };

    // A sequence whose creator takes only the parent, sizeof 0x5C. Vtable 0x80779308.
    class SequenceUnit : public SequenceUnitBase {
    public:
        template <typename F>
        SequenceUnit(const char* name, F creator) : SequenceUnitBase(name), mCreator(creator) {}
        virtual Task* Create(Task* parent);  // 0x800C3FF0

    private:
        boost::function<Task*(Task*)> mCreator;  // +0x48
    };

    // A sequence whose creator takes one more argument. T is const int, const GameTask::Option or
    // const GameLoadTask::Option.
    template <typename T>
    class SequenceUnitParam1 : public SequenceUnitBase {
    public:
        template <typename F>
        SequenceUnitParam1(const char* name, F creator, T param)
            : SequenceUnitBase(name), mCreator(creator), mParam(param) {}
        virtual Task* Create(Task* parent) { return mCreator(parent, mParam); }

    private:
        boost::function<Task*(Task*, T)> mCreator;  // +0x48
        T mParam;                                   // +0x5C
    };

    SequenceHolder();  // 0x800C3834
    void Reset(int num);  // not in the game; the name is descriptive

    // Add a copy of the sequence and return its number.
    int Add(const SequenceUnit& unit) { return AddUnit(unit); }
    template <typename T>
    int Add(const SequenceUnitParam1<T>& unit);

    SequenceUnitBase* Find(const char* name);  // 0x800C3D74
    SequenceUnitBase* Find(int id);            // 0x800C3E84
    // 0x800C3FB0, name in LastWorld_tools.rso, assigned by its use: the sequence with this number, not with this id
    SequenceUnitBase* FindSequenceIndex(int index);

private:
    // Inlined in both functions Find(), the name is descriptive.
    template <typename P>
    SequenceUnitBase* FindIf(P predicate);
    int AddUnit(const SequenceUnit& unit);  // 0x800C3990
    // Inlined in 0x80573450, 0x80573B18 and 0x80574178; the name is descriptive.
    int AddUnit(SequenceUnitBase* unit) {
        unit->SetId(++mLastId);
        mUnits.push_back(unit);
        return unit->GetId();
    }

    int mLastId;                            // +0x00
    std::vector<SequenceUnitBase*> mUnits;  // +0x04
};

template <typename T>
int SequenceHolder::Add(const SequenceUnitParam1<T>& unit) {
    SequenceUnitBase* copy = new (MEMORY_TAG_1, "", "", 0) SequenceUnitParam1<T>(unit);
    return AddUnit(copy);
}

}  // namespace atn

#endif  // ATN_SEQUENCEHOLDER_H
