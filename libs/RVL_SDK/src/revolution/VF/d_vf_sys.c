#include <revolution/MEM.h>
#include <revolution/VF/VFInternal.h>

#define HEAP_SIZE_PER_DRIVE 0x4000

typedef struct VFSys_cache {
    MEMiHeapHead* heap_handle; // 0x00
    u32 cache_pages;           // 0x04
    void* pf_cache_page_p;     // 0x08
    void* pf_cache_buf_p;      // 0x0C
} VFSys_cache;

typedef struct VFSys_handle {
    char unk000[0x1C];
    VFSys_cache cache; // 0x01C
    char unk02C[0x114];
} VFSys_handle;

#define DEVICE_TABLE_ENTRY_SIZE 0xA0

static u32 l_timeStampCallback;
static VFSys_handle* l_sys_handle_table_p;
static BOOL l_vfsys_dev_table_init;
static MEMiHeapHead* l_vfsys_exp_heap_handle;
static int l_vfsys_last_err;
static u32 l_vfsys_vol_max;

static void* l_vfsys_dev_table[VF_DRIVE_MAX];

static inline void* VFiSysAlloc(u32 size) {
    if (l_vfsys_exp_heap_handle == NULL) {
        return NULL;
    }
    return MEMAllocFromExpHeapEx(l_vfsys_exp_heap_handle, size, 32);
}

static inline void VFiSysFree(void* block) {
    if (l_vfsys_exp_heap_handle != NULL) {
        MEMFreeToExpHeap(l_vfsys_exp_heap_handle, block);
    }
}

static inline VFSys_handle* AllocHandles(u32 num) {
    if (l_vfsys_exp_heap_handle == NULL) {
        return NULL;
    }
    return MEMAllocFromExpHeapEx(l_vfsys_exp_heap_handle, num * sizeof(VFSys_handle), 32);
}

static inline VFSys_handle* GetHandles(void) {
    if (l_vfsys_vol_max != 0 && l_sys_handle_table_p != NULL) {
        return l_sys_handle_table_p;
    }
    return NULL;
}

static inline void VFiSysClearCache(VFSys_cache* cache) {
    if (cache != NULL) {
        cache->heap_handle = NULL;
        cache->cache_pages = 0;
        cache->pf_cache_page_p = NULL;
        cache->pf_cache_buf_p = NULL;
    }
}

static inline void VFiSysFreeCache(VFSys_cache* cache) {
    if (cache != NULL) {
        if (cache->pf_cache_page_p != NULL && cache->heap_handle != NULL) {
            MEMFreeToExpHeap(cache->heap_handle, cache->pf_cache_page_p);
        }
        if (cache->pf_cache_buf_p != NULL && cache->heap_handle != NULL) {
            MEMFreeToExpHeap(cache->heap_handle, cache->pf_cache_buf_p);
        }
        VFiSysClearCache(cache);
    }
}

static inline void VFiSysClearHandle(VFSys_handle* handle) {
    VFipf_memset(handle, 0, sizeof(VFSys_handle));
    VFiSysClearCache(&handle->cache);
}

static inline void VFiSysDestroyCache(VFSys_handle* handle) {
    VFSys_cache* cache;
    MEMiHeapHead* heap;

    if (handle != NULL) {
        cache = &handle->cache;
        heap = cache->heap_handle;
        VFiSysFreeCache(cache);
        if (heap != l_vfsys_exp_heap_handle && heap != NULL) {
            MEMDestroyExpHeap(heap);
        }
    }
}

static inline void InitHandles(void) {
    VFSys_handle* handle;
    VFSys_handle* end;

    if (l_sys_handle_table_p == NULL) {
        l_sys_handle_table_p = AllocHandles(l_vfsys_vol_max);
    }
    handle = GetHandles();
    end = handle + l_vfsys_vol_max;
    for (; handle != end; handle++) {
        VFiSysClearHandle(handle);
    }
}

static inline void DestroyHandles(VFSys_handle* handle, u32 num) {
    VFSys_handle* end;

    if (handle != NULL) {
        end = handle + num;
        for (; handle != end; handle++) {
            VFiSysDestroyCache(handle);
        }
    }
}

static inline void VFiSysDestroyHandleTable(void) {
    if (l_sys_handle_table_p != NULL) {
        DestroyHandles(GetHandles(), l_vfsys_vol_max);
        VFiSysFree(l_sys_handle_table_p);
        l_sys_handle_table_p = NULL;
    }
}

static inline void VFiSysCreateDeviceTable(u32 num) {
    u32 i;

    if (!l_vfsys_dev_table_init) {
        for (i = 0; i < num; i++) {
            l_vfsys_dev_table[i] = VFiSysAlloc(DEVICE_TABLE_ENTRY_SIZE);
        }
        l_vfsys_dev_table_init = TRUE;
    }
}

static inline void VFiSysDestroyDeviceTable(u32 num) {
    u32 i;

    if (l_vfsys_dev_table_init) {
        for (i = 0; i < num; i++) {
            if (l_vfsys_dev_table[i] != NULL) {
                VFiSysFree(l_vfsys_dev_table[i]);
                l_vfsys_dev_table[i] = NULL;
            }
        }
        l_vfsys_dev_table_init = FALSE;
    }
}

void VFSysInit(void* heapStart, u32 heapSize) {
    u32 num = heapSize / HEAP_SIZE_PER_DRIVE;

    if (heapStart != NULL && heapSize != 0 && l_vfsys_exp_heap_handle == NULL) {
        l_vfsys_exp_heap_handle = MEMCreateExpHeapEx(heapStart, heapSize, 0);
    }

    l_vfsys_vol_max = num > VF_DRIVE_MAX ? VF_DRIVE_MAX : num;
    InitHandles();
    VFiSysCreateDeviceTable(l_vfsys_vol_max);
    dCommon_initDriveInfo();
    l_vfsys_last_err = 0;
    VF_nand_sleep_msec = 2;
    VF_nand_retry_max = 8;
    VFi_InitSDWrok();
}

// 0x806A68F0
void VFSysFinalize(void) {
    VFiSysDestroyHandleTable();
    VFiSysDestroyDeviceTable(l_vfsys_vol_max);
    if (l_vfsys_exp_heap_handle != NULL) {
        MEMDestroyExpHeap(l_vfsys_exp_heap_handle);
        l_vfsys_exp_heap_handle = NULL;
    }
    l_vfsys_vol_max = 0;
}

// 0x806A6A80: sets a value and returns the previous one
u32 VFSysSetTimeStampCallback(u32 value) {
    u32 old = l_timeStampCallback;

    l_timeStampCallback = value;
    return old;
}
