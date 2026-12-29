// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
// Error state of the DWC library.
#ifndef DWC_ERROR_H
#define DWC_ERROR_H

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

// Parts of the detailed code: what the library did, which library found the error, and its kind.
#define DWC_ECODE_SEQ_LOGIN (-60000)
#define DWC_ECODE_SEQ_FRIEND (-70000)
#define DWC_ECODE_SEQ_MATCH (-80000)
#define DWC_ECODE_SEQ_ETC (-90000)
#define DWC_ECODE_GS_GP (-1000)
#define DWC_ECODE_GS_PERS (-2000)
#define DWC_ECODE_GS_QR2 (-4000)
#define DWC_ECODE_GS_SB (-5000)
#define DWC_ECODE_GS_NN (-6000)
#define DWC_ECODE_GS_GT2 (-7000)
#define DWC_ECODE_TYPE_ALLOC (-1)
#define DWC_ECODE_TYPE_PARAM (-2)
#define DWC_ECODE_TYPE_SO_SOCKET (-3)
#define DWC_ECODE_TYPE_NETWORK (-10)
#define DWC_ECODE_TYPE_SERVER (-20)
#define DWC_ECODE_TYPE_DNS (-30)
#define DWC_ECODE_TYPE_DATA (-40)
#define DWC_ECODE_TYPE_SOCKET (-50)
#define DWC_ECODE_TYPE_BIND (-60)
#define DWC_ECODE_TYPE_TIMEOUT (-70)
#define DWC_ECODE_TYPE_PEER (-80)
#define DWC_ECODE_TYPE_CONN_OVER (-100)
#define DWC_ECODE_TYPE_STATS_AUTH (-200)
#define DWC_ECODE_TYPE_STATS_LOAD (-210)
#define DWC_ECODE_TYPE_STATS_SAVE (-220)
#define DWC_ECODE_TYPE_OTHER (-410)
#define DWC_ECODE_TYPE_MUCH_FAILURE (-420)
#define DWC_ECODE_TYPE_SC_CL_FAIL (-430)
#define DWC_ECODE_TYPE_CLOSE (-600)
#define DWC_ECODE_TYPE_TRANS_HEADER (-610)
#define DWC_ECODE_TYPE_TRANS_BODY (-620)
#define DWC_ECODE_TYPE_UNEXPECTED (-9)

// Kinds of errors. 0x806CA040 shows that the variables have an enum type: a test of the constant is not folded there.
typedef enum DWCErrorType {
    DWC_ERROR_NONE = 0,
    DWC_ERROR_DS_MEMORY_ANY = 1,
    DWC_ERROR_AUTH_ANY = 2,
    DWC_ERROR_AUTH_OUT_OF_SERVICE = 3,
    DWC_ERROR_AUTH_STOP_SERVICE = 4,
    DWC_ERROR_AC_ANY = 5,
    DWC_ERROR_NETWORK = 6,
    DWC_ERROR_GHTTP_ANY = 7,
    DWC_ERROR_DISCONNECTED = 8,
    DWC_ERROR_FATAL = 9,
    DWC_ERROR_FRIENDS_SHORTAGE = 10,
    DWC_ERROR_NOT_FRIEND_SERVER = 11,
    DWC_ERROR_SERVER_FULL = 12
} DWCErrorType;

// Error state of the library: get, test, set (error, detailed code), clear.
int DWC_GetLastErrorEx(int* code, u32* type);  // the type is unsigned in 0x8050C16C
BOOL DWCi_IsError(void);
void DWCi_SetError(int error, int code);
void DWC_ClearError(void);

#ifdef __cplusplus
}
#endif

#endif
