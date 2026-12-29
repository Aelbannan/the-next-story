#include <revolution/VF/VFInternal.h>

typedef struct PDM_PARTITION PDM_PARTITION;

// 4 bytes larger than in the published source, after disk_lock_handle
typedef struct PDM_DISK {
    char unk00[0x14];                  // 0x00
    struct PDM_DISK* disk_lock_handle; // 0x14
    char unk18[0x20];                  // 0x18
} PDM_DISK;

struct PDM_PARTITION {
    char unk00[0x10];                // 0x00
    PDM_PARTITION* part_lock_handle; // 0x10
    char unk14[0x18];                // 0x14
};

typedef struct PDM_DISK_SET {
    char unk000[0x1A4];                    // 0x000
    PDM_DISK disk[VF_DRIVE_MAX];           // 0x1A4
    PDM_PARTITION partition[VF_DRIVE_MAX]; // 0x754
} PDM_DISK_SET;

static PDM_DISK_SET VFipdm_disk_set;

// 0x806A5DC0
int VFipdm_init_diskmanager(int param1, int param2) {
    int i;

    VFipf_memset(&VFipdm_disk_set, 0, sizeof(VFipdm_disk_set));
    for (i = 0; i < VF_DRIVE_MAX; i++) {
        VFipdm_disk_set.disk[i].disk_lock_handle = NULL;
    }
    for (i = 0; i < VF_DRIVE_MAX; i++) {
        VFipdm_disk_set.partition[i].part_lock_handle = NULL;
    }

    return 0;
}
