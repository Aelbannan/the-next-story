/******************************************************************************
 *
 *  Configuration of the HID host. The names of the tables follow the
 *  published version of the stack (bta/hh/bta_hh_cfg.c).
 *
 ******************************************************************************/

#include <revolution/BTE/bta/include/bta_hh_api.h>

#define BTA_HH_NUM_SUPPORTED_TOD 4
#define BTA_HH_SDP_DB_SIZE 1024

/* type of device and application id */
tBTA_HH_SPT_TOD p_devt_list[BTA_HH_NUM_SUPPORTED_TOD] = {
    {BTA_HH_DEVT_MIC, 1},
    {BTA_HH_DEVT_KBD, 2},
    {BTA_HH_DEVT_JOS, 3},
    {BTA_HH_DEVT_COM | BTA_HH_DEVT_JOS, 2},
};

const tBTA_HH_CFG bta_hh_cfg = {
    BTA_HH_NUM_SUPPORTED_TOD, p_devt_list, BTA_HH_SDP_DB_SIZE,
};

tBTA_HH_CFG *p_bta_hh_cfg = (tBTA_HH_CFG *)&bta_hh_cfg;
