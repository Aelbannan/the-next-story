// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
// Rankings of a game: scores on the server that keeps the statistics.
#ifndef DWC_RANKING_H
#define DWC_RANKING_H

#include "dwc/dwc_account.h"

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DWC_RNK_DATA_MAX 764
#define DWC_RNK_CATEGORY_MAX 1000
#define DWC_RNK_GET_MAX 30
#define DWC_RNK_ORDER_ASC 0
#define DWC_RNK_ORDER_DES 1
#define DWC_RNK_FRIENDS_MAX 64

typedef enum DWCRnkError {
    DWC_RNK_SUCCESS = 0,
    DWC_RNK_IN_ERROR = 1,
    DWC_RNK_ERROR_INVALID_PARAMETER = 2,
    DWC_RNK_ERROR_INIT_ALREADYINITIALIZED = 3,
    DWC_RNK_ERROR_INIT_INVALID_INITDATASIZE = 4,
    DWC_RNK_ERROR_INIT_INVALID_INITDATA = 5,
    DWC_RNK_ERROR_INIT_INVALID_USERDATA = 6,
    DWC_RNK_ERROR_PUT_NOTREADY = 7,
    DWC_RNK_ERROR_PUT_INVALID_KEY = 8,
    DWC_RNK_ERROR_PUT_NOMEMORY = 9,
    DWC_RNK_ERROR_GET_NOTREADY = 10,
    DWC_RNK_ERROR_GET_INVALID_KEY = 11,
    DWC_RNK_ERROR_GET_NOMEMORY = 12,
    DWC_RNK_ERROR_CANCEL_NOTASK = 13,
    DWC_RNK_PROCESS_NOTASK = 14,
    DWC_RNK_PROCESS_TIMEOUT = 15,
    DWC_RNK_ERROR_INVALID_MODE = 16,
    DWC_RNK_ERROR_NOTCOMPLETED = 17,
    DWC_RNK_ERROR_EMPTY_RESPONSE = 18
} DWCRnkError;

typedef enum DWCRnkState {
    DWC_RNK_STATE_NOTREADY = 0,
    DWC_RNK_STATE_INITIALIZED = 1,
    DWC_RNK_STATE_PUT_ASYNC = 2,
    DWC_RNK_STATE_GET_ASYNC = 3,
    DWC_RNK_STATE_COMPLETED = 4,
    DWC_RNK_STATE_TIMEOUT = 5,
    DWC_RNK_STATE_ERROR = 6
} DWCRnkState;

// The game uses the one of its own region, 2.
typedef enum DWCRnkRegion {
    DWC_RNK_REGION_JP = 0x01,
    DWC_RNK_REGION_US = 0x02,
    DWC_RNK_REGION_EU = 0x04,
    DWC_RNK_REGION_KR = 0x08,
    DWC_RNK_REGION_ALL = 0xFF
} DWCRnkRegion;

// Which part of a ranking to get.
typedef enum DWCRnkGetMode {
    DWC_RNK_GET_MODE_ORDER = 0, // only the position of the player
    DWC_RNK_GET_MODE_TOPLIST = 1,
    DWC_RNK_GET_MODE_NEAR = 2,
    DWC_RNK_GET_MODE_FRIENDS = 3,
    DWC_RNK_GET_MODE_NEAR_HI = 4,
    DWC_RNK_GET_MODE_NEAR_LOW = 5
} DWCRnkGetMode;

// Entry of a ranking
typedef struct DWCRnkData {
    /* 0x00 */ u32 order;
    /* 0x04 */ s32 pid;
    /* 0x08 */ s32 score;
    /* 0x0C */ DWCRnkRegion region;
    /* 0x10 */ u32 lastupdate;
    /* 0x14 */ u32 size; // of the user data
    /* 0x18 */ void* userdata;
} DWCRnkData;

// 0x110 bytes
typedef struct DWCRnkGetParam {
    /* 0x00 */ u32 size; // of the part of the union that the mode uses
    /* 0x04 */ union {
        struct {
            u32 sort;
            u32 since;
        } order;
        struct {
            u32 sort;
            u32 limit;
            u32 since;
        } toplist;
        struct {
            u32 sort;
            u32 limit;
            u32 since;
        } near;
        struct {
            u32 sort;
            u32 limit;
            u32 since;
            s32 friends[DWC_RNK_FRIENDS_MAX];
        } friends;
        u32 data;
    };
} DWCRnkGetParam;

DWCRnkError DWC_RnkInitialize(const char* initdata, const DWCUserData* userdata);
DWCRnkError DWC_RnkShutdown(void);
DWCRnkError DWC_RnkPutScoreAsync(u32 category, DWCRnkRegion region, s32 score, const void* data, u32 size);
DWCRnkError DWC_RnkGetScoreAsync(DWCRnkGetMode mode, u32 category, DWCRnkRegion region, const DWCRnkGetParam* param);
// 0x806D4E00, name likely, from the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0)
DWCRnkError DWC_RnkCancelProcess(void);
DWCRnkError DWC_RnkProcess(void);
// 0x806D4FD0, name likely, from the same decompilation
DWCRnkState DWC_RnkGetState(void);
DWCRnkError DWC_RnkResGetRow(DWCRnkData* out, u32 index);
DWCRnkError DWC_RnkResGetRowCount(u32* count);

#ifdef __cplusplus
}
#endif

#endif
