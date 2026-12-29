#pragma once
#ifndef ATN_LINEARALLOCATOR_H
#define ATN_LINEARALLOCATOR_H
#include "atn/IAllocator.h"

namespace atn {

// Hands out one block after the other and gives them back all at once, sizeof 0x10. Only atn/PostFxManager.cpp uses it;
// its functions are weak functions of that file.
class LinearAllocator : public IAllocator {
public:
    LinearAllocator(unsigned char* base, unsigned long capacity) : mBase(base), mCapacity(capacity), mOffset(0) {}

    virtual ~LinearAllocator() {}  // 0x800A9154
    // 0x800A9738
    virtual unsigned char* Alloc(unsigned long size, unsigned long align, MemoryTag tag, const char* name) {
        unsigned long remainder = mOffset % align;
        if (remainder != 0) {
            remainder = align - remainder;
        }
        if (size > mCapacity - (mOffset + remainder)) {
            return 0;
        }
        mOffset += remainder;
        unsigned char* result = mBase + mOffset;
        mOffset += size;
        return result;
    }
    virtual void Free(unsigned char* block) {}                              // 0x800A9818
    virtual unsigned char* GetEnd() const { return mBase + mCapacity; }     // 0x800A9808
    virtual unsigned char* GetBegin() const { return mBase; }               // 0x800A9800
    virtual void GetInfo() {}                                               // 0x800A97FC

    // The next three are always inlined, their names are descriptive.
    void Clear() { mOffset = 0; }
    unsigned long GetCapacity() const { return mCapacity; }
    unsigned long GetFreeSize() const { return mCapacity - mOffset; }

private:
    unsigned char* mBase;      // +0x04
    unsigned long mCapacity;   // +0x08
    unsigned long mOffset;     // +0x0C
};

}  // namespace atn
#endif  // ATN_LINEARALLOCATOR_H
