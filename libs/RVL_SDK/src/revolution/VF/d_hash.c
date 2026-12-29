#include <revolution/VF/VFInternal.h>

#define HASH_TABLE_SIZE 31

typedef struct dHash_Cell {
    u16 Name[8]; // 0x00
    u8 arg;      // 0x10
} dHash_Cell;

static dHash_Cell hashTable[HASH_TABLE_SIZE];

void dHash_InitHashTable(void) {
    int i;
    dHash_Cell* entry = hashTable;

    for (i = 0; i < HASH_TABLE_SIZE; i++) {
        entry->Name[0] = 0;
        entry->arg = 0;
        entry++;
    }
}
