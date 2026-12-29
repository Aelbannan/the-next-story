#include <THP.h>

// ADPCM frame of two channels, sizeof 0x50. The nibbles of the left channel follow it.
typedef struct THPAudioRecordHeader {
    u32 offsetNextChannel;  // at 0x0, 0 for mono
    u32 sampleSize;         // at 0x4
    s16 lCoef[8][2];        // at 0x8
    s16 rCoef[8][2];        // at 0x28
    s16 lYn1;               // at 0x48
    s16 lYn2;               // at 0x4A
    s16 rYn1;               // at 0x4C
    s16 rYn2;               // at 0x4E
} THPAudioRecordHeader;

typedef struct THPAudioDecodeInfo {
    u8* encodeData;     // at 0x0
    u32 offsetNibbles;  // at 0x4
    u8 predictor;       // at 0x8
    u8 scale;           // at 0x9
} THPAudioDecodeInfo;

static s32 __THPAudioGetNewSample(THPAudioDecodeInfo* info) {
    s32 sample;

    if (!(info->offsetNibbles & 0xF)) {
        info->predictor = (u8)((*info->encodeData & 0x70) >> 4);
        info->scale = (u8)(*info->encodeData & 0xF);
        info->encodeData++;
        info->offsetNibbles += 2;
    }

    if (info->offsetNibbles & 1) {
        sample = (s32)((*info->encodeData & 0xF) << 28) >> 28;
        info->encodeData++;
    } else {
        sample = (s32)((*info->encodeData & 0xF0) << 24) >> 28;
    }

    info->offsetNibbles++;
    return sample;
}

static void __THPAudioInitialize(THPAudioDecodeInfo* info, u8* data) {
    info->encodeData = data;
    info->offsetNibbles = 2;
    info->predictor = (u8)((*info->encodeData & 0x70) >> 4);
    info->scale = (u8)(*info->encodeData & 0xF);
    info->encodeData++;
}

u32 THPAudioDecode(s16* audioBuffer, u8* audioFrame, s32 flag) {
    THPAudioRecordHeader* header;
    THPAudioDecodeInfo decInfoL;
    THPAudioDecodeInfo decInfoR;
    u8* left;
    u8* right;
    s16* decLeftPtr;
    s16* decRightPtr;
    s16 lYn1;
    s16 lYn2;
    s16 rYn1;
    s16 rYn2;
    u32 i;
    u32 step;
    s32 mix;
    s32 sample;
    s64 lSample;
    s64 rSample;

    if (audioBuffer == NULL || audioFrame == NULL) {
        return 0;
    }

    header = (THPAudioRecordHeader*)audioFrame;
    left = audioFrame + sizeof(THPAudioRecordHeader);
    right = left + header->offsetNextChannel;

    if (flag & 1) {
        decRightPtr = audioBuffer;
        decLeftPtr = audioBuffer + header->sampleSize;
        step = 1;
    } else {
        decRightPtr = audioBuffer;
        decLeftPtr = audioBuffer + 1;
        step = 2;
    }

    mix = 0;
    if (flag & 2) {
        mix = 1;
    }

    if (header->offsetNextChannel == 0) {
        __THPAudioInitialize(&decInfoL, left);
        lYn1 = header->lYn1;
        lYn2 = header->lYn2;

        for (i = 0; i < header->sampleSize; i++) {
            sample = __THPAudioGetNewSample(&decInfoL);
            lSample = header->lCoef[decInfoL.predictor][1] * lYn2;
            lSample += header->lCoef[decInfoL.predictor][0] * lYn1;
            lSample += sample << decInfoL.scale << 11;
            lSample += 1024;
            lSample >>= 11;
            if (lSample > 32767) {
                lSample = 32767;
            } else if (lSample < -32768) {
                lSample = -32768;
            }
            lYn2 = lYn1;
            lYn1 = (s16)lSample;
            if (mix) {
                lSample = ((lSample << 1) * 23170 + 16384) >> 15;
                if (lSample > 32767) {
                    lSample = 32767;
                } else if (lSample < -32768) {
                    lSample = -32768;
                }
            }
            *decLeftPtr = (s16)lSample;
            decLeftPtr += step;
            *decRightPtr = (s16)lSample;
            decRightPtr += step;
        }
    } else {
        __THPAudioInitialize(&decInfoL, left);
        lYn1 = header->lYn1;
        lYn2 = header->lYn2;
        __THPAudioInitialize(&decInfoR, right);
        rYn1 = header->rYn1;
        rYn2 = header->rYn2;

        for (i = 0; i < header->sampleSize; i++) {
            sample = __THPAudioGetNewSample(&decInfoL);
            lSample = header->lCoef[decInfoL.predictor][1] * lYn2;
            lSample += header->lCoef[decInfoL.predictor][0] * lYn1;
            lSample += sample << decInfoL.scale << 11;
            lSample += 1024;
            lSample >>= 11;
            if (lSample > 32767) {
                lSample = 32767;
            } else if (lSample < -32768) {
                lSample = -32768;
            }
            lYn2 = lYn1;
            lYn1 = (s16)lSample;

            sample = __THPAudioGetNewSample(&decInfoR);
            rSample = header->rCoef[decInfoR.predictor][1] * rYn2;
            rSample += header->rCoef[decInfoR.predictor][0] * rYn1;
            rSample += sample << decInfoR.scale << 11;
            rSample += 1024;
            rSample >>= 11;
            if (rSample > 32767) {
                rSample = 32767;
            } else if (rSample < -32768) {
                rSample = -32768;
            }
            rYn2 = rYn1;
            rYn1 = (s16)rSample;

            if (mix) {
                lSample = ((lSample + rSample) * 23170 + 16384) >> 15;
                if (lSample > 32767) {
                    lSample = 32767;
                } else if (lSample < -32768) {
                    lSample = -32768;
                }
                rSample = lSample;
            }
            *decLeftPtr = (s16)lSample;
            decLeftPtr += step;
            *decRightPtr = (s16)rSample;
            decRightPtr += step;
        }
    }

    return header->sampleSize;
}
