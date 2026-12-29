// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "dwc/dwc_ranking.h"

#include "dwc/dwc_auth_interface.h"
#include "dwc/dwc_common.h"
#include "dwc/dwc_error.h"
#include "dwc/dwc_nonport.h"
#include "dwc/dwc_ranksession.h"
#include "dwc/dwc_report.h"

#include <revolution/OS.h>

// Entry of a ranking in an answer: DWCRnkData with the user data itself in place of the pointer
typedef struct DWCiRankingRow {
    /* 0x00 */ u32 order;
    /* 0x04 */ s32 pid;
    /* 0x08 */ s32 score;
    /* 0x0C */ u32 region;
    /* 0x10 */ u32 lastupdate;
    /* 0x14 */ u32 size; // of the user data that follows at +0x18
} DWCiRankingRow;

// Answer to a request
typedef struct DWCiRankingResponse {
    /* 0x00 */ DWCRnkGetMode mode;
    /* 0x04 */ union {
        void* header;
        struct {
            u32 count;
            u32 total;
            DWCiRankingRow rankingdata; // the first one
        }* listheader;
        struct {
            u32 order;
            u32 total;
        }* orderheader;
    };
} DWCiRankingResponse;

static struct {
    /* 0x00 */ DWCRnkState state;
    /* 0x04 */ s32 pid;
} g_rankinginfo = { DWC_RNK_STATE_NOTREADY, 0 };

static s64 s_ranking_start_time;

DWCRnkError DWC_RnkInitialize(const char* initdata, const DWCUserData* userdata) {
    int pid;

    if (!DWC_CheckUserData(userdata) || !DWC_CheckHasProfile(userdata)) {
        return DWC_RNK_ERROR_INIT_INVALID_USERDATA;
    }

    pid = userdata->mProfileId;
    if (DWCi_IsError()) {
        return DWC_RNK_IN_ERROR;
    }
    if (g_rankinginfo.state != DWC_RNK_STATE_NOTREADY) {
        return DWC_RNK_ERROR_INIT_ALREADYINITIALIZED;
    }

    g_rankinginfo.pid = pid;
    if (DWCi_Auth_GetServer() == DWC_SVR_RELEASE) {
        DWCi_RankingSessionInitialize(TRUE, initdata);
    } else {
        DWCi_RankingSessionInitialize(FALSE, initdata);
    }

    g_rankinginfo.state = DWC_RNK_STATE_INITIALIZED;
    return DWC_RNK_SUCCESS;
}

DWCRnkError DWC_RnkShutdown(void) {
    DWCi_RankingSessionShutdown();
    g_rankinginfo.state = DWC_RNK_STATE_NOTREADY;
    return DWC_RNK_SUCCESS;
}

DWCRnkError DWC_RnkPutScoreAsync(u32 category, DWCRnkRegion region, s32 score, const void* data, u32 size) {
    DWCiRankingSessionResult res;

    if (DWCi_IsError()) {
        return DWC_RNK_IN_ERROR;
    }
    if (g_rankinginfo.state != DWC_RNK_STATE_INITIALIZED && g_rankinginfo.state != DWC_RNK_STATE_COMPLETED) {
        return DWC_RNK_ERROR_PUT_NOTREADY;
    }
    if (category > DWC_RNK_CATEGORY_MAX || size > DWC_RNK_DATA_MAX) {
        return DWC_RNK_ERROR_INVALID_PARAMETER;
    }
    if (data == NULL && size != 0) {
        return DWC_RNK_ERROR_INVALID_PARAMETER;
    }

    res = DWCi_RankingSessionPutAsync(category, g_rankinginfo.pid, region, score, data, size);
    switch (res) {
        case DWCi_ENC_SESSION_ERROR_INVALID_KEY:
            return DWC_RNK_ERROR_PUT_INVALID_KEY;
        case DWCi_ENC_SESSION_ERROR_NOMEMORY:
            return DWC_RNK_ERROR_PUT_NOMEMORY;
    }

    g_rankinginfo.state = DWC_RNK_STATE_PUT_ASYNC;
    s_ranking_start_time = DWCi_Np_GetTick();
    DWC_Printf(DWC_REPORTFLAG_INFO, "Timeout counter has been reset.\n");
    return DWC_RNK_SUCCESS;
}

