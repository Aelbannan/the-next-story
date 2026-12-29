#ifndef RVL_SDK_MEM_LIST_H
#define RVL_SDK_MEM_LIST_H
#include <types.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct MEMList {
    void* headObject; // at 0x0
    void* tailObject; // at 0x4
    u16 numObjects;   // at 0x8
    u16 offset;       // at 0xA
} MEMList;

typedef struct MEMLink {
    void* prevObject; // at 0x0
    void* nextObject; // at 0x4
} MEMLink;

void MEMInitList(MEMList* list, u16 offset);
void MEMAppendListObject(MEMList* list, void* object);
void MEMRemoveListObject(MEMList* list, void* object);
void* MEMGetNextListObject(MEMList* list, void* object);

#ifdef __cplusplus
}
#endif
#endif
