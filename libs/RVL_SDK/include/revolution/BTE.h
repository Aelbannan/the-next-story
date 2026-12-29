#ifndef RVL_SDK_PUBLIC_BTE_H
#define RVL_SDK_PUBLIC_BTE_H
#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

/******************************************************************************
 *
 * BTE
 *
 ******************************************************************************/
#include <revolution/bte/include/bt_target.h>
#include <revolution/bte/include/bt_trace.h>
#include <revolution/bte/include/bte.h>
#include <revolution/bte/include/bte_appl.h>
#include <revolution/bte/include/bte_common.h>
#include <revolution/bte/include/gki_target.h>

/******************************************************************************
 *
 * BTA
 *
 ******************************************************************************/
#include <revolution/bte/bta/include/bta_api.h>
#include <revolution/bte/bta/include/bta_hh_api.h>

/******************************************************************************
 *
 * API
 *
 ******************************************************************************/
#include <revolution/bte/stack/include/l2c_api.h>

/******************************************************************************
 *
 * RVL
 *
 ******************************************************************************/
#include <revolution/bte/rvl/uusb_ppc.h>

// Yeah...
#undef TRUE

#ifdef __cplusplus
}
#endif
#endif
