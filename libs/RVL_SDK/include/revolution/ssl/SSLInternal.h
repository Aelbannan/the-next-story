#ifndef RVL_SDK_SSL_INTERNAL_H
#define RVL_SDK_SSL_INTERNAL_H
#include <types.h>

#include <revolution/OS.h>
#ifdef __cplusplus
extern "C" {
#endif

// Mutex of the certificate buffers: init, lock and unlock
void SSL_InitMutex(OSMutex* mutex);
void SSL_LockMutex(OSMutex* mutex);
void SSL_UnlockMutex(OSMutex* mutex);

#ifdef __cplusplus
}
#endif
#endif
