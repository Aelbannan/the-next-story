// Checks aurora_abi.hpp against the game's SDK headers.

// First: the SDK headers would include it inside extern "C"
#include <types.h>

#include <revolution/GX.h>
#include <revolution/KPAD.h>
#include <revolution/WPAD.h>

#include "aurora_abi.hpp"

TNS_CHECK_SHARED_ABI();
static_assert(sizeof(GXTexObj) == 32 && sizeof(GXTlutObj) == 12 && sizeof(KPADStatus) == 240);
