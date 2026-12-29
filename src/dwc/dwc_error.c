// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "dwc/dwc_error.h"

#include "dwc/dwc_common.h"

// The last error of the library. It stays until DWC_ClearError clears it, a fatal error stays for good.

static int stDwcLastError = DWC_ERROR_NONE;
static int stDwcErrorCode = 0;

// 0x806A7020: returns the last error, its detailed code and what the game has to do about it
int DWC_GetLastErrorEx(int* code, u32* type) {
    if (code != NULL) {
        *code = stDwcErrorCode;
    }

    if (type != NULL) {
        switch (stDwcLastError) {
            case DWC_ERROR_AUTH_ANY:
            case DWC_ERROR_AUTH_OUT_OF_SERVICE:
            case DWC_ERROR_AUTH_STOP_SERVICE:
            case DWC_ERROR_AC_ANY:
            case DWC_ERROR_DISCONNECTED:
            case 14:
            case 16:
            case 18:
            case 21:
                *type = 6;
                break;
            case DWC_ERROR_NETWORK:
                *type = 3;
                break;
            case DWC_ERROR_GHTTP_ANY:
                *type = 4;
                break;
            case 13:
                *type = 5;
                break;
            case 22:
                *type = 8;
                break;
            case DWC_ERROR_FRIENDS_SHORTAGE:
            case DWC_ERROR_NOT_FRIEND_SERVER:
            case DWC_ERROR_SERVER_FULL:
            case 24:
                *type = 1;
                break;
            case 15:
            case 17:
            case 19:
            case 20:
            case 23:
            case 25:
                *type = 2;
                break;
            case DWC_ERROR_DS_MEMORY_ANY:
            case DWC_ERROR_FATAL:
                *type = 7;
                break;
            default:
                *type = 0;
                break;
        }
    }

    return stDwcLastError;
}

void DWC_ClearError(void) {
    if (stDwcLastError != DWC_ERROR_FATAL) {
        stDwcLastError = DWC_ERROR_NONE;
        stDwcErrorCode = 0;
    }
}

BOOL DWCi_IsError(void) {
    return stDwcLastError != DWC_ERROR_NONE;
}

void DWCi_SetError(int error, int code) {
    if (stDwcLastError != DWC_ERROR_FATAL) {
        stDwcLastError = error;
        stDwcErrorCode = code;
    }
}
