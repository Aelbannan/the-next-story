#include <revolution/VF/VFInternal.h>

static int VFipf_sys_set; // one published version has it in pf_system.c, as a structure with the member flock_count

// 0x806A65E0
void VFiPF_InitLockFile(void) {
    VFipf_sys_set = 0;
}
