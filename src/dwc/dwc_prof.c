#include "dwc/dwc_prof.h"

#include "dwc/dwc_auth_interface.h"
#include "dwc/dwc_common.h"
#include "dwc/dwc_error.h"
#include "dwc/dwc_memfunc.h"
#include "dwc/dwc_nonport.h"
#include "dwc/dwc_report.h"

#include <revolution/OS.h>
#include <string.h>
#include <wchar.h>

#define WORD_MAX 50
#define CHARACTER_MAX 500
#define DEFAULT_TIMEOUT 30000 // ms

// Codes of the authentication server and of this check
#define RESULT_NETWORK_ERROR -20100
#define RESULT_NO_RETURN_CODE -20101
#define ERROR_BASE -33000
#define ERROR_TIMEOUT -33010
#define ERROR_SERVER -33020
#define ERROR_CONSOLE -33030

#define MSEC_TO_TICKS(msec) ((msec) * (DWC_BUS_CLOCK / 4 / 1000))

typedef struct ProfControl {
    /* 0x00 */ int mWordNum;
    /* 0x04 */ wchar_t* mText; // the words, with a tab between them; then as UTF-16BE
    /* 0x08 */ u8* mResults;
    /* 0x0C */ int* mBadWordNum;
    /* 0x10 */ s64 mEndTime;
    /* 0x18 */ BOOL mIsAborted;
    /* 0x20 */ u64 mWordMask; // one bit for each word that is not empty
    /* 0x28 */ int mEmptyWordNum;
} ProfControl;

static ProfControl sControl;

BOOL DWCi_CheckProfanityAsync(const wchar_t** words, int wordNum, const void* unused, int timeout, u8* results,
                              int* badWordNum, char region) {
    int length;
    int position;
    int i;
    int j;
    wchar_t* text;
    BOOL result;

    memset(&sControl, 0, sizeof(sControl));
    sControl.mIsAborted = FALSE;
    sControl.mWordNum = wordNum;
    sControl.mResults = results;
    sControl.mBadWordNum = badWordNum;

    if (words == NULL || wordNum <= 0 || wordNum > WORD_MAX || results == NULL || badWordNum == NULL) {
        return FALSE;
    }

    length = 0;
    for (i = 0; i < wordNum; i++) {
        if (wcslen(words[i]) != 0) {
            length += wcslen(words[i]) + 1;
            sControl.mWordMask |= 1ULL << i;
        } else {
            sControl.mEmptyWordNum++;
        }
    }
    if (length > 0) {
        length--;
    }

    if (length > CHARACTER_MAX) {
        DWC_Printf(DWC_REPORTFLAG_AUTH, "too many characters %d(> 500)\n", length);
        return FALSE;
    }
    if (sControl.mWordMask == 0) {
        return TRUE;
    }

    text = sControl.mText = DWC_Alloc(DWC_ALLOCTYPE_AUTH, (length + 1) * sizeof(wchar_t));
    if (text == NULL) {
        return FALSE;
    }

    position = 0;
    for (j = 0; j < wordNum; j++) {
        if (sControl.mWordMask & (1ULL << j)) {
            wcscpy(&text[position], words[j]);
            position += wcslen(words[j]);
            if (position >= length) {
                break;
            }
            text[position++] = L'\t';
        }
    }

    // Characters of the console have 2 bytes in big-endian order. Those of the host are no smaller, so the text can be
    // converted where it is.
    for (i = 0; i < length; i++) {
        u16 character = (u16)text[i];

        ((u8*)text)[i * 2] = (u8)(character >> 8);
        ((u8*)text)[i * 2 + 1] = (u8)character;
    }

    result = DWCi_Auth_Prof_StartAuthentication(sControl.mText, length * 2, region, DWC_Alloc, DWC_Free);
    if (result == TRUE) {
        if (timeout <= 0) {
            sControl.mEndTime = DWCi_Np_GetTick() + MSEC_TO_TICKS(DEFAULT_TIMEOUT);
        } else {
            sControl.mEndTime = DWCi_Np_GetTick() + MSEC_TO_TICKS(timeout);
        }
    } else {
        DWC_Free(DWC_ALLOCTYPE_AUTH, sControl.mText, 0);
        sControl.mText = NULL;
    }

    return result;
}

