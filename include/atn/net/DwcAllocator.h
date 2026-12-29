#pragma once
#ifndef ATN_NET_DWCALLOCATOR_H
#define ATN_NET_DWCALLOCATOR_H

#include <types.h>

// Memory for the Wi-Fi libraries.
void CreateDwcHeap();  // 0x8050D3EC, name descriptive: creates the heap
void DeleteDwcHeap();  // 0x8050D488, name descriptive: and deletes it
// The two functions for DWC_Init.
void* AllocDwc(int name, u32 size, int align);  // 0x8050D504, name descriptive
void FreeDwc(int name, void* block, u32 size);  // 0x8050D5BC, name descriptive
// The two functions for SOInit.
void* AllocSocket(u32 name, s32 size);  // 0x8050D680, name descriptive
void FreeSocket(u32 name, void* block, s32 size);  // 0x8050D72C, name descriptive; the same code as FreeDwc

#endif  // ATN_NET_DWCALLOCATOR_H
