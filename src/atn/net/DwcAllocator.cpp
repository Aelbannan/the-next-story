// Memory for the Wi-Fi libraries. The file has the name that the game gives to the heap ("DwcAllocator").
#include "atn/net/DwcAllocator.h"

#include "MP/ManagerMP.h"
#include "MemoryTag.h"
#include "atn/DLAllocator.h"
#include "atn/MemoryManager.h"

static const unsigned int HEAP_SIZE = 0x100000;

static atn::DLAllocator* sAllocator;  // 0x8087F878, name descriptive: allocator of the DWC library

void CreateDwcHeap() {
    atn::MemoryManager::Instance()->SetUseMutex(1);
    sAllocator = new (MEMORY_TAG_5, "", "", 0) atn::DLAllocator;
    sAllocator->Init(
        atn::MemoryManager::Instance()->AllocFromMem2(HEAP_SIZE, 32, MEMORY_TAG_5, "", "", 0, 0),
        HEAP_SIZE, "DwcAllocator");
}

void DeleteDwcHeap() {
    atn::MemoryManager::Instance()->SetUseMutex(0);
    unsigned char* heap = sAllocator->GetBegin();
    atn::MemoryManager::Instance()->Free(heap);
    delete sAllocator;
    sAllocator = 0;
}

// The next two are for DWC.
void* AllocDwc(int name, u32 size, int align) {
    gNetManager->Lock();
    unsigned char* block = sAllocator->Alloc(size, align, MEMORY_TAG_5, "DWCAlloc");
    gNetManager->Unlock();
    if (block == 0) {
        block = atn::MemoryManager::Instance()->AllocFromMem2(size, align, MEMORY_TAG_5, "", "", 0, 0);
    }
    return block;
}

void FreeDwc(int name, void* buffer, u32 size) {
    unsigned char* block = static_cast<unsigned char*>(buffer);
    if (block != 0) {
        if (sAllocator->Contains(block)) {
            gNetManager->Lock();
            sAllocator->Free(block);
            gNetManager->Unlock();
        } else {
            atn::MemoryManager::Instance()->Free(block);
        }
    }
}

// The next two are for the sockets.
void* AllocSocket(u32 name, s32 size) {
    gNetManager->Lock();
    unsigned char* block = sAllocator->Alloc(size, 32, MEMORY_TAG_5, "DWCAlloc");
    gNetManager->Unlock();
    if (block == 0) {
        block = atn::MemoryManager::Instance()->AllocFromMem2(size, 32, MEMORY_TAG_5, "", "", 0, 0);
    }
    return block;
}

void FreeSocket(u32 name, void* buffer, s32 size) {
    unsigned char* block = static_cast<unsigned char*>(buffer);
    if (block != 0) {
        if (sAllocator->Contains(block)) {
            gNetManager->Lock();
            sAllocator->Free(block);
            gNetManager->Unlock();
        } else {
            atn::MemoryManager::Instance()->Free(block);
        }
    }
}