int DWC_CheckProfanityProcess(void) {
    int state;

    if (sControl.mText == NULL) {
        return DWC_PROF_STATE_IDLE;
    }

    if (sControl.mWordMask == 0) {
        int i;

        DWC_Printf(DWC_REPORTFLAG_AUTH, " all words are empty. profcheck successed unconditionally\n");
        memset(sControl.mResults, 0, sControl.mWordNum);
        *sControl.mBadWordNum = 0;
        for (i = 0; i < sControl.mWordNum; i++) {
            sControl.mResults[i] = 0;
        }
        state = DWC_PROF_STATE_SUCCESS;
    } else if (DWCi_Auth_IsFinished()) {
        DWCProfResult* answer;

        DWC_Printf(DWC_REPORTFLAG_AUTH, " Auth completed\n");
        answer = DWCi_Auth_GetProfResult();
        if (DWCi_Auth_IsSucceeded()) {
            DWC_Printf(DWC_REPORTFLAG_AUTH, " profcheck successed\n");
            memset(sControl.mResults, 0, sControl.mWordNum);
            *sControl.mBadWordNum = 0;
            if (sControl.mWordNum - sControl.mEmptyWordNum != strlen(answer->words)) {
                DWCi_SetError(17, ERROR_SERVER);
                state = DWC_PROF_STATE_ERROR;
            } else {
                int emptyNum = 0;
                int i;

                for (i = 0; i < sControl.mWordNum; i++) {
                    if (!(sControl.mWordMask & (1ULL << i))) {
                        sControl.mResults[i] = 0;
                        emptyNum++;
                    } else if (answer->words[i - emptyNum] == '0') {
                        sControl.mResults[i] = 0;
                    } else {
                        sControl.mResults[i] = 1;
                        (*sControl.mBadWordNum)++;
                    }
                }
                state = DWC_PROF_STATE_SUCCESS;
            }
        } else {
            int code = DWCi_Auth_GetErrorCode();

            DWC_Printf(DWC_REPORTFLAG_AUTH, " profcheck failed (%d)\n", code);
            if (answer->failed == TRUE) {
                DWCi_SetError(18, ERROR_TIMEOUT);
            } else if ((code >= -23999 && code <= -23000) || code == RESULT_NO_RETURN_CODE) {
                DWCi_SetError(18, ERROR_SERVER);
            } else if ((code >= -29999 && code <= -29000) || code == RESULT_NETWORK_ERROR) {
                DWCi_SetError(18, ERROR_CONSOLE);
            } else {
                DWCi_SetError(17, code % 1000 + ERROR_BASE);
            }
            state = DWC_PROF_STATE_ERROR;
        }
    } else if (sControl.mEndTime > 0 && DWCi_Np_GetTick() > sControl.mEndTime && !sControl.mIsAborted) {
        DWC_Printf(DWC_REPORTFLAG_AUTH, "timeout hit\n");
        sControl.mIsAborted = TRUE;
        DWCi_Auth_AbortAuthentication();
        DWCi_SetError(18, ERROR_TIMEOUT);
        state = DWC_PROF_STATE_ERROR;
    } else {
        DWCi_Auth_ProcessAuthentication();
        return DWC_PROF_STATE_BUSY;
    }

    if (sControl.mText != NULL) {
        DWC_Free(DWC_ALLOCTYPE_AUTH, sControl.mText, 0);
    }
    sControl.mText = NULL;
    return state;
}

BOOL DWC_CheckProfanityAsync(const wchar_t** words, int wordNum, const void* unused, int timeout, u8* results, int* badWordNum) {
    return DWCi_CheckProfanityAsync(words, wordNum, unused, timeout, results, badWordNum, OSGetAppGamename()[3]);
}
