// Start of the network and the hardware address. The name of the file is descriptive.
#ifndef REVOEX_NET_STARTUP_H
#define REVOEX_NET_STARTUP_H

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

s32 NETiGetConnectionTypeFromConfigList(u32 wired, u32 wireless, u32 usbap);
s32 NETGetStartupErrorCode(s32 error);
extern const char* NETRexPPCVersionPrintableString;
const char* NETGetRexPPCVersionPrintable(void);
s32 NETGetWirelessMacAddress(u8* address);  // copies the 6 bytes of the address

#ifdef __cplusplus
}
#endif

#endif