DWCRnkError DWC_RnkGetScoreAsync(DWCRnkGetMode mode, u32 category, DWCRnkRegion region, const DWCRnkGetParam* param) {
    DWCiRankingSessionResult res;

    if (DWCi_IsError()) {
        return DWC_RNK_IN_ERROR;
    }
    if (g_rankinginfo.state != DWC_RNK_STATE_INITIALIZED && g_rankinginfo.state != DWC_RNK_STATE_COMPLETED) {
        return DWC_RNK_ERROR_GET_NOTREADY;
    }
    if (category > DWC_RNK_CATEGORY_MAX || param == NULL) {
        return DWC_RNK_ERROR_INVALID_PARAMETER;
    }

    switch (mode) {
        case DWC_RNK_GET_MODE_ORDER:
            if (param->size != sizeof(param->order)) {
                return DWC_RNK_ERROR_INVALID_PARAMETER;
            }
            switch (param->order.sort) {
                case DWC_RNK_ORDER_ASC:
                case DWC_RNK_ORDER_DES:
                    break;
                default:
                    return DWC_RNK_ERROR_INVALID_PARAMETER;
            }
            break;
        case DWC_RNK_GET_MODE_TOPLIST:
            if (param->size != sizeof(param->toplist)) {
                return DWC_RNK_ERROR_INVALID_PARAMETER;
            }
            switch (param->toplist.sort) {
                case DWC_RNK_ORDER_ASC:
                case DWC_RNK_ORDER_DES:
                    break;
                default:
                    return DWC_RNK_ERROR_INVALID_PARAMETER;
            }
            if (param->toplist.limit > DWC_RNK_GET_MAX || param->toplist.limit == 0) {
                return DWC_RNK_ERROR_INVALID_PARAMETER;
            }
            break;
        case DWC_RNK_GET_MODE_NEAR:
        case DWC_RNK_GET_MODE_NEAR_HI:
        case DWC_RNK_GET_MODE_NEAR_LOW:
            if (param->size != sizeof(param->near)) {
                return DWC_RNK_ERROR_INVALID_PARAMETER;
            }
            switch (param->near.sort) {
                case DWC_RNK_ORDER_ASC:
                case DWC_RNK_ORDER_DES:
                    break;
                default:
                    return DWC_RNK_ERROR_INVALID_PARAMETER;
            }
            if (param->near.limit > DWC_RNK_GET_MAX || param->near.limit <= 1) {
                return DWC_RNK_ERROR_INVALID_PARAMETER;
            }
            break;
        case DWC_RNK_GET_MODE_FRIENDS:
            if (param->size != sizeof(param->friends)) {
                return DWC_RNK_ERROR_INVALID_PARAMETER;
            }
            switch (param->friends.sort) {
                case DWC_RNK_ORDER_ASC:
                case DWC_RNK_ORDER_DES:
                    break;
                default:
                    return DWC_RNK_ERROR_INVALID_PARAMETER;
            }
            if (param->friends.limit > DWC_RNK_FRIENDS_MAX + 1 || param->friends.limit <= 1) {
                return DWC_RNK_ERROR_INVALID_PARAMETER;
            }
            break;
    }

    res = DWCi_RankingSessionGetAsync(mode, category, g_rankinginfo.pid, region, param);
    switch (res) {
        case DWCi_ENC_SESSION_ERROR_INVALID_KEY:
            return DWC_RNK_ERROR_GET_INVALID_KEY;
        case DWCi_ENC_SESSION_ERROR_NOMEMORY:
            return DWC_RNK_ERROR_GET_NOMEMORY;
    }

    g_rankinginfo.state = DWC_RNK_STATE_GET_ASYNC;
    s_ranking_start_time = DWCi_Np_GetTick();
    DWC_Printf(DWC_REPORTFLAG_INFO, "Timeout counter has been reset.\n");
    return DWC_RNK_SUCCESS;
}

DWCRnkError DWC_RnkCancelProcess(void) {
    if (DWCi_IsError()) {
        return DWC_RNK_IN_ERROR;
    }
    if (g_rankinginfo.state != DWC_RNK_STATE_PUT_ASYNC && g_rankinginfo.state != DWC_RNK_STATE_GET_ASYNC) {
        return DWC_RNK_ERROR_CANCEL_NOTASK;
    }

    DWCi_RankingSessionCancel();
    g_rankinginfo.state = DWC_RNK_STATE_ERROR;
    return DWC_RNK_SUCCESS;
}

