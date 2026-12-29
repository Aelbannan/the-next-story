#ifndef RVL_SDK_NAND_ERROR_MESSAGE_H
#define RVL_SDK_NAND_ERROR_MESSAGE_H
#include <types.h>
#ifdef __cplusplus
extern "C" {
#endif

// Returns whether the messages were on before
BOOL NANDSetAutoErrorMessaging(BOOL enabled);
void __NANDPrintErrorMessage(s32 result);

#ifdef __cplusplus
}
#endif
#endif
