#include <revolution/VF/VFInternal.h>

int VFipf2_init_prfile2(u32 config, void* param) {
    int error = VFiPFFATFS_initializeFATFS(config, param);

    if (error == 0) {
        VFiPFSYS_initializeSYS();
    }

    return VFiPFAPI_convertReturnValue(error);
}
