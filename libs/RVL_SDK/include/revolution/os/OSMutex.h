#ifndef RVL_SDK_OS_MUTEX_H
#define RVL_SDK_OS_MUTEX_H
#include <types.h>

#include <revolution/OS/OSThread.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct OSMutexLink {
    struct OSMutex* next; // at 0x0
    struct OSMutex* prev; // at 0x4
} OSMutexLink;

typedef struct OSMutex {
    OSThreadQueue queue;  // at 0x0
    OSThread* thread;     // at 0x8
    s32 count;            // at 0xC
    OSMutexLink link;     // at 0x10
} OSMutex;

typedef struct OSCond {
    OSThreadQueue queue; // at 0x0
} OSCond;

void OSInitMutex(OSMutex* mutex);
void OSLockMutex(OSMutex* mutex);
void OSUnlockMutex(OSMutex* mutex);
void __OSUnlockAllMutex(OSThread* thread);
BOOL OSTryLockMutex(OSMutex* mutex);
void OSInitCond(OSCond* cond);
void OSSignalCond(OSCond* cond);

#ifdef __cplusplus
}
#endif
#endif
