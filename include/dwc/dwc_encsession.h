// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
// Requests to the web server that keeps the statistics of a game, with scrambled data and a hash.
#ifndef DWC_ENCSESSION_H
#define DWC_ENCSESSION_H

#include "dwc/dwc_ranksession.h"

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    DWCi_ENC_SERVER_RELEASE = 0,
    DWCi_ENC_SERVER_DEBUG = 1,
    DWCi_ENC_SERVER_TEST = 2
};

void DWCi_EncSessionInitialize(int server, const char* initdata);
DWCiRankingSessionState DWCi_EncSessionProcess(void);
void DWCi_EncSessionCancel(void);
void DWCi_EncSessionShutdown(void);
void* DWCi_EncSessionGetResponse(u32* size); // body of the answer
// The callback checks an answer, and may change it.
DWCiRankingSessionResult DWCi_EncSessionGetAsync(const char* url, s32 pid, const void* data, u32 size,
                                                 BOOL (*callback)(u32* data, int size));

#ifdef __cplusplus
}
#endif

#endif
