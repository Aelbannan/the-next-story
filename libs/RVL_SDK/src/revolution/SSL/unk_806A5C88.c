#include <revolution/ssl/SSLInternal.h>

// 0x806A5C88
void SSL_InitMutex(OSMutex* mutex) {
    OSInitMutex(mutex);
}

// 0x806A5C8C
void SSL_LockMutex(OSMutex* mutex) {
    OSLockMutex(mutex);
}

// 0x806A5C90
void SSL_UnlockMutex(OSMutex* mutex) {
    OSUnlockMutex(mutex);
}
