// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#ifndef DWC_NASTIME_H
#define DWC_NASTIME_H

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

// Result of the check of the player's name.
typedef enum DWCIngamesnCheckResult {
    DWC_INGAMESN_NOT_CHECKED = 0,
    DWC_INGAMESN_VALID = 1,
    DWC_INGAMESN_INVALID = 2
} DWCIngamesnCheckResult;

DWCIngamesnCheckResult DWC_GetIngamesnCheckResult(void); // the same as DWCi_Auth_GetIngamesnCheckResult

#ifdef __cplusplus
}
#endif

#endif
