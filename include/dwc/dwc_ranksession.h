// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
// Requests to the server that keeps the rankings.
#ifndef DWC_RANKSESSION_H
#define DWC_RANKSESSION_H

#include "dwc/dwc_ranking.h"

#include <types.h>

#define DWCi_RankingByteSwap32(value)                                                      \
    ((((u32)(value) << 24) & 0xFF000000) | (((u32)(value) << 8) & 0x00FF0000) |           \
     (((u32)(value) >> 8) & 0x0000FF00) | (((u32)(value) >> 24) & 0x000000FF))

#ifdef __cplusplus
extern "C" {
#endif

typedef enum DWCiRankingSessionState {
    DWCi_ENC_SESSION_STATE_CANCELED = 0,
    DWCi_ENC_SESSION_STATE_ERROR = 1,
    DWCi_ENC_SESSION_STATE_INITIAL = 2,
    DWCi_ENC_SESSION_STATE_INITIALIZED = 3,
    DWCi_ENC_SESSION_STATE_REQUEST = 4,
    DWCi_ENC_SESSION_STATE_GETTING_TOKEN = 5,
    DWCi_ENC_SESSION_STATE_GOT_TOKEN = 6,
    DWCi_ENC_SESSION_STATE_SENDING_DATA = 7,
    DWCi_ENC_SESSION_STATE_COMPLETED = 8
} DWCiRankingSessionState;

typedef enum DWCiRankingSessionResult {
    DWCi_ENC_SESSION_SUCCESS = 0,
    DWCi_ENC_SESSION_ERROR_NOTINITIALIZED = 1,
    DWCi_ENC_SESSION_ERROR_NOMEMORY = 2,
    DWCi_ENC_SESSION_ERROR_INVALID_KEY = 3
} DWCiRankingSessionResult;

void DWCi_RankingSessionInitialize(BOOL releaseserver, const char* initdata);
void DWCi_RankingSessionCancel(void);
void DWCi_RankingSessionShutdown(void);
DWCiRankingSessionResult DWCi_RankingSessionPutAsync(u32 category, s32 pid, DWCRnkRegion region, s32 score,
                                                     const void* data, u32 size);
DWCiRankingSessionResult DWCi_RankingSessionGetAsync(DWCRnkGetMode mode, u32 category, s32 pid, DWCRnkRegion region,
                                                     const DWCRnkGetParam* param);
DWCiRankingSessionState DWCi_RankingSessionProcess(void);
void* DWCi_RankingSessionGetResponse(u32* size);

#ifdef __cplusplus
}
#endif

#endif
