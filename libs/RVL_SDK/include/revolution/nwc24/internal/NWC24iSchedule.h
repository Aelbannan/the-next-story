#ifndef RVL_SDK_NWC24_INTERNAL_SCHEDULE_H
#define RVL_SDK_NWC24_INTERNAL_SCHEDULE_H
#include <types.h>

#include <revolution/NWC24/NWC24Types.h>
#ifdef __cplusplus
extern "C" {
#endif

#define NWC24i_SCHEDULER_DEVICE "/dev/net/kd/request"

NWC24Err NWC24iRequestGenerateUserId(u64* pId, u32* arg1);
NWC24Err NWC24iTrySuspendForOpenLib(void);
NWC24Err NWC24iResumeForCloseLib(void);
NWC24Err NWC24iSetScriptMode(u32 mode);
NWC24Err NWC24iStartupSocket(NWC24Err* pExResult);
NWC24Err NWC24iCleanupSocket(NWC24Err* pExResult);
NWC24Err NWC24iLockSocket(void);
NWC24Err NWC24iUnlockSocket(void);

#ifdef __cplusplus
}
#endif
#endif
