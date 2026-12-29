// The friend code of the console. The name of the file is descriptive.
#ifndef REVOEX_NWC24_USER_ID_H
#define REVOEX_NWC24_USER_ID_H

#include <revolution/NWC24.h>

#ifdef __cplusplus
extern "C" {
#endif

NWC24Err NWC24GetMyUserId(u64* userId);
NWC24Err NWC24iCheckUserIdCRC(u64 userId);

#ifdef __cplusplus
}
#endif

#endif
