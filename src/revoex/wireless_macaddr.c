// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "revoex/net_startup.h"

#include "ncdsystem.h"

// 0x80698A28
s32 NETGetWirelessMacAddress(u8* address) {
    return NCDiGetWirelessMacAddress(address);
}
