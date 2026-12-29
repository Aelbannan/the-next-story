// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "dwc/dwc_nastime.h"

#include "dwc/dwc_auth_interface.h"

DWCIngamesnCheckResult DWC_GetIngamesnCheckResult(void) {
    return DWCi_Auth_GetIngamesnCheckResult();
}
