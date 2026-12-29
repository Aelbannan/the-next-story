#pragma once
#ifndef ATN_MEMORYMANAGER_H
#define ATN_MEMORYMANAGER_H

#include "MemoryTag.h"
#include "atn/DLAllocator.h"
#include "atn/SmallAllocator.h"

#include <revolution/MEM.h>
#include <revolution/OS.h>

namespace atn {

// Heap owner behind operator new and delete, sizeof 0x1CC.
// Member names without a source in their comment are descriptive.
class MemoryManager {
public:
    MemoryManager();                   // 0x80082970
    ~MemoryManager();                  // 0x80082BE0
    static MemoryManager* Instance();  // 0x800827E0
    void Init();                       // 0x80082CAC: divides the memory; the name is descriptive

    // The return type of the allocators is not known, void* is likely.
    unsigned char* Alloc(unsigned long size, unsigned long align, MemoryTag tag);  // 0x800832AC, name descriptive
    // 0x800838AC, name descriptive: with the alignment +0x04
    unsigned char* Alloc(unsigned long size, MemoryTag tag, const char* file, const char* func, int line);
    // Allocates from MEM1 and then from the spare heap (+0x168), or from MEM2 if there is none. The name is
    // descriptive.
    unsigned char* Alloc(unsigned long size, unsigned long align, MemoryTag tag, const char* file,
                         const char* func, int line);  // 0x800838B8
    // 0x800839EC. The file, function and line are empty in the game. allowFail: returns 0 if there is no memory; the
    // game does that in any case.
    unsigned char* AllocFromMem2(unsigned long size, unsigned long align, MemoryTag tag, const char* file,
                                 const char* func, int line, int allowFail);
    void Free(void* memory);           // 0x80083AD4

    // Inlined in 0x8036BC40, the names are descriptive.
    unsigned int GetMem1Size() { return mMem1.GetEnd() - mMem1.GetBegin() + 4; }
    unsigned int GetMem2Size() { return mMem2.GetEnd() - mMem2.GetBegin() + 4; }
    unsigned int GetDebugSize() { return mOverflow.GetEnd() - mOverflow.GetBegin() + 4; }

    // Sets the two values that MemoryManager::Alloc uses, which is behind the operators new; called around the
    // allocation of many small arrays. 0x803C5FC4, name descriptive.
    void SetAllocMode(int mem2First, int align) {
        mMem2First = mem2First;
        mDefaultAlign = align;
    }
    // Sets them back, 0x803C5FD0, name descriptive.
    void ResetAllocMode() {
        mMem2First = 0;
        mDefaultAlign = 0x20;
    }

    void SetUseMutex(int use) { mUseMutex = use; }  // inlined in CreateDwcHeap, the name is descriptive
    OSMutex* GetMutex() { return mUseMutex != 0 ? &mMutex : 0; }  // inlined in Alloc, the name is descriptive

    int mMem2First;  // +0x00: 0 normal heaps first, 1 MEM2 first
    int mDefaultAlign;  // +0x04, 0x20 if nothing else is set
    MEMAllocator mMem1Allocator;     // +0x008: for the SDK, allocates from MEM1. The names are descriptive.
    MEMAllocator mMem1Allocator2;    // +0x018, the same again
    MEMAllocator mMem2Allocator;     // +0x028: allocates from MEM2
    SmallAllocator<8> mSma1;         // +0x038, "SMA1", in MEM1
    SmallAllocator<6> mSma2;         // +0x0C8, "SMA2", in MEM2
    DLAllocator mMem1;               // +0x138, "MEM1"
    DLAllocator mMem2;               // +0x150, "MEM2"
    // +0x168, "Overflow", the spare heap, only on a console for development ("MEMDBG" in 0x8036BC40)
    DLAllocator mOverflow;
    DLAllocator mMindows;            // +0x180, "Mindows", the same
    DLAllocator mMatrixBuffers;      // +0x198, "MatrixBuffers"
    int mUseMutex;                   // +0x1B0
    OSMutex mMutex;                  // +0x1B4
};

// Sets the two values for the time it exists. Used in RenderManager::Create; the name is descriptive.
class MemoryScope {
public:
    MemoryScope(int mem2First, int align);  // 0x80083F50
    ~MemoryScope();                 // 0x80084110
};

}  // namespace atn

#endif  // ATN_MEMORYMANAGER_H
