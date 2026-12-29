#include <revolution/VF/VFInternal.h>

typedef struct dCommon_DriveInfo {
    int prf_file_size;     // 0x00
    int last_device_error; // 0x04
    int fat_type;          // 0x08
    int reserved_sec_num;  // 0x0C
    int root_ent_num;      // 0x10
} dCommon_DriveInfo;

static dCommon_DriveInfo l_driveInfo[VF_DRIVE_MAX];

void dCommon_initDriveInfo(void) {
    int i;
    dCommon_DriveInfo* info = l_driveInfo;

    for (i = 0; i < VF_DRIVE_MAX; i++) {
        info->prf_file_size = 0;
        info->last_device_error = 0;
        info->fat_type = 0;
        info->reserved_sec_num = 0;
        info->root_ent_num = 0;
        info++;
    }
}
