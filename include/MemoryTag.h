#ifndef MEMORYTAG_H
#define MEMORYTAG_H

// Heap category passed to the tagged operator new. The type name comes from
// __nw__FUl9MemoryTagPCcPCci in LastWorld_tools.rso; the enumerator names are unknown.
enum MemoryTag {
    MEMORY_TAG_0 = 0,
    MEMORY_TAG_1 = 1,
    MEMORY_TAG_3 = 3,
    MEMORY_TAG_2 = 2,
    MEMORY_TAG_4 = 4,
    MEMORY_TAG_5 = 5,
    MEMORY_TAG_6 = 6,
    MEMORY_TAG_7 = 7,
    MEMORY_TAG_8 = 8,
    MEMORY_TAG_9 = 9,
    MEMORY_TAG_10 = 10,
    MEMORY_TAG_11 = 11,
    MEMORY_TAG_12 = 12,
    MEMORY_TAG_13 = 13,
    MEMORY_TAG_14 = 14
};

void* operator new(unsigned long size, MemoryTag tag, const char* file, const char* func, int line);
void* operator new[](unsigned long size, MemoryTag tag, const char* file, const char* func, int line);  // 0x800846FC
// 0x800848B4: with an alignment, for example 0x20 at 0x800B3B20.
void* operator new[](unsigned long size, unsigned long align, MemoryTag tag, const char* file, const char* func,
                     int line);

#endif  // MEMORYTAG_H
