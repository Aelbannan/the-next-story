#ifndef RVL_SDK_NAND_LOGGING_H
#define RVL_SDK_NAND_LOGGING_H
#include <types.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef void (*NANDLoggingCallback)(BOOL success, s32 error);

// Writes a line to /shared2/test2/nanderr.log. The callback gets the error if
// it is one that has a message for the player.
BOOL NANDLoggingAddMessageAsync(NANDLoggingCallback callback, s32 error,
                                const char* fmt, ...);

#ifdef __cplusplus
}
#endif
#endif
