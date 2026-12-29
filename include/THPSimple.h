#pragma once
#ifndef THPSIMPLE_H
#define THPSIMPLE_H

#include "THP.h"

#include <revolution/GX.h>

// Simple THP player of the Revolution SDK samples, extended by a mono output. The names are those of the sample.
#ifdef __cplusplus
extern "C" {
#endif

BOOL THPSimpleInit(s32 audioSystem);      // 0x805B55AC
void THPSimpleQuit(void);                 // 0x805B56C4
BOOL THPSimpleOpen(const char* fileName);  // 0x805B5714
BOOL THPSimpleClose(void);                // 0x805B59C0
u32 THPSimpleCalcNeedMemory(void);        // 0x805B5A50
BOOL THPSimpleSetBuffer(u8* buffer);      // 0x805B5AD8
BOOL THPSimplePreLoad(s32 loop);          // 0x805B5E80
void THPSimpleAudioStart(void);           // 0x805B6008
void THPSimpleAudioStop(void);            // 0x805B601C
BOOL THPSimpleLoadStop(void);             // 0x805B6030
s32 THPSimpleDecode(s32 audioTrack);      // 0x805B6124
s32 THPSimpleDrawCurrentFrame(GXRenderModeObj* rmode, u32 x, u32 y, u32 polygonW, u32 polygonH);  // 0x805B6478
BOOL THPSimpleGetVideoInfo(THPVideoInfo* videoInfo);  // 0x805B68A4
BOOL THPSimpleGetAudioInfo(THPAudioInfo* audioInfo);  // 0x805B68EC
f32 THPSimpleGetFrameRate(void);                      // 0x805B6934
u32 THPSimpleGetTotalFrame(void);                     // 0x805B6958
BOOL THPSimpleSetVolume(s32 volume, s32 time);        // 0x805B6AE4
s32 THPSimpleGetVolume(void);                         // 0x805B6C10
void THPSimpleSetOutputMode(u32 mode);                // 0x805B6C48: 0 mono, 1 stereo; the name is descriptive

#ifdef __cplusplus
}
#endif

#endif  // THPSIMPLE_H
