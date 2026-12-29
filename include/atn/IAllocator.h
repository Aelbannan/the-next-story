#pragma once
#ifndef ATN_IALLOCATOR_H
#define ATN_IALLOCATOR_H

#include "MemoryTag.h"

// Not in namespace atn: the type name at 0x807320E8 is "IAllocator". The names of the methods are descriptive.
class IAllocator {
public:
    virtual ~IAllocator() {}
    // MemoryManager passes four arguments (0x80081E54); the allocators use only the first two.
    virtual unsigned char* Alloc(unsigned long size, unsigned long align, MemoryTag tag, const char* name) = 0;
    virtual void Free(unsigned char* block) = 0;
    virtual unsigned char* GetEnd() const = 0;
    virtual unsigned char* GetBegin() const = 0;
    virtual void GetInfo() = 0;
};

#endif  // ATN_IALLOCATOR_H
