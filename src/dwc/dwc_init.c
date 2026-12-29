// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "dwc/dwc_init.h"

#include "dwc/dwc_auth_interface.h"
#include "dwc/dwc_cf.h"
#include "dwc/dwc_gamespy.h"
#include "dwc/dwc_nonport.h"
#include "dwc/dwc_report.h"
#include "dwc/dwci_memfunc.h"

#include <string.h>

static u32 dwci_gamecode;
static BOOL s_initialized;

// 0x806A7150: starts the library. The server is 0 for the one of the development.
int DWC_Init(DWC_AuthServer server, const char* gameName, u32 gameCode, DWCAllocEx alloc, DWCFreeEx free) {
    OSRegisterVersion("<< RVL_SDK - DWC \trelease build: Aug 27 2010 19:01:14 (0x4302_172) >>");
    DWCi_SetMemFunc(alloc, free);

    if (!DWCi_Auth_InitInterface(server)) {
        DWC_Printf(DWC_REPORTFLAG_WARNING, "Failed to initialize auth interface.\n");
        return -1;
    }

    dwci_gamecode = gameCode;
    gsiMemoryCallbacksSet(DWCi_GsMalloc, DWCi_GsFree, DWCi_GsRealloc, DWCi_GsMemalign);
    strcpy(gcd_gamename, gameName);
    if (server == 0) {
        strcpy(StatsServerHostname, "sdkdev.gamespy.com");
    } else {
        strcpy(StatsServerHostname, "gamestats.gs.nintendowifi.net");
    }

    s_initialized = TRUE;
    DWCi_Np_GetConsoleId();

    return 0;
}

// 0x806A7250: ends the library
void DWC_Shutdown(void) {
    gsiMemoryCallbacksSet(DWCi_GsMalloc, DWCi_GsFree, DWCi_GsRealloc, DWCi_GsMemalign);
    gethostbyname("clear");
    DWCi_CfReset();
    s_initialized = FALSE;
}

u32 DWCi_GetGamecode(void) {
    return dwci_gamecode;
}
