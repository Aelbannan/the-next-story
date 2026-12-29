#pragma once

// Sizes and offsets of the structs that the game passes to Aurora by pointer.
// Aurora declares them again under the same names, so no source file can include
// both SDKs: aurora_abi_rvl.cpp checks these numbers against libs/RVL_SDK and
// aurora_host.cpp against extern/aurora.
//
// GXTexObj (32 against 64 bytes), GXTlutObj (12 against 40) and KPADStatus (240
// against 132) differ. The bridges convert them.

#include <cstddef>

#define TNS_CHECK_SHARED_ABI()                                                                  \
    static_assert(sizeof(GXColor) == 4 && sizeof(GXColorS10) == 8);                                \
    static_assert(sizeof(GXLightObj) == 64);                                                       \
    static_assert(sizeof(GXFifoObj) == 128);                                                       \
    static_assert(sizeof(GXTexRegion) == 16 && sizeof(GXTlutRegion) == 16);                        \
    static_assert(sizeof(GXFogAdjTable) == 20);                                                    \
    static_assert(sizeof(GXVtxDescList) == 8 && sizeof(GXVtxAttrFmtList) == 16);                   \
    static_assert(sizeof(GXRenderModeObj) == 60);                                                  \
    static_assert(offsetof(GXRenderModeObj, fbWidth) == 0x4);                                      \
    static_assert(offsetof(GXRenderModeObj, viHeight) == 0x10);                                    \
    static_assert(offsetof(GXRenderModeObj, xFBmode) == 0x14);                                     \
    static_assert(offsetof(GXRenderModeObj, sample_pattern) == 0x1A);                              \
    static_assert(offsetof(GXRenderModeObj, vfilter) == 0x32);                                     \
    static_assert(sizeof(WPADInfo) == 24 && offsetof(WPADInfo, battery) == 0x14);                  \
    static_assert(sizeof(WPADStatus) == 42 && sizeof(WPADCLStatus) == 54);                         \
    /* KPADStatus: Aurora's is a prefix of the game's */                                           \
    static_assert(offsetof(KPADStatus, acc) == 0xC && offsetof(KPADStatus, pos) == 0x20);          \
    static_assert(offsetof(KPADStatus, acc_vertical) == 0x54);                                     \
    static_assert(offsetof(KPADStatus, dev_type) == 0x5C);                                         \
    static_assert(offsetof(KPADStatus, data_format) == 0x5F);                                      \
    static_assert(offsetof(KPADStatus, ex_status) == 0x60);                                        \
    static_assert(offsetof(KPADStatus, ex_status.cl.lstick) == 0x6C);                              \
    static_assert(offsetof(KPADStatus, ex_status.cl.rtrigger) == 0x80)