DWCRnkError DWC_RnkProcess(void) {
    if (DWCi_IsError()) {
        return DWC_RNK_IN_ERROR;
    }
    if (g_rankinginfo.state == DWC_RNK_STATE_TIMEOUT) {
        return DWC_RNK_PROCESS_TIMEOUT;
    }
    if (g_rankinginfo.state != DWC_RNK_STATE_PUT_ASYNC && g_rankinginfo.state != DWC_RNK_STATE_GET_ASYNC) {
        return DWC_RNK_PROCESS_NOTASK;
    }

    switch (DWCi_RankingSessionProcess()) {
        case DWCi_ENC_SESSION_STATE_ERROR:
            g_rankinginfo.state = DWC_RNK_STATE_ERROR;
            break;
        case DWCi_ENC_SESSION_STATE_CANCELED:
            g_rankinginfo.state = DWC_RNK_STATE_ERROR;
            break;
        case DWCi_ENC_SESSION_STATE_INITIAL:
            break;
        case DWCi_ENC_SESSION_STATE_REQUEST:
        case DWCi_ENC_SESSION_STATE_GETTING_TOKEN:
        case DWCi_ENC_SESSION_STATE_GOT_TOKEN:
        case DWCi_ENC_SESSION_STATE_SENDING_DATA:
            if (DWCi_Np_TicksToMilliSeconds(DWCi_Np_GetTick() - s_ranking_start_time) > 30000) {
                DWC_Printf(DWC_REPORTFLAG_INFO, "Timeout!!");
                DWCi_RankingSessionCancel();
                g_rankinginfo.state = DWC_RNK_STATE_TIMEOUT;
                DWCi_SetError(DWC_ERROR_GHTTP_ANY, -98070);
                return DWC_RNK_PROCESS_TIMEOUT;
            }
            break;
        case DWCi_ENC_SESSION_STATE_COMPLETED:
            g_rankinginfo.state = DWC_RNK_STATE_COMPLETED;
            break;
    }

    return DWC_RNK_SUCCESS;
}

DWCRnkState DWC_RnkGetState(void) {
    return g_rankinginfo.state;
}

static DWCRnkError DWCi_RankingGetResponse(DWCiRankingResponse* out, u32* size) {
    u32 len;
    void* buf;

    if (DWCi_IsError()) {
        return DWC_RNK_IN_ERROR;
    }
    if (g_rankinginfo.state != DWC_RNK_STATE_COMPLETED) {
        return DWC_RNK_ERROR_NOTCOMPLETED;
    }

    buf = DWCi_RankingSessionGetResponse(&len);
    if (len == 0) {
        return DWC_RNK_ERROR_EMPTY_RESPONSE;
    }

    out->mode = (DWCRnkGetMode)((u32*)buf)[0];
    out->header = &((u32*)buf)[1];
    *size = len;
    return DWC_RNK_SUCCESS;
}

DWCRnkError DWC_RnkResGetRow(DWCRnkData* out, u32 index) {
    DWCiRankingRow* ptr;
    u8* rowdata;
    DWCiRankingResponse res;
    u32 size;
    DWCRnkError err;

    if (DWCi_IsError()) {
        return DWC_RNK_IN_ERROR;
    }

    err = DWCi_RankingGetResponse(&res, &size);
    if (err != DWC_RNK_SUCCESS) {
        return err;
    }

    switch (res.mode) {
        case DWC_RNK_GET_MODE_ORDER:
            return DWC_RNK_ERROR_INVALID_MODE;
        case DWC_RNK_GET_MODE_TOPLIST:
        case DWC_RNK_GET_MODE_NEAR:
        case DWC_RNK_GET_MODE_FRIENDS:
        case DWC_RNK_GET_MODE_NEAR_HI:
        case DWC_RNK_GET_MODE_NEAR_LOW:
            break;
    }

    if (out == NULL) {
        return DWC_RNK_ERROR_INVALID_PARAMETER;
    }
    if (index >= res.listheader->count) {
        return DWC_RNK_ERROR_INVALID_PARAMETER;
    }

    ptr = &res.listheader->rankingdata;
    while (index-- > 0) {
        ptr = (DWCiRankingRow*)((u8*)(ptr + 1) + ptr->size);
    }
    rowdata = (u8*)(ptr + 1);
    if ((uintptr_t)rowdata + ptr->size > (uintptr_t)res.header + size) {
        return DWC_RNK_ERROR_INVALID_PARAMETER;
    }

    out->order = ptr->order;
    out->pid = ptr->pid;
    out->score = ptr->score;
    out->region = (DWCRnkRegion)ptr->region;
    out->lastupdate = ptr->lastupdate;
    out->size = ptr->size;
    out->userdata = rowdata;
    return DWC_RNK_SUCCESS;
}

DWCRnkError DWC_RnkResGetRowCount(u32* count) {
    DWCiRankingResponse res;
    u32 size;
    DWCRnkError err;

    if (DWCi_IsError()) {
        return DWC_RNK_IN_ERROR;
    }

    err = DWCi_RankingGetResponse(&res, &size);
    if (err != DWC_RNK_SUCCESS) {
        return err;
    }

    if (count == NULL) {
        return DWC_RNK_ERROR_INVALID_PARAMETER;
    }

    switch (res.mode) {
        case DWC_RNK_GET_MODE_ORDER:
            return DWC_RNK_ERROR_INVALID_MODE;
        case DWC_RNK_GET_MODE_TOPLIST:
        case DWC_RNK_GET_MODE_NEAR:
        case DWC_RNK_GET_MODE_FRIENDS:
        case DWC_RNK_GET_MODE_NEAR_HI:
        case DWC_RNK_GET_MODE_NEAR_LOW:
            break;
    }

    *count = res.listheader->count;
    return DWC_RNK_SUCCESS;
}
