#include <revolution/VF/VFInternal.h>

// Bits of the configuration
#define CONFIG_UNK_10000 0x10000
#define CONFIG_UNK_20000 0x20000
#define CONFIG_MASK (CONFIG_UNK_10000 | CONFIG_UNK_20000)

#define ERROR_BAD_CONFIG 10

typedef struct PF_VOLUME {
    u8 unk0000[0x1880]; // the game uses no member
} PF_VOLUME;

typedef struct PF_CUR_VOLUME {
    u32 stat;         // 0x00
    s32 context_id;   // 0x04
    PF_VOLUME* p_vol; // 0x08
} PF_CUR_VOLUME;

typedef struct PF_CONTEXT {
    u32 stat;       // 0x00
    s32 context_id; // 0x04
} PF_CONTEXT;

typedef struct PF_VOLUME_SET {
    PF_CUR_VOLUME current_vol[1];    // 0x00
    int num_attached_drives;         // 0x0C
    int num_mounted_volumes;         // 0x10
    u32 config;                      // 0x14
    void* param;                     // 0x18
    int last_error;                  // 0x1C
    int last_driver_error;           // 0x20
    PF_CHARCODE codeset;             // 0x24
    u32 setting;                     // 0x3C
    PF_CONTEXT context[1];           // 0x40
    PF_VOLUME volumes[VF_DRIVE_MAX]; // 0x48
    char unk27D48[8];                // 0x27D48, the next object in the game starts at 0x27D50
} PF_VOLUME_SET;

static PF_VOLUME_SET VFipf_vol_set;

// 0x806A5F00
int VFiPFVOL_InitModule(u32 config, void* param) {
    PF_VOLUME* volume;
    int i;

    if ((config & ~CONFIG_MASK) != 0) {
        VFipf_vol_set.last_error = ERROR_BAD_CONFIG;
        return ERROR_BAD_CONFIG;
    }
    if ((config & CONFIG_MASK) == CONFIG_MASK) {
        VFipf_vol_set.last_error = ERROR_BAD_CONFIG;
        return ERROR_BAD_CONFIG;
    }

    if ((config & CONFIG_UNK_10000) != 0) {
        VFipf_vol_set.config |= CONFIG_UNK_10000;
    } else {
        VFipf_vol_set.config &= ~CONFIG_UNK_10000;
    }

    VFipf_vol_set.current_vol[0].p_vol = VFipf_vol_set.volumes;
    VFipf_vol_set.current_vol[0].stat |= 1;
    VFipf_vol_set.num_attached_drives = 0;
    VFipf_vol_set.num_mounted_volumes = 0;
    if ((config & CONFIG_UNK_10000) != 0) {
        VFipf_vol_set.config |= CONFIG_UNK_10000;
    } else {
        VFipf_vol_set.config &= ~CONFIG_UNK_10000;
    }

    VFipf_vol_set.param = param;
    VFipf_vol_set.last_error = 0;
    VFipf_vol_set.last_driver_error = 0;
    VFipf_vol_set.setting = 1;
    VFipf_vol_set.codeset.oem2unicode = VFiPFCODE_CP932_OEM2Unicode;
    VFipf_vol_set.codeset.unicode2oem = VFiPFCODE_CP932_Unicode2OEM;
    VFipf_vol_set.codeset.oem_char_width = VFiPFCODE_CP932_OEMCharWidth;
    VFipf_vol_set.codeset.is_oem_mb_char = VFiPFCODE_CP932_isOEMMBchar;
    VFipf_vol_set.codeset.unicode_char_width = VFiPFCODE_CP932_UnicodeCharWidth;
    VFipf_vol_set.codeset.is_unicode_mb_char = VFiPFCODE_CP932_isUnicodeMBchar;

    volume = VFipf_vol_set.volumes;
    for (i = 0; i < VF_DRIVE_MAX; i++) {
        VFipf_memset(volume, 0, sizeof(PF_VOLUME));
        volume++;
    }
    VFiPF_InitLockFile();

    return 0;
}
