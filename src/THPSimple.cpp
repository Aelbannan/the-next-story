// Follows the public decompilation yannicksuter/mscharged-decomp (CC0).
#include "THPSimple.h"

#include "THPDraw.h"
#include "tns/endian.hpp"

#include <revolution/AI.h>
#include <revolution/DVD.h>
#include <revolution/OS.h>
#include <macros.h>
#include <stddef.h>
#include <string.h>

#define READ_BUFFER_NUM 10
#define AUDIO_BUFFER_NUM 3
#define SOUND_BUFFER_SIZE 0x180  // bytes for 3 ms at 32 kHz

// The volatile member follows the public decompilation of the European version (TheSoraHD/TheLastStoryDecomp, CC0).
typedef struct {
    u8* ptr;                // +0x00
    s32 frameNumber;        // +0x04
    volatile BOOL isValid;  // +0x08, set in the DVD callback: the game moves no load across its stores (0x805B60B8)
} THPReadBuffer;

typedef struct {
    u8* ytexture;     // +0x00
    u8* utexture;     // +0x04
    u8* vtexture;     // +0x08
    s32 frameNumber;  // +0x0C
} THPTextureSet;

typedef struct {
    s16* buffer;      // +0x00
    s16* curPtr;      // +0x04
    u32 validSample;  // +0x08
} THPAudioBuffer;

typedef struct {
    DVDFileInfo fileInfo;                          // +0x000
    THPHeader thpHeader;                           // +0x03C
    THPFrameCompInfo compInfo;                     // +0x06C
    THPVideoInfo videoInfo;                        // +0x080
    THPAudioInfo audioInfo;                        // +0x08C
    u8* thpWork;                                   // +0x09C
    BOOL open;                                     // +0x0A0
    u8 preFetchState;                              // +0x0A4
    u8 audioState;                                 // +0x0A5
    u8 loop;                                       // +0x0A6
    u8 audioExist;                                 // +0x0A7
    s32 curOffset;                                 // +0x0A8
    s32 dvdError;                                  // +0x0AC
    s32 readProgress;                              // +0x0B0
    s32 nextDecodeIndex;                           // +0x0B4
    s32 readIndex;                                 // +0x0B8
    s32 readSize;                                  // +0x0BC
    s32 totalReadFrame;                            // +0x0C0
    f32 curVolume;                                 // +0x0C4
    f32 targetVolume;                              // +0x0C8
    f32 deltaVolume;                               // +0x0CC
    s32 rampCount;                                 // +0x0D0
    THPReadBuffer readBuffer[READ_BUFFER_NUM];     // +0x0D4
    THPTextureSet textureSet;                      // +0x14C
    THPAudioBuffer audioBuffer[AUDIO_BUFFER_NUM];  // +0x15C
    s32 audioDecodeIndex;                          // +0x180
    s32 audioOutputIndex;                          // +0x184
    s32 outputMode;                                // +0x188: 0 mono, 1 stereo
} THPSimpleControl;

static void THPAudioMixCallback(void);

static THPSimpleControl SimpleControl;
ALIGN(32) static u8 WorkBuffer[64];
ALIGN(32) static s16 SoundBuffer[2][SOUND_BUFFER_SIZE / 2];

static BOOL Initialized;
static s32 SoundBufferIndex;
static AIDMACallback OldAIDCallback;
static s16* LastAudioBuffer;
static s16* CurAudioBuffer;
static s32 AudioSystem;

static u16 VolumeTable[] = {
    0, 2, 8, 18, 32, 50, 73, 99, 130, 164, 203, 245,
    292, 343, 398, 457, 520, 587, 658, 733, 812, 895, 983, 1074,
    1170, 1269, 1373, 1481, 1592, 1708, 1828, 1952, 2080, 2212, 2348, 2488,
    2632, 2781, 2933, 3090, 3250, 3415, 3583, 3756, 3933, 4114, 4298, 4487,
    4680, 4877, 5079, 5284, 5493, 5706, 5924, 6145, 6371, 6600, 6834, 7072,
    7313, 7559, 7809, 8063, 8321, 8583, 8849, 9119, 9394, 9672, 9954, 10241,
    10531, 10826, 11125, 11427, 11734, 12045, 12360, 12679, 13002, 13329, 13660, 13995,
    14335, 14678, 15025, 15377, 15732, 16092, 16456, 16823, 17195, 17571, 17951, 18335,
    18723, 19115, 19511, 19911, 20316, 20724, 21136, 21553, 21974, 22398, 22827, 23260,
    23696, 24137, 24582, 25031, 25484, 25941, 26402, 26868, 27337, 27810, 28288, 28769,
    29255, 29744, 30238, 30736, 31238, 31744, 32254, 32768,
};

