#include "atn/DLAllocator.h"

namespace atn {

DLAllocator::DLAllocator() : mBegin(0), mSize(0), mField0C(0), mUsedSize(0), mHeap(0) {}

DLAllocator::~DLAllocator() {
    if (mHeap != 0) {
        destroy_mspace(mHeap);
    }
}

void DLAllocator::Init(unsigned char* begin, unsigned int size, const char* name) {
    mBegin = begin;
    mSize = size;
    mHeap = create_mspace_with_base(begin, size, 1);
}

unsigned char* DLAllocator::Alloc(unsigned long size, unsigned long align, MemoryTag tag, const char* name) {
    if (mBegin != 0) {
        return (unsigned char*)mspace_memalign(mHeap, align, size);
    }
    return 0;
}

void DLAllocator::Free(unsigned char* block) {
    if (mHeap != 0) {
        mspace_free(mHeap, block);
    }
}

unsigned char* DLAllocator::GetEnd() const {
    return mBegin + mSize;
}

unsigned char* DLAllocator::GetBegin() const {
    return mBegin;
}

unsigned int DLAllocator::GetUsedSize() {
    if (mBegin != 0) {
        // BUG: always 0, nothing counts mUsedSize.
        return mUsedSize;
    }
    return 0;
}

unsigned int DLAllocator::GetSize() {
    return mSize;
}

size_t DLAllocator::GetLargestFree() const {
    return mHeap != 0 ? mspace_largest_free(mHeap) : 0;
}

void DLAllocator::GetInfo() {
    if (mHeap != 0) {
        struct dl_mallinfo info = mspace_mallinfo(mHeap);
    }
}

}  // namespace atn
