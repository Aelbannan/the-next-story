#pragma once
#ifndef THP_H
#define THP_H

#include <types.h>

// THP movie format of the Revolution SDK. Names as in the SDK; the layouts are checked with
// THPSimpleOpen and THPSimpleDecode.
enum { THP_COMP_VIDEO = 0, THP_COMP_AUDIO = 1, THP_COMP_NONE = 0xFF };

#define THP_VERSION 0x11000
#define THP_WORK_SIZE 0x1000

typedef struct THPHeader {
    char magic[4];              // +0x00: "THP\0"
    u32 version;                // +0x04
    u32 bufSize;                // +0x08: size of the largest frame
    u32 audioMaxSamples;        // +0x0C
    f32 frameRate;              // +0x10
    u32 numFrames;              // +0x14
    u32 firstFrameSize;         // +0x18
    u32 movieDataSize;          // +0x1C
    u32 compInfoDataOffsets;    // +0x20
    u32 offsetDataOffsets;      // +0x24
    u32 movieDataOffsets;       // +0x28
    u32 finalFrameDataOffsets;  // +0x2C
} THPHeader;

typedef struct THPFrameCompInfo {
    u32 numComponents;  // +0x00
    u8 frameComp[16];   // +0x04
} THPFrameCompInfo;

typedef struct THPVideoInfo {
    u32 xSize;      // +0x00
    u32 ySize;      // +0x04
    u32 videoType;  // +0x08
} THPVideoInfo;

typedef struct THPAudioInfo {
    u32 sndChannels;   // +0x00
    u32 sndFrequency;  // +0x04
    u32 sndNumSamples; // +0x08
    u32 sndNumTracks;  // +0x0C
} THPAudioInfo;

typedef struct THPFrameHeader {
    u32 frameSizeNext;      // +0x00
    u32 frameSizePrevious;  // +0x04
    u32 frameCompSize[1];   // +0x08: one entry for each component
} THPFrameHeader;

#ifdef __cplusplus
extern "C" {
#endif

BOOL THPInit(void);                                                             // 0x805E7480
s32 THPVideoDecode(u8* file, u8* tileY, u8* tileU, u8* tileV, u8* work);  // 0x805E4090
u32 THPAudioDecode(s16* audioBuffer, u8* audioFrame, s32 flag);                 // 0x805E7520

#ifdef __cplusplus
}
#endif

#endif  // THP_H
