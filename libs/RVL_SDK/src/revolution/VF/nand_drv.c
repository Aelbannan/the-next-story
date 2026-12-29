#include <revolution/VF/VFInternal.h>

// Settings of the NAND driver, set by VFSysInit. The driver itself is not linked, nothing else of this file is left.
s32 VF_nand_sleep_msec; // pause between two attempts
s32 VF_nand_retry_max;  // number of attempts
