// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "dwc/dwc_ranksession.h"

#include "dwc/dwc_common.h"
#include "dwc/dwc_encsession.h"
#include "dwc/dwc_memfunc.h"
#include "dwc/dwc_report.h"

#include <string.h>

// Headers of the requests, in little endian order
typedef struct DWCiRankingPutHeader {
    /* 0x00 */ u32 region;
    /* 0x04 */ u32 category;
    /* 0x08 */ s32 score;
    /* 0x0C */ u32 size;
} DWCiRankingPutHeader;

typedef struct DWCiRankingGetHeader {
    /* 0x00 */ u32 region;
    /* 0x04 */ u32 category;
    /* 0x08 */ DWCRnkGetMode mode;
    /* 0x0C */ u32 size;
} DWCiRankingGetHeader;

static BOOL DWCi_RankingSessionVaridateResponse(u32* buf, int len);

void DWCi_RankingSessionInitialize(BOOL releaseserver, const char* initdata) {
    DWCi_EncSessionInitialize(!releaseserver, initdata);
}

DWCiRankingSessionState DWCi_RankingSessionProcess(void) {
    return DWCi_EncSessionProcess();
}

void DWCi_RankingSessionCancel(void) {
    DWCi_EncSessionCancel();
}

void DWCi_RankingSessionShutdown(void) {
    DWCi_EncSessionShutdown();
}

void* DWCi_RankingSessionGetResponse(u32* size) {
    return DWCi_EncSessionGetResponse(size);
}

DWCiRankingSessionResult DWCi_RankingSessionPutAsync(u32 category, s32 pid, DWCRnkRegion region, s32 score,
                                                     const void* data, u32 size) {
    DWCiRankingPutHeader putheader;
    DWCiRankingSessionResult res;
    u8* tmpbuf;

    putheader.region = DWCi_RankingLittleEndian32(region);
    putheader.category = DWCi_RankingLittleEndian32(category);
    putheader.score = DWCi_RankingLittleEndian32(score);
    putheader.size = DWCi_RankingLittleEndian32(size);

    tmpbuf = DWC_Alloc(DWC_ALLOCTYPE_RANKING, size + sizeof(putheader));
    if (tmpbuf == NULL) {
        return DWCi_ENC_SESSION_ERROR_NOMEMORY;
    }

    memcpy(tmpbuf, &putheader, sizeof(putheader));
    memcpy(tmpbuf + sizeof(putheader), data, size);
    res = DWCi_EncSessionGetAsync("/web/client/put2.asp", pid, tmpbuf, size + sizeof(putheader), NULL);
    DWC_Free(DWC_ALLOCTYPE_RANKING, tmpbuf, 0);
    return res;
}

DWCiRankingSessionResult DWCi_RankingSessionGetAsync(DWCRnkGetMode mode, u32 category, s32 pid, DWCRnkRegion region,
                                                     const DWCRnkGetParam* param) {
    DWCiRankingGetHeader getheader;
    DWCiRankingSessionResult res;
    DWCRnkGetParam paramcopy;
    u8* tmpbuf;
    int i;
    u32* ptr;

    paramcopy = *param;
    getheader.region = DWCi_RankingLittleEndian32(region);
    getheader.category = DWCi_RankingLittleEndian32(category);
    getheader.mode = DWCi_RankingLittleEndian32(mode);
    getheader.size = DWCi_RankingLittleEndian32(paramcopy.size);

    ptr = &paramcopy.data;
    for (i = 0; i < paramcopy.size / sizeof(u32); i++) {
        ptr[i] = DWCi_RankingLittleEndian32(ptr[i]);
    }

    tmpbuf = DWC_Alloc(DWC_ALLOCTYPE_RANKING, paramcopy.size + sizeof(getheader));
    if (tmpbuf == NULL) {
        return DWCi_ENC_SESSION_ERROR_NOMEMORY;
    }

    memcpy(tmpbuf, &getheader, sizeof(getheader));
    memcpy(tmpbuf + sizeof(getheader), &paramcopy.data, paramcopy.size);
    res = DWCi_EncSessionGetAsync("/web/client/get2.asp", pid, tmpbuf, paramcopy.size + sizeof(getheader),
                                  DWCi_RankingSessionVaridateResponse);
    DWC_Free(DWC_ALLOCTYPE_RANKING, tmpbuf, 0);
    return res;
}

// Converts an answer from little endian order.
static BOOL DWCi_RankingSessionVaridateResponse(u32* buf, int len) {
    u32* ptr;
    int offset;
    u32 i;
    int num;

    if (len > 0) {
        if (len < (int)(3 * sizeof(u32))) {
            return FALSE;
        }
        num = len / (int)sizeof(u32);
        ptr = buf;
        ptr[0] = DWCi_RankingLittleEndian32(ptr[0]);

        switch (ptr[0]) {
            case DWC_RNK_GET_MODE_ORDER:
                ptr[1] = DWCi_RankingLittleEndian32(ptr[1]);
                ptr[2] = DWCi_RankingLittleEndian32(ptr[2]);
                break;
            case DWC_RNK_GET_MODE_TOPLIST:
            case DWC_RNK_GET_MODE_NEAR:
            case DWC_RNK_GET_MODE_FRIENDS:
            case DWC_RNK_GET_MODE_NEAR_HI:
            case DWC_RNK_GET_MODE_NEAR_LOW:
                ptr[1] = DWCi_RankingLittleEndian32(ptr[1]);
                ptr[2] = DWCi_RankingLittleEndian32(ptr[2]);
                offset = 3;

                for (i = 0; i < ptr[1]; i++) {
                    if (offset > num - 6) {
                        DWC_Printf(DWC_REPORTFLAG_ERROR, "memory access over\n");
                        return FALSE;
                    }

                    ((DWCRnkData*)&ptr[offset])->order =
                        DWCi_RankingLittleEndian32(((DWCRnkData*)&ptr[offset])->order);
                    ((DWCRnkData*)&ptr[offset])->pid =
                        DWCi_RankingLittleEndian32(((DWCRnkData*)&ptr[offset])->pid);
                    ((DWCRnkData*)&ptr[offset])->score =
                        DWCi_RankingLittleEndian32(((DWCRnkData*)&ptr[offset])->score);
                    ((DWCRnkData*)&ptr[offset])->region =
                        DWCi_RankingLittleEndian32(((DWCRnkData*)&ptr[offset])->region);
                    ((DWCRnkData*)&ptr[offset])->lastupdate =
                        DWCi_RankingLittleEndian32(((DWCRnkData*)&ptr[offset])->lastupdate);
                    ((DWCRnkData*)&ptr[offset])->size =
                        DWCi_RankingLittleEndian32(((DWCRnkData*)&ptr[offset])->size);

                    // What the entry says about its size must not lead out of the answer either
                    if (((DWCRnkData*)&ptr[offset])->size > (u32)(num - offset - 6) * sizeof(u32)) {
                        DWC_Printf(DWC_REPORTFLAG_ERROR, "memory access over\n");
                        return FALSE;
                    }
                    offset += 6 + ((DWCRnkData*)&ptr[offset])->size / sizeof(u32);
                }
                break;
            default:
                DWC_Printf(DWC_REPORTFLAG_ERROR, "Invalid RNK_GET mode : %d\n", ptr[0]);
                return FALSE;
        }
    }

    return TRUE;
}
