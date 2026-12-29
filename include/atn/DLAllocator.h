#ifndef ATN_DLALLOCATOR_H
#define ATN_DLALLOCATOR_H

#include "atn/IAllocator.h"
#include "dlmalloc.h"

namespace atn {

// Heap of dlmalloc (mspace) in a block of memory, sizeof 0x18.
class DLAllocator : public IAllocator {
public:
    DLAllocator();  // 0x80084E50
    virtual ~DLAllocator();
    virtual unsigned char* Alloc(unsigned long size, unsigned long align, MemoryTag tag, const char* name);
    virtual void Free(unsigned char* block);
    virtual unsigned char* GetEnd() const;
    virtual unsigned char* GetBegin() const;
    virtual void GetInfo();

    void Init(unsigned char* begin, unsigned int size, const char* name);
    unsigned int GetUsedSize();  // meant as the used bytes, but always 0
    unsigned int GetSize();
    size_t GetLargestFree() const;  // of the port, for src/tns/test_rpc: in bytes

    // Is the block in this heap. Inlined in FreeDwc and FreeSocket, the name is descriptive.
    bool Contains(const unsigned char* block) const { return block >= GetBegin() && block <= GetEnd(); }

private:
    unsigned char* mBegin;
    unsigned int mSize;
    int mField0C;  // only set by the constructor
    int mUsedSize;  // like mField0C
    mspace mHeap;
};

}  // namespace atn

#endif  // ATN_DLALLOCATOR_H
