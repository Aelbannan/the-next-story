/******************************************************************************
 *
 *  Configuration of the device manager. The names of the tables follow the
 *  published version of the stack (bta/dm/bta_dm_cfg.c).
 *
 ******************************************************************************/

/* the build settings of the Wii in bt_target.h (class of the device) */
#define REVOLUTION 1

#include <revolution/BTE/gki/common/gki.h>
#include <revolution/BTE/bta/sys/bta_sys.h>
#include <revolution/BTE/bta/include/bta_api.h>
#include <revolution/BTE/stack/include/btm_api.h>
#include <revolution/bte/bta/dm/bta_dm_int.h>


#define BTA_DM_LINK_POLICY_SETTINGS (BTA_DM_LP_SWITCH | BTA_DM_LP_HOLD | BTA_DM_LP_SNIFF | BTA_DM_LP_PARK)
#define BTA_DM_PAGE_TIMEOUT 8192
#define BTA_DM_LINK_TIMEOUT 5000

const tBTA_DM_CFG bta_dm_cfg = {
    BTA_DM_COD, BTA_DM_LINK_POLICY_SETTINGS, BTA_DM_PAGE_TIMEOUT, BTA_DM_LINK_TIMEOUT, FALSE,
};

#define BTA_DM_NUM_RM_ENTRY 2

/* app_id of the first entry is the number of entries */
const tBTA_DM_RM bta_dm_rm_cfg[] = {
    {BTA_ID_SYS, BTA_DM_NUM_RM_ENTRY, 1},
    {BTA_ID_PAN, 1, BTA_MASTER_ROLE_ONLY},
    {BTA_ID_PAN, 2, BTA_MASTER_ROLE_ONLY},
    {BTA_ID_AV, BTA_ALL_APP_ID, BTA_MASTER_ROLE_PREF},
};

tBTA_DM_RM *p_bta_dm_rm_cfg = (tBTA_DM_RM *)&bta_dm_rm_cfg;

/* masks of bta_dm_compress_cback */
#define BTA_DM_COMPRESS_REQUEST 1
#define BTA_DM_COMPRESS_BLOCK 2

#define BTA_DM_NUM_COMPRESS_ENTRY 5

const tBTA_DM_COMPRESS bta_dm_compress_cfg[] = {
    {BTA_ID_SYS, BTA_DM_NUM_COMPRESS_ENTRY, 0},
    {BTA_ID_FTC, BTA_ALL_APP_ID, BTA_DM_COMPRESS_REQUEST},
    {BTA_ID_FTS, BTA_ALL_APP_ID, BTA_DM_COMPRESS_REQUEST},
    {BTA_ID_OPC, BTA_ALL_APP_ID, BTA_DM_COMPRESS_REQUEST},
    {BTA_ID_OPS, BTA_ALL_APP_ID, BTA_DM_COMPRESS_REQUEST},
    {BTA_ID_AV, BTA_ALL_APP_ID, BTA_DM_COMPRESS_BLOCK},
};

tBTA_DM_COMPRESS *p_bta_dm_compress_cfg = (tBTA_DM_COMPRESS *)&bta_dm_compress_cfg;

/* no service has a power mode of its own */
const tBTA_DM_PM_CFG bta_dm_pm_cfg[] = {
    {BTA_ID_SYS, 0, 0},
};

tBTA_DM_PM_CFG *p_bta_dm_pm_cfg = (tBTA_DM_PM_CFG *)&bta_dm_pm_cfg;

const tBTA_DM_PM_SPEC bta_dm_pm_spec[] = {
    {
        BTA_DM_PM_PARK_RVL | BTA_DM_PM_SNIFF_RVL,
        {
            {{BTA_DM_PM_SNIFF_RVL, 5000}, {BTA_DM_PM_NO_ACTION, 0}},   /* conn open */
            {{BTA_DM_PM_NO_PREF_RVL, 0}, {BTA_DM_PM_NO_ACTION, 0}},    /* conn close */
            {{BTA_DM_PM_NO_ACTION, 0}, {BTA_DM_PM_NO_ACTION, 0}},      /* app open */
            {{BTA_DM_PM_NO_ACTION, 0}, {BTA_DM_PM_NO_ACTION, 0}},      /* app close */
            {{BTA_DM_PM_NO_ACTION, 0}, {BTA_DM_PM_NO_ACTION, 0}},      /* sco open */
            {{BTA_DM_PM_SNIFF_RVL, 5000}, {BTA_DM_PM_NO_ACTION, 0}},   /* sco close */
            {{BTA_DM_PM_NO_ACTION, 0}, {BTA_DM_PM_NO_ACTION, 0}},      /* idle */
            {{BTA_DM_PM_NO_ACTION, 0}, {BTA_DM_PM_NO_ACTION, 0}},      /* busy */
            {{BTA_DM_PM_RETRY_RVL, 5000}, {BTA_DM_PM_NO_ACTION, 0}},   /* mode change */
        },
    },
};

tBTA_DM_PM_SPEC *p_bta_dm_pm_spec = (tBTA_DM_PM_SPEC *)&bta_dm_pm_spec;

const tBTM_PM_PWR_MD bta_dm_pm_md[] = {
    {400, 200, 4, 4, BTM_PM_MD_SNIFF},
    {800, 400, 0, 0, BTM_PM_MD_PARK},
};

tBTM_PM_PWR_MD *p_bta_dm_pm_md = (tBTM_PM_PWR_MD *)&bta_dm_pm_md;
