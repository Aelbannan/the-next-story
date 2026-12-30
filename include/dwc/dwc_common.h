// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
// Shared declarations of the DWC library (Nintendo Wi-Fi Connection on top of the GameSpy SDK).
// Functions without a name in the game's strings or in a published source keep their address as their name.
#ifndef DWC_COMMON_H
#define DWC_COMMON_H

#include <stddef.h>
#include <types.h>

// The SDK's null is a pointer: the library compares pointers with it unsigned (cmplw).
#ifndef __cplusplus
#undef NULL
#define NULL ((void*)0)
#endif

#ifdef __cplusplus
extern "C" {
#endif

// Text of the form <separator>key<separator>value.
int DWC_SetCommonKeyValueString(const char* key, const char* value, char* buffer, char separator);
int DWC_AddCommonKeyValueString(const char* key, const char* value, char* buffer, char separator);
// Returns the length of the value, or -1 if there is none or it does not fit into the size of the buffer. (The game
// does not check the size, although the text of a friend comes from the network.)
int DWC_GetCommonValueString(const char* key, char* value, u32 size, const char* buffer, char separator);

// Random number below max, or any number if max is 0.
u32 DWCi_GetMathRand32(u32 max);

u32 _StrLenW(const wchar_t* text);

#ifdef __cplusplus
}
#endif

#endif
