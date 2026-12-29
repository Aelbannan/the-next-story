// Check of words against the server's list of forbidden words.
#ifndef DWC_PROF_H
#define DWC_PROF_H

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

enum DWCProfState {
    DWC_PROF_STATE_IDLE = 0,
    DWC_PROF_STATE_BUSY = 1,
    DWC_PROF_STATE_SUCCESS = 2,
    DWC_PROF_STATE_ERROR = 3
};

// 0x806D42F0, name likely, from the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
// Starts a check: writes one byte for each word (1: forbidden) and the number of forbidden words.
BOOL DWCi_CheckProfanityAsync(const wchar_t** words, int wordNum, const void* unused, int timeout, u8* results,
                              int* badWordNum, char region);
int DWC_CheckProfanityProcess(void); // process, returns the state
BOOL DWC_CheckProfanityAsync(const wchar_t** words, int wordNum, const void* unused, int timeout, u8* results, int* badWordNum);

#ifdef __cplusplus
}
#endif

#endif
