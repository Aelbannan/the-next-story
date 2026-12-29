#include <revolution/OS.h>
#include <revolution/VF/VFInternal.h>

static BOOL l_InitedMutex;
static BOOL l_vf_init;
static OSMutex l_Mutex;

static inline void _VFInitMutex(void) {
    if (!l_InitedMutex) {
        OSInitMutex(&l_Mutex);
        l_InitedMutex = TRUE;
    }
}

static inline void _VFLockMutex(void) {
    if (l_InitedMutex) {
        OSLockMutex(&l_Mutex);
    }
}

static inline void _VFUnlockMutex(void) {
    if (l_InitedMutex) {
        OSUnlockMutex(&l_Mutex);
    }
}

// 0x806A6600: starts the library. The heap is optional.
void VFInitEx(void* heapStart, u32 heapSize) {
    _VFInitMutex();
    _VFLockMutex();
    if (!l_vf_init) {
        VFSysInit(heapStart, heapSize);
        VFipdm_init_diskmanager(0, 0);
        VFipf2_init_prfile2(0, NULL);
        dHash_InitHashTable();
        VFSysSetTimeStampCallback(0);
        l_vf_init = TRUE;
    }
    _VFUnlockMutex();
}

// 0x806A66D0: ends the library
void VFFinalize(void) {
    _VFLockMutex();
    if (l_vf_init) {
        VFSysFinalize();
        l_vf_init = FALSE;
    }
    _VFUnlockMutex();
}

// 0x806A6740
BOOL VFIsAvailable(void) {
    return l_vf_init != FALSE;
}
