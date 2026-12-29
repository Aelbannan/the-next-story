// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
// Start and end of the DWC library.
#ifndef DWC_INIT_H
#define DWC_INIT_H

#include "dwc/dwc_memfunc.h"
#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    DWC_SVR_DEV,
    DWC_SVR_RELEASE,
    DWC_SVR_PROHIBITED
} DWC_AuthServer;

int DWC_Init(DWC_AuthServer server, const char* gameName, u32 gameCode, DWCAllocEx alloc, DWCFreeEx free);
void DWC_Shutdown(void);

// Game code that was passed to the initialisation.
u32 DWCi_GetGamecode(void);

#ifdef __cplusplus
}
#endif

#endif
