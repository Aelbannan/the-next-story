// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "revoex/net_startup.h"

const char* NETRexPPCVersionPrintableString = "<< REX-PPC 2.4.255.0 (RevoEX-2.4) REL 090609111526 >>";

// 0x80698A20
const char* NETGetRexPPCVersionPrintable(void) {
    return NETRexPPCVersionPrintableString;
}
