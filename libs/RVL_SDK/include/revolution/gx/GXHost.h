#ifndef RVL_SDK_GX_HOST_H
#define RVL_SDK_GX_HOST_H
/**
 * PC port: host names of the GX and VI symbols that Aurora also defines, but
 * with another signature, another object size or another behavior. The names
 * have C linkage, so without this the linker would silently bind the game to a
 * function with the wrong ABI.
 *
 * Every other GX function is called by its own name. TheNextStory_headless
 * defines the host names in src/tns/gfx_headless, TheNextStory in
 * src/tns/gfx_aurora; src/tns/gfx_common has what they share.
 */
#ifndef __MWERKS__

// Aurora's GXTexObj has 64 bytes and its GXTlutObj 40, against 32 and 12 here,
// where both are also embedded in game classes.
#define GXInitTexObj tns_GXInitTexObj
#define GXInitTexObjCI tns_GXInitTexObjCI
#define GXInitTexObjLOD tns_GXInitTexObjLOD
#define GXInitTexObjFilter tns_GXInitTexObjFilter
#define GXInitTexObjTlut tns_GXInitTexObjTlut
#define GXInitTexObjWrapMode tns_GXInitTexObjWrapMode
#define GXInitTexObjUserData tns_GXInitTexObjUserData
#define GXGetTexObjData tns_GXGetTexObjData
#define GXGetTexObjUserData tns_GXGetTexObjUserData
#define GXGetTexObjLODAll tns_GXGetTexObjLODAll
#define GXGetTexObjWidth tns_GXGetTexObjWidth
#define GXGetTexObjHeight tns_GXGetTexObjHeight
#define GXGetTexObjFmt tns_GXGetTexObjFmt
#define GXGetTexObjMipMap tns_GXGetTexObjMipMap
#define GXGetTexObjWrapS tns_GXGetTexObjWrapS
#define GXGetTexObjWrapT tns_GXGetTexObjWrapT
#define GXGetTexObjTlut tns_GXGetTexObjTlut
#define GXLoadTexObj tns_GXLoadTexObj
#define GXInitTlutObj tns_GXInitTlutObj
#define GXLoadTlut tns_GXLoadTlut
#define GXInvalidateTexAll tns_GXInvalidateTexAll

// Aurora: (attr, base, u32 size, stride, bool littleEndian)
#define GXSetArray tns_GXSetArray
// Aurora insists on GXEnd, which is optional on the Wii
#define GXBegin tns_GXBegin

// Aurora has neither pointers into the FIFO nor breakpoints, and ignores the draw
// sync tokens. atn::GraphicsDevice waits for all of them: src/tns/gfx_common/gx_fifo.cpp
#define GXInit tns_GXInit
#define GXInitFifoBase tns_GXInitFifoBase
#define GXSetCPUFifo tns_GXSetCPUFifo
#define GXSetGPFifo tns_GXSetGPFifo
#define GXGetCPUFifo tns_GXGetCPUFifo
#define GXGetGPFifo tns_GXGetGPFifo
#define GXSaveCPUFifo tns_GXSaveCPUFifo
#define GXGetFifoPtrs tns_GXGetFifoPtrs
#define GXGetGPStatus tns_GXGetGPStatus
#define GXEnableBreakPt tns_GXEnableBreakPt
#define GXDisableBreakPt tns_GXDisableBreakPt
#define GXSetDrawSync tns_GXSetDrawSync
#define GXReadDrawSync tns_GXReadDrawSync
// Aurora's callback comes from a thread of its own
#define GXSetDrawDone tns_GXSetDrawDone
#define GXDrawDone tns_GXDrawDone
#define GXSetDrawDoneCallback tns_GXSetDrawDoneCallback
// The VI implementation has to know about these
#define GXCopyDisp tns_GXCopyDisp

// Aurora: u16 result, and u8 parameters
#define GXGetNumXfbLines tns_GXGetNumXfbLines
#define GXDrawSphere tns_GXDrawSphere

// Aurora has these four render modes, two of them with other contents
#define GXNtsc480Int tns_GXNtsc480Int
#define GXNtsc480IntDf tns_GXNtsc480IntDf
#define GXPal528IntDf tns_GXPal528IntDf
#define GXMpal480IntDf tns_GXMpal480IntDf

// Aurora's VI has stubs under these names
#define VIInit tns_VIInit
#define VIConfigure tns_VIConfigure
#define VIConfigurePan tns_VIConfigurePan
#define VIFlush tns_VIFlush
#define VIGetTvFormat tns_VIGetTvFormat

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

// Append to the graphics FIFO. The values are in host byte order.
void tnsGXWrite8(u8 value);
void tnsGXWrite16(u16 value);
void tnsGXWrite32(u32 value);

#ifdef __cplusplus
}

/**
 * The write-gather pipe: an assignment to a member appends to the FIFO. There
 * is no member for pointers, because the FIFO takes 32-bit addresses.
 */
struct TnsWGPipe {
    struct Port8 {
        void operator=(int value) const { tnsGXWrite8(static_cast<u8>(value)); }
    };
    struct Port16 {
        void operator=(int value) const { tnsGXWrite16(static_cast<u16>(value)); }
    };
    struct Port32 {
        void operator=(u32 value) const { tnsGXWrite32(value); }
    };
    struct PortFloat {
        void operator=(f32 value) const {
            union {
                f32 number;
                u32 bits;
            } word;
            word.number = value;
            tnsGXWrite32(word.bits);
        }
    };

    Port8 c, uc;
    Port16 s, us;
    Port32 i, ui;
    PortFloat f;
};

static const TnsWGPipe WGPIPE = {};
#endif

#endif
#endif
