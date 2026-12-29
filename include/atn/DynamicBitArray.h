#pragma once
#ifndef ATN_DYNAMICBITARRAY_H
#define ATN_DYNAMICBITARRAY_H

#include "std/vector.h"

namespace atn {

// Bits in a std::vector: its destructor is a level of its own in EffectManager::~EffectManager. The name is in
// LastWorld_tools.rso, whose debug symbols have DynamicBitArray<unsigned long> behind the members of
// eff::EffTraceInfoAllocator, followed by the vector; the names of the members are descriptive.
template <typename T>
class DynamicBitArray {
public:
    void Resize(unsigned int num) { mBits.resize(num); }
    bool Test(size_t i) const { return (mBits[GetIndex(i)] & GetMask(i)) != 0; }
    void Set(size_t i) { mBits[GetIndex(i)] |= GetMask(i); }
    void Reset(size_t i) { mBits[GetIndex(i)] &= ~GetMask(i); }

private:
    static size_t GetIndex(size_t i) { return i / 32; }
    static T GetMask(size_t i) { return 1 << i % 32; }

    std::vector<T> mBits;
};

}  // namespace atn

#endif  // ATN_DYNAMICBITARRAY_H
