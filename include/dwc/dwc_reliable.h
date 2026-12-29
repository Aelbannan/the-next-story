// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
// Queue of reliable messages that GT2 could not take at once.
#ifndef DWC_RELIABLE_H
#define DWC_RELIABLE_H

#include "gt2.h"
#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef GT2Result (*DWCReliableSendCallback)(GT2Connection connection, const GT2Byte* message, int size,
                                             GT2Bool reliable);

void DWCi_InitReliableQueue(void); // init
void DWCi_CleanupReliableQueue(void); // clear
BOOL DWCi_IsReliableQueueFree(void); // TRUE if there is room for more

// Send what is queued. TRUE if the queue is empty afterwards.
BOOL DWCi_ProcessReliableQueue(void);
BOOL DWCi_ProcessReliableQueueEx(DWCReliableSendCallback sendCallback);

// Adds a message. FALSE if there is no memory or no room for it.
BOOL DWCi_InsertReliableQueue(GT2Connection connection, const void* data, int size);

#ifdef __cplusplus
}
#endif

#endif