BOOL THPSimpleInit(s32 audioSystem) {
    memset(&SimpleControl, 0, sizeof(SimpleControl));
    SimpleControl.outputMode = 1;

    if (!THPInit()) {
        return FALSE;
    }

    BOOL enabled = OSDisableInterrupts();

    AudioSystem = audioSystem;
    SoundBufferIndex = 0;
    LastAudioBuffer = NULL;
    CurAudioBuffer = NULL;

    OldAIDCallback = AIRegisterDMACallback(THPAudioMixCallback);
    if (OldAIDCallback == NULL && AudioSystem != 0) {
        AIRegisterDMACallback(NULL);
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    OSRestoreInterrupts(enabled);

    if (AudioSystem == 0) {
        memset(SoundBuffer, 0, sizeof(SoundBuffer));
        DCFlushRange(SoundBuffer, sizeof(SoundBuffer));
        AIInitDMA(SoundBuffer[SoundBufferIndex], SOUND_BUFFER_SIZE);
        AIStartDMA();
    }

    Initialized = TRUE;
    return TRUE;
}

void THPSimpleQuit(void) {
    BOOL enabled = OSDisableInterrupts();
    if (OldAIDCallback != NULL) {
        AIRegisterDMACallback(OldAIDCallback);
    }
    OSRestoreInterrupts(enabled);
    Initialized = FALSE;
}

BOOL THPSimpleOpen(const char* fileName) {
    if (!Initialized) {
        return FALSE;
    }
    BOOL enabled = OSDisableInterrupts();
    BOOL isOpen = SimpleControl.open;
    OSRestoreInterrupts(enabled);
    if (isOpen) {
        return FALSE;
    }

    memset(&SimpleControl.videoInfo, 0, sizeof(THPVideoInfo));
    memset(&SimpleControl.audioInfo, 0, sizeof(THPAudioInfo));

    if (!DVDOpen(fileName, &SimpleControl.fileInfo)) {
        return FALSE;
    }

    if (DVDReadPrio(&SimpleControl.fileInfo, WorkBuffer, 64, 0, 2) < 0) {
        DVDClose(&SimpleControl.fileInfo);
        return FALSE;
    }

    memcpy(&SimpleControl.thpHeader, WorkBuffer, sizeof(THPHeader));
    // Every number of the file is big-endian; the magic is the only text.
    tns::be_swap_in_place<u32>(&SimpleControl.thpHeader.version,
                               (sizeof(THPHeader) - offsetof(THPHeader, version)) / sizeof(u32));

    if (strcmp(SimpleControl.thpHeader.magic, "THP") != 0) {
        DVDClose(&SimpleControl.fileInfo);
        return FALSE;
    }

    if (SimpleControl.thpHeader.version != THP_VERSION) {
        DVDClose(&SimpleControl.fileInfo);
        return FALSE;
    }

    s32 offset = SimpleControl.thpHeader.compInfoDataOffsets;
    if (DVDReadPrio(&SimpleControl.fileInfo, WorkBuffer, 32, offset, 2) < 0) {
        DVDClose(&SimpleControl.fileInfo);
        return FALSE;
    }

    memcpy(&SimpleControl.compInfo, WorkBuffer, sizeof(THPFrameCompInfo));
    tns::be_swap_in_place<u32>(&SimpleControl.compInfo.numComponents);
    offset += sizeof(THPFrameCompInfo);
    if (SimpleControl.compInfo.numComponents > ARRAY_SIZE(SimpleControl.compInfo.frameComp)) {
        DVDClose(&SimpleControl.fileInfo);
        return FALSE;
    }

    SimpleControl.audioExist = FALSE;

    for (u32 i = 0; i < SimpleControl.compInfo.numComponents; i++) {
        switch (SimpleControl.compInfo.frameComp[i]) {
        case THP_COMP_VIDEO:
            if (DVDReadPrio(&SimpleControl.fileInfo, WorkBuffer, 32, offset, 2) < 0) {
                DVDClose(&SimpleControl.fileInfo);
                return FALSE;
            }
            memcpy(&SimpleControl.videoInfo, WorkBuffer, sizeof(THPVideoInfo));
            tns::be_swap_in_place<u32>(&SimpleControl.videoInfo, sizeof(THPVideoInfo) / sizeof(u32));
            offset += sizeof(THPVideoInfo);
            break;
        case THP_COMP_AUDIO:
            if (DVDReadPrio(&SimpleControl.fileInfo, WorkBuffer, 32, offset, 2) < 0) {
                DVDClose(&SimpleControl.fileInfo);
                return FALSE;
            }
            memcpy(&SimpleControl.audioInfo, WorkBuffer, sizeof(THPAudioInfo));
            tns::be_swap_in_place<u32>(&SimpleControl.audioInfo, sizeof(THPAudioInfo) / sizeof(u32));
            SimpleControl.audioExist = TRUE;
            offset += sizeof(THPAudioInfo);
            break;
        default:
            return FALSE;
        }
    }

    // Under the lock, as the sound comes from another thread, which looks at these once the movie is open.
    enabled = OSDisableInterrupts();
    SimpleControl.curOffset = SimpleControl.thpHeader.movieDataOffsets;
    SimpleControl.readSize = SimpleControl.thpHeader.firstFrameSize;
    SimpleControl.readIndex = 0;
    SimpleControl.totalReadFrame = 0;
    SimpleControl.dvdError = FALSE;
    SimpleControl.textureSet.frameNumber = -1;
    SimpleControl.nextDecodeIndex = 0;
    SimpleControl.audioDecodeIndex = 0;
    SimpleControl.audioOutputIndex = 0;
    SimpleControl.preFetchState = FALSE;
    SimpleControl.audioState = 0;
    SimpleControl.loop = FALSE;
    SimpleControl.open = TRUE;
    SimpleControl.curVolume = 127.0f;
    SimpleControl.targetVolume = SimpleControl.curVolume;
    SimpleControl.rampCount = 0;
    OSRestoreInterrupts(enabled);

    return TRUE;
}

BOOL THPSimpleClose(void) {
    if (SimpleControl.open && SimpleControl.preFetchState == FALSE) {
        if (SimpleControl.audioExist) {
            if (SimpleControl.audioState == 1) {
                return FALSE;
            }
        } else {
            SimpleControl.audioState = 0;
        }

        BOOL enabled = OSDisableInterrupts();
        BOOL inProgress = SimpleControl.readProgress;
        if (!inProgress) {
            SimpleControl.open = FALSE;
        }
        OSRestoreInterrupts(enabled);
        if (!inProgress) {
            DVDClose(&SimpleControl.fileInfo);
            return TRUE;
        }
    }
    return FALSE;
}

u32 THPSimpleCalcNeedMemory(void) {
    if (SimpleControl.open) {
        u32 size = ROUND_UP(SimpleControl.thpHeader.bufSize, 32) * READ_BUFFER_NUM;
        size += ROUND_UP(SimpleControl.videoInfo.xSize * SimpleControl.videoInfo.ySize, 32);
        size += ROUND_UP(SimpleControl.videoInfo.xSize * SimpleControl.videoInfo.ySize / 4, 32);
        size += ROUND_UP(SimpleControl.videoInfo.xSize * SimpleControl.videoInfo.ySize / 4, 32);
        if (SimpleControl.audioExist) {
            size += ROUND_UP(SimpleControl.thpHeader.audioMaxSamples * 4, 32) * AUDIO_BUFFER_NUM;
        }
        return size + THP_WORK_SIZE;
    }
    return 0;
}

BOOL THPSimpleSetBuffer(u8* buffer) {
    s32 i;

    if (SimpleControl.open && SimpleControl.preFetchState == FALSE) {
        if (SimpleControl.audioState == 1) {
            return FALSE;
        }

        u8* ptr = buffer;
        u32 ySize = ROUND_UP(SimpleControl.videoInfo.xSize * SimpleControl.videoInfo.ySize, 32);
        u32 uvSize = ROUND_UP(SimpleControl.videoInfo.xSize * SimpleControl.videoInfo.ySize / 4, 32);

        SimpleControl.textureSet.ytexture = ptr;
        DCInvalidateRange(ptr, ySize);
        ptr += ySize;
        SimpleControl.textureSet.utexture = ptr;
        DCInvalidateRange(ptr, uvSize);
        ptr += uvSize;
        SimpleControl.textureSet.vtexture = ptr;
        DCInvalidateRange(ptr, uvSize);
        ptr += uvSize;

        for (i = 0; i < READ_BUFFER_NUM; i++) {
            SimpleControl.readBuffer[i].ptr = ptr;
            ptr += ROUND_UP(SimpleControl.thpHeader.bufSize, 32);
            SimpleControl.readBuffer[i].isValid = FALSE;
        }

        if (SimpleControl.audioExist) {
            for (i = 0; i < AUDIO_BUFFER_NUM; i++) {
                SimpleControl.audioBuffer[i].buffer = (s16*)ptr;
                SimpleControl.audioBuffer[i].curPtr = (s16*)ptr;
                SimpleControl.audioBuffer[i].validSample = 0;
                ptr += ROUND_UP(SimpleControl.thpHeader.audioMaxSamples * 4, 32);
            }
        }

        SimpleControl.thpWork = ptr;
    }
    return TRUE;
}

static void ReadFrameAsync(void);

// The size of a frame comes from the file: from its header or from the frame before.
static BOOL IsReadSizeValid(void) {
    return SimpleControl.readSize > 0 && (u32)SimpleControl.readSize <= SimpleControl.thpHeader.bufSize;
}

static void __THPSimpleDVDCallback(s32 result, DVDFileInfo* fileInfo) {
    if (result == DVD_RESULT_FATAL_ERROR) {
        SimpleControl.dvdError = TRUE;
        return;
    }
    if (result == DVD_RESULT_CANCELED) {
        return;
    }

    SimpleControl.readProgress = FALSE;
    SimpleControl.readBuffer[SimpleControl.readIndex].frameNumber = SimpleControl.totalReadFrame;
    SimpleControl.totalReadFrame++;
    SimpleControl.readBuffer[SimpleControl.readIndex].isValid = TRUE;
    SimpleControl.curOffset += SimpleControl.readSize;
    SimpleControl.readSize = tns::be_load<s32>(SimpleControl.readBuffer[SimpleControl.readIndex].ptr);
    SimpleControl.readIndex = SimpleControl.readIndex + 1 >= READ_BUFFER_NUM ? 0 : SimpleControl.readIndex + 1;

    if (!SimpleControl.readBuffer[SimpleControl.readIndex].isValid && !SimpleControl.dvdError &&
        SimpleControl.preFetchState == TRUE) {
        ReadFrameAsync();
    }
}

static void ReadFrameAsync(void) {
    if (SimpleControl.totalReadFrame > SimpleControl.thpHeader.numFrames - 1) {
        if (SimpleControl.loop != TRUE) {
            return;
        }
        SimpleControl.totalReadFrame = 0;
        SimpleControl.curOffset = SimpleControl.thpHeader.movieDataOffsets;
        SimpleControl.readSize = SimpleControl.thpHeader.firstFrameSize;
    }

    if (!IsReadSizeValid()) {
        SimpleControl.dvdError = TRUE;
        return;
    }

    SimpleControl.readProgress = TRUE;
    if (DVDReadAsyncPrio(&SimpleControl.fileInfo, SimpleControl.readBuffer[SimpleControl.readIndex].ptr,
                         SimpleControl.readSize, SimpleControl.curOffset, __THPSimpleDVDCallback, 2) != TRUE) {
        SimpleControl.readProgress = FALSE;
        SimpleControl.dvdError = TRUE;
    }
}

BOOL THPSimplePreLoad(s32 loop) {
    if (SimpleControl.open && SimpleControl.preFetchState == FALSE) {
        u32 i;
        u32 readNum = READ_BUFFER_NUM;
        if (!loop && SimpleControl.thpHeader.numFrames < READ_BUFFER_NUM) {
            readNum = SimpleControl.thpHeader.numFrames;
        }

        for (i = 0; i < readNum; i++) {
            if (!IsReadSizeValid() ||
                DVDReadPrio(&SimpleControl.fileInfo, SimpleControl.readBuffer[SimpleControl.readIndex].ptr,
                            SimpleControl.readSize, SimpleControl.curOffset, 2) < 0) {
                SimpleControl.dvdError = TRUE;
                return FALSE;
            }

            SimpleControl.curOffset += SimpleControl.readSize;
            SimpleControl.readSize = tns::be_load<s32>(SimpleControl.readBuffer[SimpleControl.readIndex].ptr);
            SimpleControl.readBuffer[SimpleControl.readIndex].isValid = TRUE;
            SimpleControl.readBuffer[SimpleControl.readIndex].frameNumber = SimpleControl.totalReadFrame;
            SimpleControl.readIndex = SimpleControl.readIndex + 1 >= READ_BUFFER_NUM ? 0 : SimpleControl.readIndex + 1;
            SimpleControl.totalReadFrame++;

            if (SimpleControl.totalReadFrame > SimpleControl.thpHeader.numFrames - 1 && SimpleControl.loop == TRUE) {
                SimpleControl.totalReadFrame = 0;
                SimpleControl.curOffset = SimpleControl.thpHeader.movieDataOffsets;
                SimpleControl.readSize = SimpleControl.thpHeader.firstFrameSize;
            }
        }

        SimpleControl.loop = loop;
        SimpleControl.preFetchState = TRUE;
        return TRUE;
    }
    return FALSE;
}

void THPSimpleAudioStart(void) {
    BOOL enabled = OSDisableInterrupts();
    SimpleControl.audioState = 1;
    OSRestoreInterrupts(enabled);
}

void THPSimpleAudioStop(void) {
    // The sound comes from another thread here, not from an interrupt: after this, it does not use the buffers any more.
    BOOL enabled = OSDisableInterrupts();
    SimpleControl.audioState = 0;
    OSRestoreInterrupts(enabled);
}

BOOL THPSimpleLoadStop(void) {
    s32 i;

    if (SimpleControl.open && SimpleControl.audioState == 0) {
        // The callback of the read runs on another thread here. From now on it starts no other read, and DVDCancel
        // returns after it.
        BOOL enabled = OSDisableInterrupts();
        SimpleControl.preFetchState = FALSE;
        BOOL inProgress = SimpleControl.readProgress;
        OSRestoreInterrupts(enabled);
        if (inProgress) {
            DVDCancel(&SimpleControl.fileInfo.cb);
        }

        enabled = OSDisableInterrupts();
        SimpleControl.readProgress = FALSE;
        for (i = 0; i < READ_BUFFER_NUM; i++) {
            SimpleControl.readBuffer[i].isValid = FALSE;
        }
        for (i = 0; i < AUDIO_BUFFER_NUM; i++) {
            SimpleControl.audioBuffer[i].validSample = 0;
        }

        SimpleControl.textureSet.frameNumber = -1;
        SimpleControl.curOffset = SimpleControl.thpHeader.movieDataOffsets;
        SimpleControl.readSize = SimpleControl.thpHeader.firstFrameSize;
        SimpleControl.readIndex = 0;
        SimpleControl.totalReadFrame = 0;
        SimpleControl.dvdError = FALSE;
        SimpleControl.nextDecodeIndex = 0;
        SimpleControl.audioDecodeIndex = 0;
        SimpleControl.audioOutputIndex = 0;
        SimpleControl.curVolume = SimpleControl.targetVolume;
        SimpleControl.rampCount = 0;
        OSRestoreInterrupts(enabled);
        return TRUE;
    }
    return FALSE;
}

static BOOL VideoDecode(u8* videoFrame) {
    if (THPVideoDecode(videoFrame, SimpleControl.textureSet.ytexture, SimpleControl.textureSet.utexture,
                       SimpleControl.textureSet.vtexture, SimpleControl.thpWork) == 0) {
        SimpleControl.textureSet.frameNumber = SimpleControl.readBuffer[SimpleControl.nextDecodeIndex].frameNumber;
        return TRUE;
    }
    return FALSE;
}

static inline void CheckPrefetch(void) {
    BOOL enabled = OSDisableInterrupts();
    if (!SimpleControl.readBuffer[SimpleControl.readIndex].isValid && !SimpleControl.readProgress &&
        !SimpleControl.dvdError && SimpleControl.preFetchState == TRUE) {
        ReadFrameAsync();
    }
    OSRestoreInterrupts(enabled);
}

s32 THPSimpleDecode(s32 audioTrack) {
    u32 i;
    u8* compDataPtr;
    tns::be_u32* compSizePtr;
    u32 sample;
    BOOL enabled;

    // Under the lock, as another thread reads the file: what it wrote before isValid is then here, too.
    enabled = OSDisableInterrupts();
    BOOL isValid = SimpleControl.readBuffer[SimpleControl.nextDecodeIndex].isValid;
    OSRestoreInterrupts(enabled);
    if (isValid) {
        compSizePtr = (tns::be_u32*)(SimpleControl.readBuffer[SimpleControl.nextDecodeIndex].ptr + 8);
        compDataPtr =
            SimpleControl.readBuffer[SimpleControl.nextDecodeIndex].ptr + SimpleControl.compInfo.numComponents * 4 + 8;

        if (SimpleControl.audioExist) {
            if (audioTrack < 0 || audioTrack >= SimpleControl.audioInfo.sndNumTracks) {
                return 4;
            }

            enabled = OSDisableInterrupts();
            sample = SimpleControl.audioBuffer[SimpleControl.audioDecodeIndex].validSample;
            OSRestoreInterrupts(enabled);
            if (sample == 0) {
                for (i = 0; i < SimpleControl.compInfo.numComponents; i++) {
                    switch (SimpleControl.compInfo.frameComp[i]) {
                    case THP_COMP_VIDEO:
                        if (!VideoDecode(compDataPtr)) {
                            return 1;
                        }
                        break;
                    case THP_COMP_AUDIO:
                        sample = THPAudioDecode(SimpleControl.audioBuffer[SimpleControl.audioDecodeIndex].buffer,
                                                    compDataPtr + *compSizePtr * audioTrack, 0);
                        enabled = OSDisableInterrupts();
                        SimpleControl.audioBuffer[SimpleControl.audioDecodeIndex].validSample = sample;
                        SimpleControl.audioBuffer[SimpleControl.audioDecodeIndex].curPtr =
                            SimpleControl.audioBuffer[SimpleControl.audioDecodeIndex].buffer;
                        OSRestoreInterrupts(enabled);
                        SimpleControl.audioDecodeIndex++;
                        if (SimpleControl.audioDecodeIndex >= AUDIO_BUFFER_NUM) {
                            SimpleControl.audioDecodeIndex = 0;
                        }
                        break;
                    }
                    compDataPtr += *compSizePtr;
                    compSizePtr++;
                }
            } else {
                return 3;
            }
        } else {
            for (i = 0; i < SimpleControl.compInfo.numComponents; i++) {
                switch (SimpleControl.compInfo.frameComp[i]) {
                case THP_COMP_VIDEO:
                    if (!VideoDecode(compDataPtr)) {
                        return 1;
                    }
                    break;
                }
                compDataPtr += *compSizePtr;
                compSizePtr++;
            }
        }

        enabled = OSDisableInterrupts();
        SimpleControl.readBuffer[SimpleControl.nextDecodeIndex].isValid = FALSE;
        OSRestoreInterrupts(enabled);
        SimpleControl.nextDecodeIndex = SimpleControl.nextDecodeIndex + 1 >= READ_BUFFER_NUM ? 0
            : SimpleControl.nextDecodeIndex + 1;

        CheckPrefetch();
        return 0;
    }
    return 2;
}

s32 THPSimpleDrawCurrentFrame(GXRenderModeObj* rmode, u32 x, u32 y, u32 polygonW, u32 polygonH) {
    if (SimpleControl.textureSet.frameNumber >= 0) {
        THPGXYuv2RgbSetup(rmode);
        THPGXYuv2RgbDraw(SimpleControl.textureSet.ytexture, SimpleControl.textureSet.utexture,
                         SimpleControl.textureSet.vtexture, x, y, SimpleControl.videoInfo.xSize,
                         SimpleControl.videoInfo.ySize, polygonW, polygonH);
        THPGXRestore();
        return SimpleControl.textureSet.frameNumber;
    }
    return -1;
}

static void MixAudio(s16* destination, s16* source, u32 sample) {
    u32 sampleNum;
    u32 requestSample;
    s32 left;
    s32 right;
    s16* dst;
    s16* libsrc;
    s16* thpsrc;
    u16 attenuation;
    u32 i;

    if (source != NULL) {
        if (SimpleControl.open && SimpleControl.audioState == 1 && SimpleControl.audioExist) {
            requestSample = sample;
            dst = destination;
            libsrc = source;

            while (TRUE) {
                if (SimpleControl.audioBuffer[SimpleControl.audioOutputIndex].validSample != 0) {
                    if (SimpleControl.audioBuffer[SimpleControl.audioOutputIndex].validSample >= requestSample) {
                        sampleNum = requestSample;
                    } else {
                        sampleNum = SimpleControl.audioBuffer[SimpleControl.audioOutputIndex].validSample;
                    }

                    thpsrc = SimpleControl.audioBuffer[SimpleControl.audioOutputIndex].curPtr;

                    for (i = 0; i < sampleNum; i++) {
                        if (SimpleControl.rampCount) {
                            SimpleControl.rampCount--;
                            SimpleControl.curVolume += SimpleControl.deltaVolume;
                        } else {
                            SimpleControl.curVolume = SimpleControl.targetVolume;
                        }

                        attenuation = VolumeTable[(s32)SimpleControl.curVolume];

                        left = (attenuation * *thpsrc++) >> 15;
                        right = (attenuation * *thpsrc++) >> 15;
                        if (SimpleControl.outputMode == 0) {
                            left += right;
                            left++;
                            left >>= 1;
                            right = left;
                        }

                        left += *libsrc++;
                        if (left < -32768) {
                            left = -32768;
                        } else if (left > 32767) {
                            left = 32767;
                        }
                        *dst++ = left;

                        right += *libsrc++;
                        if (right < -32768) {
                            right = -32768;
                        } else if (right > 32767) {
                            right = 32767;
                        }
                        *dst++ = right;
                    }

                    requestSample -= sampleNum;
                    SimpleControl.audioBuffer[SimpleControl.audioOutputIndex].validSample -= sampleNum;
                    SimpleControl.audioBuffer[SimpleControl.audioOutputIndex].curPtr = thpsrc;

                    if (SimpleControl.audioBuffer[SimpleControl.audioOutputIndex].validSample == 0) {
                        SimpleControl.audioOutputIndex++;
                        if (SimpleControl.audioOutputIndex >= AUDIO_BUFFER_NUM) {
                            SimpleControl.audioOutputIndex = 0;
                        }
                    }

                    if (!requestSample) {
                        break;
                    }
                } else {
                    memcpy(dst, libsrc, requestSample << 2);
                    break;
                }
            }
        } else {
            memcpy(destination, source, sample << 2);
        }
    } else {
        if (SimpleControl.open && SimpleControl.audioState == 1 && SimpleControl.audioExist) {
            requestSample = sample;
            dst = destination;

            while (TRUE) {
                if (SimpleControl.audioBuffer[SimpleControl.audioOutputIndex].validSample != 0) {
                    if (SimpleControl.audioBuffer[SimpleControl.audioOutputIndex].validSample >= requestSample) {
                        sampleNum = requestSample;
                    } else {
                        sampleNum = SimpleControl.audioBuffer[SimpleControl.audioOutputIndex].validSample;
                    }

                    thpsrc = SimpleControl.audioBuffer[SimpleControl.audioOutputIndex].curPtr;

                    for (i = 0; i < sampleNum; i++) {
                        if (SimpleControl.rampCount) {
                            SimpleControl.rampCount--;
                            SimpleControl.curVolume += SimpleControl.deltaVolume;
                        } else {
                            SimpleControl.curVolume = SimpleControl.targetVolume;
                        }

                        attenuation = VolumeTable[(s32)SimpleControl.curVolume];

                        left = (attenuation * *thpsrc++) >> 15;
                        right = (attenuation * *thpsrc++) >> 15;
                        if (SimpleControl.outputMode == 0) {
                            left += right;
                            left++;
                            left >>= 1;
                            right = left;
                        }

                        if (left < -32768) {
                            left = -32768;
                        } else if (left > 32767) {
                            left = 32767;
                        }
                        *dst++ = left;

                        if (right < -32768) {
                            right = -32768;
                        } else if (right > 32767) {
                            right = 32767;
                        }
                        *dst++ = right;
                    }

                    requestSample -= sampleNum;
                    SimpleControl.audioBuffer[SimpleControl.audioOutputIndex].validSample -= sampleNum;
                    SimpleControl.audioBuffer[SimpleControl.audioOutputIndex].curPtr = thpsrc;

                    if (SimpleControl.audioBuffer[SimpleControl.audioOutputIndex].validSample == 0) {
                        SimpleControl.audioOutputIndex++;
                        if (SimpleControl.audioOutputIndex >= AUDIO_BUFFER_NUM) {
                            SimpleControl.audioOutputIndex = 0;
                        }
                    }

                    if (!requestSample) {
                        break;
                    }
                } else {
                    memset(dst, 0, requestSample << 2);
                    break;
                }
            }
        } else {
            memset(destination, 0, sample << 2);
        }
    }
}

BOOL THPSimpleGetVideoInfo(THPVideoInfo* videoInfo) {
    if (SimpleControl.open) {
        memcpy(videoInfo, &SimpleControl.videoInfo, sizeof(THPVideoInfo));
        return TRUE;
    }
    return FALSE;
}

BOOL THPSimpleGetAudioInfo(THPAudioInfo* audioInfo) {
    if (SimpleControl.open) {
        memcpy(audioInfo, &SimpleControl.audioInfo, sizeof(THPAudioInfo));
        return TRUE;
    }
    return FALSE;
}

f32 THPSimpleGetFrameRate(void) {
    if (SimpleControl.open) {
        return SimpleControl.thpHeader.frameRate;
    }
    return 0.0f;
}

u32 THPSimpleGetTotalFrame(void) {
    if (SimpleControl.open) {
        return SimpleControl.thpHeader.numFrames;
    }
    return 0;
}

// The game enables the interrupts while it mixes. Here this is not the interrupted thread but another one, and the lock
// that stands for the interrupts keeps the main thread from changing the buffers meanwhile.
static void THPAudioMixCallback(void) {
    if (AudioSystem == 0) {
        SoundBufferIndex ^= 1;
        AIInitDMA(SoundBuffer[SoundBufferIndex], SOUND_BUFFER_SIZE);

        MixAudio(SoundBuffer[SoundBufferIndex], NULL, SOUND_BUFFER_SIZE / 4);
        DCFlushRange(SoundBuffer[SoundBufferIndex], SOUND_BUFFER_SIZE);
    } else {
        if (AudioSystem == 1) {
            if (LastAudioBuffer != NULL) {
                CurAudioBuffer = LastAudioBuffer;
            }
            (*OldAIDCallback)();
            LastAudioBuffer = (s16*)OSPhysicalToCached(AIGetDMAStartAddr());
        } else {
            (*OldAIDCallback)();
            CurAudioBuffer = (s16*)OSPhysicalToCached(AIGetDMAStartAddr());
        }

        SoundBufferIndex ^= 1;
        AIInitDMA(SoundBuffer[SoundBufferIndex], SOUND_BUFFER_SIZE);

        if (CurAudioBuffer != NULL) {
            DCInvalidateRange(CurAudioBuffer, SOUND_BUFFER_SIZE);
        }
        MixAudio(SoundBuffer[SoundBufferIndex], CurAudioBuffer, SOUND_BUFFER_SIZE / 4);
        DCFlushRange(SoundBuffer[SoundBufferIndex], SOUND_BUFFER_SIZE);
    }
}

BOOL THPSimpleSetVolume(s32 volume, s32 time) {
    if (SimpleControl.open && SimpleControl.audioExist) {
        s32 samplePerMs;
        if (AIGetDSPSampleRate() == AI_DSP_32KHZ) {
            samplePerMs = 32;
        } else {
            samplePerMs = 48;
        }

        if (volume > 127) {
            volume = 127;
        }
        if (volume < 0) {
            volume = 0;
        }
        if (time > 60000) {
            time = 60000;
        }
        if (time < 0) {
            time = 0;
        }

        BOOL enabled = OSDisableInterrupts();
        SimpleControl.targetVolume = volume;
        if (time) {
            SimpleControl.rampCount = samplePerMs * time;
            SimpleControl.deltaVolume =
                (SimpleControl.targetVolume - SimpleControl.curVolume) / SimpleControl.rampCount;
        } else {
            SimpleControl.rampCount = 0;
            SimpleControl.curVolume = SimpleControl.targetVolume;
        }
        OSRestoreInterrupts(enabled);
        return TRUE;
    }
    return FALSE;
}

s32 THPSimpleGetVolume(void) {
    if (SimpleControl.open) {
        BOOL enabled = OSDisableInterrupts();
        s32 volume = SimpleControl.curVolume;
        OSRestoreInterrupts(enabled);
        return volume;
    }
    return -1;
}

void THPSimpleSetOutputMode(u32 mode) {
    if (mode <= 1) {
        BOOL enabled = OSDisableInterrupts();
        SimpleControl.outputMode = mode;
        OSRestoreInterrupts(enabled);
    }
}
