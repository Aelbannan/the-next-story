/******************************************************************************
 *
 *  Configuration of the system manager. The names follow the published version
 *  of the stack (bta/sys/bta_sys_cfg.c).
 *
 ******************************************************************************/

#include <revolution/BTE/gki/common/gki.h>
#include <revolution/BTE/bta/sys/bta_sys.h>

const tBTA_SYS_CFG bta_sys_cfg = {
    TASK_MBOX_2_EVT_MASK, TASK_MBOX_2, TIMER_1, BT_TRACE_LEVEL_NONE,
};

tBTA_SYS_CFG *p_bta_sys_cfg = (tBTA_SYS_CFG *)&bta_sys_cfg;
