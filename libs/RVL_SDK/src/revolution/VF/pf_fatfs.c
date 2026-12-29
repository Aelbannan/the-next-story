#include <revolution/VF/VFInternal.h>

// 0x806A5EF0
int VFiPFFATFS_initializeFATFS(u32 config, void* param) {
    return VFiPFVOL_InitModule(config, param);
}
