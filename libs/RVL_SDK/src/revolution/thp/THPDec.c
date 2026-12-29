#include <THP.h>
#include <revolution/BASE.h>
#include <revolution/OS.h>

// clang-format off
const char* __THPVersion = "<< RVL_SDK - THP \trelease build: Aug 23 2010 17:28:21 (0x4302_145) >>";
// clang-format on

#define THP_ALIGN32 __attribute__((aligned(32)))

typedef u8 THPSample;
typedef s16 THPCoeff;

// sizeof 0xE0
typedef struct THPHuffmanTab {
    u8 quick[32];      // at 0x0
    u8 increment[32];  // at 0x20
    u8* Vij;           // at 0x40
    s32 maxCode[18];   // at 0x44
    s32 valPtr[17];    // at 0x8C
    char pad[16];      // at 0xD0
} THPHuffmanTab;

typedef struct THPComponent {
    u8 quantizationTableSelector;  // at 0x0
    u8 DCTableSelector;            // at 0x1
    u8 ACTableSelector;            // at 0x2
    s16 predDC;                    // at 0x4
} THPComponent;

// sizeof 0x6BC
typedef struct THPFileInfo {
    f32 quantTabs[3][64];          // at 0x0
    THPHuffmanTab huffmanTabs[4];  // at 0x300
    THPComponent components[3];    // at 0x680
    u16 xPixelSize;                // at 0x692
    u16 yPixelSize;                // at 0x694
    u16 xMCU;                      // at 0x696
    u16 decompressedY;             // at 0x698
    u8* c;                         // at 0x69C
    u32 currByte;                  // at 0x6A0
    u32 cnt;                       // at 0x6A4
    u8 validHuffmanTabs;           // at 0x6A8
    u8 RST;                        // at 0x6A9
    u16 nMCU;                      // at 0x6AA
    u16 currMCU;                   // at 0x6AC
    THPSample* dLC[3];             // at 0x6B0
} THPFileInfo;

static u8 __THPReadFrameHeader(void);
static u8 __THPReadScaneHeader(void);
static u8 __THPReadQuantizationTable(void);
static u8 __THPReadHuffmanTableSpecification(void);
static void __THPHuffGenerateSizeTable(void);
static void __THPHuffGenerateCodeTable(void);
static void __THPHuffGenerateDecoderTables(u8 tabIndex);
static void __THPPrepBitStream(void);
static void __THPDecompressiMCURow512x448(void);
static void __THPDecompressiMCURow640x480(void);
static void __THPDecompressiMCURowNxN(void);

static void __THPDecompressYUV(void* tileY, void* tileU, void* tileV);

static void __THPInverseDCTNoYPos(register THPCoeff* in, register u32 xPos);
static void __THPInverseDCTY8(register THPCoeff* in, register u32 xPos);
static void __THPHuffDecodeDCTCompY(register THPFileInfo* info, THPCoeff* block);
static void __THPHuffDecodeDCTCompU(register THPFileInfo* info, THPCoeff* block);
static void __THPHuffDecodeDCTCompV(register THPFileInfo* info, THPCoeff* block);

static const u8 __THPJpegNaturalOrder[80] = {
    0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13,
    6,  7,  14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31,
    39, 46, 53, 60, 61, 54, 47, 55, 62, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63,
};

static const f64 __THPAANScaleFactor[8] = {
    1.0F, 1.387039845F, 1.306562965F, 1.175875602F, 1.0F, 0.785694958F, 0.541196100F, 0.275899379F,
};

static THPHuffmanTab* Ydchuff THP_ALIGN32;
static THPHuffmanTab* Udchuff THP_ALIGN32;
static THPHuffmanTab* Vdchuff THP_ALIGN32;
static THPHuffmanTab* Yachuff THP_ALIGN32;
static THPHuffmanTab* Uachuff THP_ALIGN32;
static THPHuffmanTab* Vachuff THP_ALIGN32;

static u8* __THPHuffmanBits;
static u8* __THPHuffmanSizeTab;
static u16* __THPHuffmanCodeTab;
static THPSample* Gbase THP_ALIGN32;
static u32 Gwid THP_ALIGN32;
static f32* Gq THP_ALIGN32;
static u8* __THPLCWork640[3];
static f32 __THPIDCTWorkspace[64] THP_ALIGN32;
static u8* __THPLCWork512[3];
static u32 __THPOldGQR5;
static u32 __THPOldGQR6;
static u8* __THPWorkArea;
static THPCoeff* __THPMCUBuffer[6];
static THPFileInfo* __THPInfo;
static BOOL __THPInitFlag = FALSE;

s32 THPVideoDecode(u8* file, u8* tileY, u8* tileU, u8* tileV, u8* work) {
    u8 status;
    BOOL allDone;
    THPCoeff* buffer;

    if (file == NULL) {
        goto errNoInput;
    }
    if (tileY == NULL || tileU == NULL || tileV == NULL) {
        goto errNoOutput;
    }
    if (work == NULL) {
        goto errNoWork;
    }
    if (!(PPCMfhid2() & 0x10000000)) {
        goto errLCNotEnabled;
    }
    if (__THPInitFlag == FALSE) {
        goto errNotInitialized;
    }

    __THPWorkArea = work;
    __THPInfo = (THPFileInfo*)ROUND_UP((u32)__THPWorkArea, 32);
    __THPWorkArea = (u8*)__THPInfo + sizeof(THPFileInfo);
    DCZeroRange(__THPInfo, sizeof(THPFileInfo));
    __THPInfo->cnt = 33;
    __THPInfo->decompressedY = 0;
    __THPInfo->c = file;
    allDone = FALSE;

    for (;;) {
        if (*(__THPInfo->c)++ != 0xFF) {
            goto errBadSyntax;
        }
        while (*__THPInfo->c == 0xFF) {
            (__THPInfo->c)++;
        }

        status = *(__THPInfo->c)++;

        if (status == 0xC4) {
            status = __THPReadHuffmanTableSpecification();
            if (status != 0) {
                goto errBadStatus;
            }
        } else if (status == 0xC0) {
            status = __THPReadFrameHeader();
            if (status != 0) {
                goto errBadStatus;
            }
        } else if (status == 0xDD) {
            __THPInfo->RST = 1;
            __THPInfo->c += 2;
            __THPInfo->nMCU = (u16)(__THPInfo->c[0] << 8 | __THPInfo->c[1]);
            __THPInfo->c += 2;
            __THPInfo->currMCU = __THPInfo->nMCU;
        } else if (status == 0xDB) {
            status = __THPReadQuantizationTable();
            if (status != 0) {
                goto errBadStatus;
            }
        } else if (status == 0xDA) {
            status = __THPReadScaneHeader();
            if (status != 0) {
                goto errBadStatus;
            }
            allDone = TRUE;
        } else if (status == 0xE0 || status == 0xE1 || status == 0xE2 || status == 0xE3 || status == 0xE4 ||
                   status == 0xE5 || status == 0xE6 || status == 0xE7 || status == 0xE8 || status == 0xE9 ||
                   status == 0xEA || status == 0xEB || status == 0xEC || status == 0xED || status == 0xEE ||
                   status == 0xEF || status == 0xFE) {
            __THPInfo->c += (__THPInfo->c[0] << 8 | __THPInfo->c[1]);
        } else if (status != 0xD8) {
            goto errUnsupportedMarker;
        }

        if (allDone) {
            break;
        }
    }

    buffer = (THPCoeff*)ROUND_UP((u32)__THPWorkArea, 32);
    __THPMCUBuffer[0] = buffer;
    __THPMCUBuffer[1] = buffer + 64;
    __THPMCUBuffer[2] = buffer + 64 * 2;
    __THPMCUBuffer[3] = buffer + 64 * 3;
    __THPMCUBuffer[4] = buffer + 64 * 4;
    __THPMCUBuffer[5] = buffer + 64 * 5;

    __THPDecompressYUV(tileY, tileU, tileV);
    return 0;

errNoInput:
    return 25;
errNoOutput:
    return 27;
errNoWork:
    return 26;
errUnsupportedMarker:
    return 11;
errBadSyntax:
    return 3;
errBadStatus:
    return status;
errLCNotEnabled:
    return 28;
errNotInitialized:
    return 29;
}

static u8 __THPReadFrameHeader(void) {
    u8 i;
    u8 value;

    __THPInfo->c += 2;

    value = *(__THPInfo->c)++;
    if (value != 8) {
        return 10;
    }

    __THPInfo->yPixelSize = (u16)(__THPInfo->c[0] << 8 | __THPInfo->c[1]);
    __THPInfo->c += 2;
    __THPInfo->xPixelSize = (u16)(__THPInfo->c[0] << 8 | __THPInfo->c[1]);
    __THPInfo->c += 2;

    value = *(__THPInfo->c)++;
    if (value != 3) {
        return 12;
    }

    for (i = 0; i < 3; i++) {
        __THPInfo->c += 1;
        value = *(__THPInfo->c)++;
        if ((i == 0 && value != 0x22) || (i > 0 && value != 0x11)) {
            return 19;
        }
        __THPInfo->components[i].quantizationTableSelector = *(__THPInfo->c)++;
    }

    return 0;
}

static u8 __THPReadScaneHeader(void) {
    u8 i;
    u8 value;

    __THPInfo->c += 2;

    value = *(__THPInfo->c)++;
    if (value != 3) {
        return 12;
    }

    for (i = 0; i < 3; i++) {
        __THPInfo->c += 1;
        value = *(__THPInfo->c)++;
        __THPInfo->components[i].DCTableSelector = (u8)(value >> 4);
        __THPInfo->components[i].ACTableSelector = (u8)(value & 15);

        if ((__THPInfo->validHuffmanTabs & (1 << (value >> 4))) == 0) {
            return 15;
        }
        if ((__THPInfo->validHuffmanTabs & (1 << ((value & 15) + 1))) == 0) {
            return 15;
        }
    }

    __THPInfo->c += 3;
    __THPInfo->xMCU = (u16)((__THPInfo->xPixelSize + 15) / 16);
    __THPInfo->components[0].predDC = 0;
    __THPInfo->components[1].predDC = 0;
    __THPInfo->components[2].predDC = 0;

    return 0;
}

static u8 __THPReadQuantizationTable(void) {
    u16 length;
    u16 id;
    u16 i;
    u16 row;
    u16 col;
    f32 q[64];

    length = (u16)(__THPInfo->c[0] << 8 | __THPInfo->c[1]);
    __THPInfo->c += 2;
    length -= 2;

    for (;;) {
        id = *(__THPInfo->c)++;

        for (i = 0; i < 64; i++) {
            q[__THPJpegNaturalOrder[i]] = (f32)(*(__THPInfo->c)++);
        }

        i = 0;
        for (row = 0; row < 8; row++) {
            for (col = 0; col < 8; col++) {
                __THPInfo->quantTabs[id][i] = (f32)((f64)q[i] * __THPAANScaleFactor[row] * __THPAANScaleFactor[col]);
                i++;
            }
        }

        length -= 65;
        if (length == 0) {
            break;
        }
    }

    return 0;
}

static u8 __THPReadHuffmanTableSpecification(void) {
    u8 tClass;
    u8 id;
    u8 i;
    u8 tabIndex;
    u16 length;
    u16 numVij;

    __THPHuffmanSizeTab = __THPWorkArea;
    __THPHuffmanCodeTab = (u16*)((u32)__THPWorkArea + 256 + 1);
    length = (u16)(__THPInfo->c[0] << 8 | __THPInfo->c[1]);
    __THPInfo->c += 2;
    length -= 2;

    for (;;) {
        i = *(__THPInfo->c)++;
        id = (u8)(i & 15);
        tClass = (u8)(i >> 4);
        __THPHuffmanBits = __THPInfo->c;
        tabIndex = (u8)((id << 1) + tClass);

        numVij = 0;
        for (i = 0; i < 16; i++) {
            numVij += *(__THPInfo->c)++;
        }

        __THPInfo->huffmanTabs[tabIndex].Vij = __THPInfo->c;
        __THPInfo->c += numVij;

        __THPHuffGenerateSizeTable();
        __THPHuffGenerateCodeTable();
        __THPHuffGenerateDecoderTables(tabIndex);
        __THPInfo->validHuffmanTabs |= 1 << tabIndex;
        length -= 17 + numVij;

        if (length == 0) {
            break;
        }
    }

    return 0;
}

static void __THPHuffGenerateSizeTable(void) {
    s32 p = 0;
    s32 l;
    s32 i;

    for (l = 1; l <= 16; l++) {
        i = __THPHuffmanBits[l - 1];
        while (i--) {
            __THPHuffmanSizeTab[p++] = (u8)l;
        }
    }

    __THPHuffmanSizeTab[p] = 0;
}

static void __THPHuffGenerateCodeTable(void) {
    u8 si;
    u16 p = 0;
    u16 code = 0;

    si = __THPHuffmanSizeTab[0];

    while (__THPHuffmanSizeTab[p]) {
        while (__THPHuffmanSizeTab[p] == si) {
            __THPHuffmanCodeTab[p++] = code;
            code++;
        }

        code <<= 1;
        si++;
    }
}

static void __THPHuffGenerateDecoderTables(u8 tabIndex) {
    s32 p;
    s32 l;
    THPHuffmanTab* h;

    p = 0;
    h = &__THPInfo->huffmanTabs[tabIndex];

    for (l = 1; l <= 16; l++) {
        if (__THPHuffmanBits[l - 1]) {
            h->valPtr[l] = p - __THPHuffmanCodeTab[p];
            p += __THPHuffmanBits[l - 1];
            h->maxCode[l] = __THPHuffmanCodeTab[p - 1];
        } else {
            h->maxCode[l] = -1;
            h->valPtr[l] = -1;
        }
    }

    h->maxCode[17] = 0xFFFFF;
}

static void __THPPrepBitStream(void) {
    u32* ptr;
    u32 offset;
    u32 i;
    u32 j;
    u32 k;

    ptr = (u32*)((u32)__THPInfo->c & 0xFFFFFFFC);
    offset = (u32)__THPInfo->c & 3;

    if (__THPInfo->cnt != 33) {
        __THPInfo->cnt -= (3 - offset) * 8;
    } else {
        __THPInfo->cnt = (offset * 8) + 1;
    }

    __THPInfo->c = (u8*)ptr;
    __THPInfo->currByte = *ptr;

    for (i = 0; i < 4; i++) {
        if (__THPInfo->validHuffmanTabs & (1 << i)) {
            for (j = 0; j < 32; j++) {
                __THPInfo->huffmanTabs[i].quick[j] = 0xFF;

                for (k = 0; k < 5; k++) {
                    s32 code = j >> (4 - k);

                    if (code <= __THPInfo->huffmanTabs[i].maxCode[k + 1]) {
                        __THPInfo->huffmanTabs[i].quick[j] =
                            __THPInfo->huffmanTabs[i].Vij[code + __THPInfo->huffmanTabs[i].valPtr[k + 1]];
                        __THPInfo->huffmanTabs[i].increment[j] = (u8)(k + 1);
                        k = 99;
                    }
                }
            }
        }
    }

    {
        s32 YdcTab;
        s32 UdcTab;
        s32 VdcTab;
        s32 YacTab;
        s32 UacTab;
        s32 VacTab;

        YdcTab = __THPInfo->components[0].DCTableSelector << 1;
        UdcTab = __THPInfo->components[1].DCTableSelector << 1;
        VdcTab = __THPInfo->components[2].DCTableSelector << 1;

        YacTab = (__THPInfo->components[0].ACTableSelector << 1) + 1;
        UacTab = (__THPInfo->components[1].ACTableSelector << 1) + 1;
        VacTab = (__THPInfo->components[2].ACTableSelector << 1) + 1;

        Ydchuff = &__THPInfo->huffmanTabs[YdcTab];
        Udchuff = &__THPInfo->huffmanTabs[UdcTab];
        Vdchuff = &__THPInfo->huffmanTabs[VdcTab];

        Yachuff = &__THPInfo->huffmanTabs[YacTab];
        Uachuff = &__THPInfo->huffmanTabs[UacTab];
        Vachuff = &__THPInfo->huffmanTabs[VacTab];
    }
}

// GQR5 reads s16 without scale, GQR6 reads and writes u8 with the scale 2^-3 (a multiplication by 1/8 on writing).
static inline void __THPGQRSetup(void) {
    register u32 oldGQR5;
    register u32 oldGQR6;

    // clang-format off
    asm {
        mfspr   oldGQR5, GQR5
        mfspr   oldGQR6, GQR6
    }
    // clang-format on

    __THPOldGQR5 = oldGQR5;
    __THPOldGQR6 = oldGQR6;

    // clang-format off
    asm {
        li      r3, 0x0007
        oris    r3, r3, 0x0007
        mtspr   GQR5, r3
        li      r3, 0x3D04
        oris    r3, r3, 0x3D04
        mtspr   GQR6, r3
    }
    // clang-format on
}

static inline void __THPGQRRestore(void) {
    register u32 oldGQR5;
    register u32 oldGQR6;

    oldGQR5 = __THPOldGQR5;
    oldGQR6 = __THPOldGQR6;

    // clang-format off
    asm {
        mtspr   GQR5, oldGQR5
        mtspr   GQR6, oldGQR6
    }
    // clang-format on
}

static void __THPDecompressYUV(void* tileY, void* tileU, void* tileV) {
    u16 currentY;
    u16 targetY;

    __THPInfo->dLC[0] = (THPSample*)tileY;
    __THPInfo->dLC[1] = (THPSample*)tileU;
    __THPInfo->dLC[2] = (THPSample*)tileV;

    currentY = __THPInfo->decompressedY;
    targetY = __THPInfo->yPixelSize;

    __THPGQRSetup();
    __THPPrepBitStream();

    if (__THPInfo->xPixelSize == 512 && targetY == 448) {
        while (currentY < targetY) {
            __THPDecompressiMCURow512x448();
            currentY += 16;
        }
    } else if (__THPInfo->xPixelSize == 640 && targetY == 480) {
        while (currentY < targetY) {
            __THPDecompressiMCURow640x480();
            currentY += 16;
        }
    } else {
        while (currentY < targetY) {
            __THPDecompressiMCURowNxN();
            currentY += 16;
        }
    }

    __THPGQRRestore();
}

static void __THPDecompressiMCURow512x448(void) {
    u8 num;
    u32 xPos;
    THPComponent* comp;

    LCQueueWait(3);

    for (num = 0; num < __THPInfo->xMCU; num++) {
        __THPHuffDecodeDCTCompY(__THPInfo, __THPMCUBuffer[0]);
        __THPHuffDecodeDCTCompY(__THPInfo, __THPMCUBuffer[1]);
        __THPHuffDecodeDCTCompY(__THPInfo, __THPMCUBuffer[2]);
        __THPHuffDecodeDCTCompY(__THPInfo, __THPMCUBuffer[3]);
        __THPHuffDecodeDCTCompU(__THPInfo, __THPMCUBuffer[4]);
        __THPHuffDecodeDCTCompV(__THPInfo, __THPMCUBuffer[5]);

        comp = &__THPInfo->components[0];
        Gbase = __THPLCWork512[0];
        xPos = (u32)(num * 16);
        Gwid = 512;
        Gq = __THPInfo->quantTabs[comp->quantizationTableSelector];
        __THPInverseDCTNoYPos(__THPMCUBuffer[0], xPos);
        __THPInverseDCTNoYPos(__THPMCUBuffer[1], xPos + 8);
        __THPInverseDCTY8(__THPMCUBuffer[2], xPos);
        __THPInverseDCTY8(__THPMCUBuffer[3], xPos + 8);

        comp = &__THPInfo->components[1];
        Gbase = __THPLCWork512[1];
        xPos /= 2;
        Gwid = 256;
        Gq = __THPInfo->quantTabs[comp->quantizationTableSelector];
        __THPInverseDCTNoYPos(__THPMCUBuffer[4], xPos);

        comp = &__THPInfo->components[2];
        Gbase = __THPLCWork512[2];
        Gq = __THPInfo->quantTabs[comp->quantizationTableSelector];
        __THPInverseDCTNoYPos(__THPMCUBuffer[5], xPos);

        if (__THPInfo->RST != 0) {
            if ((--__THPInfo->currMCU) == 0) {
                __THPInfo->currMCU = __THPInfo->nMCU;
                __THPInfo->cnt = 1 + ((__THPInfo->cnt + 6) & 0xFFFFFFF8);

                if (__THPInfo->cnt > 33) {
                    __THPInfo->cnt = 33;
                }

                __THPInfo->components[0].predDC = 0;
                __THPInfo->components[1].predDC = 0;
                __THPInfo->components[2].predDC = 0;
            }
        }
    }

    LCStoreData(__THPInfo->dLC[0], __THPLCWork512[0], 0x2000);
    LCStoreData(__THPInfo->dLC[1], __THPLCWork512[1], 0x800);
    LCStoreData(__THPInfo->dLC[2], __THPLCWork512[2], 0x800);

    __THPInfo->dLC[0] += 0x2000;
    __THPInfo->dLC[1] += 0x800;
    __THPInfo->dLC[2] += 0x800;
}

// The inverse DCT and the Huffman decoders are C functions with blocks of assembly language: the compares of the compiled
// parts use cr1 and those of the blocks cr0.
//
// In both inverse DCT functions the compiler moves "addi ws, ws, 8" in _loopHead2 to the end of the loop. In the original
// it stands where it is written here (0x805E55FC and 0x805E5A94).
static void __THPInverseDCTNoYPos(register THPCoeff* in, register u32 xPos) {
    register f32* q;
    register f32* ws;
    register f32 tmp0, tmp1, tmp2, tmp3, tmp4, tmp5, tmp6, tmp7, tmp8, tmp9;
    register f32 tmp10, tmp11, tmp12, tmp13;
    register f32 tmp20, tmp21, tmp22, tmp23;
    register f32 cc4 = 1.414213562F;
    register f32 cc2 = 1.847759065F;
    register f32 cc2c6s = 1.082392200F;
    register f32 cc2c6a = -2.613125930F;
    register f32 bias = 1024.0F;
    q  = Gq;
    ws = &__THPIDCTWorkspace[0] - 2;

    {
        register u32 itmp0, itmp1, itmp2, itmp3;
        // clang-format off
        asm {
            li          itmp2, 8
            mtctr       itmp2

        _loopHead0:
            psq_l       tmp10, 0(in), 0, 5
            psq_l       tmp11, 0(q), 0, 0
            lwz         itmp0, 12(in)
            lwz         itmp3, 8(in)
            ps_mul      tmp10, tmp10, tmp11
            lwz         itmp1, 4(in)
            lhz         itmp2, 2(in)
            or.         itmp0, itmp0, itmp3

        _loopHead1:
            cmpwi       itmp0, 0
            bne         _regularIDCT
            ps_merge00  tmp0, tmp10, tmp10
            cmpwi       itmp1, 0
            psq_st      tmp0, 8(ws), 0, 0
            bne         _halfIDCT
            psq_st      tmp0, 16(ws), 0, 0
            cmpwi       itmp2, 0
            psq_st      tmp0, 24(ws), 0, 0
            bne         _quarterIDCT
            addi        q, q, 8*sizeof(f32)
            psq_stu     tmp0, 32(ws), 0, 0
            addi        in, in, 8*sizeof(THPCoeff)
            bdnz        _loopHead0
            b           _loopEnd

        _quarterIDCT:
            addi        in, in, 8*sizeof(THPCoeff)
            ps_msub     tmp2, tmp10, cc2, tmp10
            addi        q, q, 8*sizeof(f32)
            ps_merge00  tmp9, tmp10, tmp10
            lwz         itmp1, 4(in)
            ps_sub      tmp1, cc2, cc2c6s
            ps_msub     tmp3, tmp10, cc4, tmp2
            lhz         itmp2, 2(in)
            ps_merge11  tmp5, tmp10, tmp2
            psq_l       tmp11, 0(q), 0, 0
            ps_nmsub    tmp4, tmp10, tmp1, tmp3
            ps_add      tmp7, tmp9, tmp5
            psq_l       tmp10, 0(in), 0, 5
            ps_merge11  tmp6, tmp3, tmp4
            ps_sub      tmp5, tmp9, tmp5
            lwz         itmp0, 12(in)
            ps_add      tmp8, tmp9, tmp6
            lwz         itmp3, 8(in)
            ps_sub      tmp6, tmp9, tmp6
            psq_stu     tmp7, 8(ws), 0, 0
            ps_merge10  tmp6, tmp6, tmp6
            psq_stu     tmp8, 8(ws), 0, 0
            ps_merge10  tmp5, tmp5, tmp5
            or          itmp0, itmp0, itmp3
            psq_stu     tmp6, 8(ws), 0, 0
            ps_mul      tmp10, tmp10, tmp11
            psq_stu     tmp5, 8(ws), 0, 0
            bdnz        _loopHead1
            b           _loopEnd

        _halfIDCT:
            psq_l       tmp1, 4(in), 0, 5
            psq_l       tmp9, 8(q), 0, 0
            addi        in, in, 8*sizeof(THPCoeff)
            ps_mul      tmp1, tmp1, tmp9
            addi        q, q, 8*sizeof(f32)
            ps_sub      tmp3, tmp10, tmp1
            ps_add      tmp2, tmp10, tmp1
            lwz         itmp0, 12(in)
            ps_madd     tmp4, tmp1, cc4, tmp3
            ps_nmsub    tmp5, tmp1, cc4, tmp2
            ps_mul      tmp8, tmp3, cc2
            ps_merge00  tmp4, tmp2, tmp4
            lwz         itmp3, 8(in)
            ps_nmsub    tmp6, tmp1, cc2c6a, tmp8
            ps_merge00  tmp5, tmp5, tmp3
            lwz         itmp1, 4(in)
            ps_sub      tmp6, tmp6, tmp2
            ps_nmsub    tmp7, tmp10, cc2c6s, tmp8
            lhz         itmp2, 2(in)
            ps_merge11  tmp2, tmp2, tmp6
            ps_msub     tmp8, tmp3, cc4, tmp6
            psq_l       tmp10, 0(in), 0, 5
            ps_add      tmp9, tmp4, tmp2
            ps_sub      tmp7, tmp7, tmp8
            psq_l       tmp11, 0(q), 0, 0
            ps_merge11  tmp3, tmp8, tmp7
            ps_sub      tmp4, tmp4, tmp2
            psq_stu     tmp9, 8(ws), 0, 0
            ps_add      tmp0, tmp5, tmp3
            ps_sub      tmp1, tmp5, tmp3
            or          itmp0, itmp0, itmp3
            psq_stu     tmp0, 8(ws), 0, 0
            ps_merge10  tmp1, tmp1, tmp1
            ps_merge10  tmp4, tmp4, tmp4
            psq_stu     tmp1, 8(ws), 0, 0
            ps_mul      tmp10, tmp10, tmp11
            psq_stu     tmp4, 8(ws), 0, 0
            bdnz        _loopHead1
            b           _loopEnd

        _regularIDCT:
            psq_l       tmp9, 4(in), 0, 5
            psq_l       tmp5, 8(q), 0, 0
            ps_mul      tmp9, tmp9, tmp5
            psq_l       tmp2, 8(in), 0, 5
            psq_l       tmp6, 16(q), 0, 0
            ps_merge01  tmp0, tmp10, tmp9
            psq_l       tmp3, 12(in), 0, 5
            ps_merge01  tmp1, tmp9, tmp10
            psq_l       tmp7, 24(q), 0, 0
            addi        in, in, 8*sizeof(THPCoeff)
            ps_madd     tmp4, tmp2, tmp6, tmp0
            ps_nmsub    tmp5, tmp2, tmp6, tmp0
            ps_madd     tmp6, tmp3, tmp7, tmp1
            ps_nmsub    tmp7, tmp3, tmp7, tmp1
            addi        q, q, 8*sizeof(f32)
            ps_add      tmp0, tmp4, tmp6
            ps_sub      tmp3, tmp4, tmp6
            ps_msub     tmp2, tmp7, cc4, tmp6
            lwz         itmp0, 12(in)
            ps_sub      tmp8, tmp7, tmp5
            ps_add      tmp1, tmp5, tmp2
            ps_sub      tmp2, tmp5, tmp2
            ps_mul      tmp8, tmp8, cc2
            lwz         itmp3, 8(in)
            ps_merge00  tmp1, tmp0, tmp1
            ps_nmsub    tmp6, tmp5, cc2c6a, tmp8
            ps_msub     tmp4, tmp7, cc2c6s, tmp8
            lwz         itmp1, 4(in)
            ps_sub      tmp6, tmp6, tmp0
            ps_merge00  tmp2, tmp2, tmp3
            lhz         itmp2, 2(in)
            ps_madd     tmp5, tmp3, cc4, tmp6
            ps_merge11  tmp7, tmp0, tmp6
            psq_l       tmp10, 0(in), 0, 5
            ps_sub      tmp4, tmp4, tmp5
            ps_add      tmp3, tmp1, tmp7
            psq_l       tmp11, 0(q), 0, 0
            ps_merge11  tmp4, tmp5, tmp4
            ps_sub      tmp0, tmp1, tmp7
            ps_mul      tmp10, tmp10, tmp11
            ps_add      tmp5, tmp2, tmp4
            ps_sub      tmp6, tmp2, tmp4
            ps_merge10  tmp5, tmp5, tmp5
            psq_stu     tmp3, 8(ws), 0, 0
            ps_merge10  tmp0, tmp0, tmp0
            psq_stu     tmp6, 8(ws), 0, 0
            psq_stu     tmp5, 8(ws), 0, 0
            or          itmp0, itmp0, itmp3
            psq_stu     tmp0, 8(ws), 0, 0
            bdnz        _loopHead1

        _loopEnd:

        }
        // clang-format on
    }

    ws = &__THPIDCTWorkspace[0];

    {
        register THPSample *obase = Gbase;
        register u32 wid = Gwid;

        register u32    itmp0, off0, off1;
        register THPSample *out0, *out1;

        // clang-format off
        asm {
            psq_l       tmp10, 8*0*sizeof(f32)(ws), 0, 0
            slwi        xPos, xPos, 2
            psq_l       tmp11, 8*4*sizeof(f32)(ws), 0, 0
            slwi        off1, wid, 2
            psq_l       tmp12, 8*2*sizeof(f32)(ws), 0, 0
            mr         off0, xPos
            ps_add      tmp6, tmp10, tmp11
            psq_l       tmp13, 8*6*sizeof(f32)(ws), 0, 0
            ps_sub      tmp8, tmp10, tmp11
            add         off1, off0, off1
            ps_add      tmp6, tmp6, bias
            li      itmp0, 3
            ps_add      tmp7, tmp12, tmp13
            add         out0, obase, off0
            ps_sub      tmp9, tmp12, tmp13
            ps_add      tmp0, tmp6, tmp7
            add         out1, obase, off1
            ps_add      tmp8, tmp8, bias
            mtctr   itmp0

        _loopHead10:
            psq_l       tmp4, 8*1*sizeof(f32)(ws), 0, 0
            ps_msub     tmp9, tmp9, cc4, tmp7
            psq_l       tmp5, 8*3*sizeof(f32)(ws), 0, 0
            ps_sub      tmp3, tmp6, tmp7
            ps_add      tmp1, tmp8, tmp9
            psq_l       tmp6, 8*5*sizeof(f32)(ws), 0, 0
            ps_sub      tmp2, tmp8, tmp9
            psq_l       tmp7, 8*7*sizeof(f32)(ws), 0, 0
            ps_add      tmp8, tmp6, tmp5
            ps_sub      tmp6, tmp6, tmp5
            addi        ws, ws, 2*sizeof(f32)
            ps_add      tmp9, tmp4, tmp7
            ps_sub      tmp4, tmp4, tmp7
            psq_l       tmp10, 8*0*sizeof(f32)(ws), 0, 0
            ps_add      tmp7, tmp9, tmp8
            ps_sub      tmp5, tmp9, tmp8
            ps_add      tmp8, tmp6, tmp4
            psq_l       tmp11, 8*4*sizeof(f32)(ws), 0, 0
            ps_add      tmp9, tmp0, tmp7
            ps_mul      tmp8, tmp8, cc2
            psq_l       tmp12, 8*2*sizeof(f32)(ws), 0, 0
            ps_sub      tmp23, tmp0, tmp7
            ps_madd     tmp6, tmp6, cc2c6a, tmp8
            psq_l       tmp13, 8*6*sizeof(f32)(ws), 0, 0
            ps_sub      tmp6, tmp6, tmp7
            addi        off0, off0, 2*sizeof(THPSample)
            psq_st      tmp9, 0(out0), 0, 6
            ps_msub     tmp4, tmp4, cc2c6s, tmp8
            ps_add      tmp9, tmp1, tmp6
            ps_msub     tmp5, tmp5, cc4, tmp6
            ps_sub      tmp22, tmp1, tmp6
            psq_st      tmp9, 8(out0), 0, 6
            ps_add      tmp8, tmp2, tmp5
            ps_add      tmp4, tmp4, tmp5
            psq_st      tmp8, 16(out0), 0, 6
            addi        off1, off1, 2*sizeof(THPSample)
            ps_sub      tmp9, tmp3, tmp4
            ps_add      tmp20, tmp3, tmp4
            psq_st      tmp9, 24(out0), 0, 6
            ps_sub      tmp21, tmp2, tmp5
            ps_add      tmp6, tmp10, tmp11
            psq_st      tmp20, 0(out1), 0, 6
            ps_sub      tmp8, tmp10, tmp11
            ps_add      tmp6, tmp6, bias
            psq_st      tmp21, 8(out1), 0, 6
            ps_add      tmp7, tmp12, tmp13
            ps_sub      tmp9, tmp12, tmp13
            psq_st      tmp22, 16(out1), 0, 6
            add         out0, obase, off0
            ps_add      tmp0, tmp6, tmp7
            psq_st      tmp23, 24(out1), 0, 6
            ps_add      tmp8, tmp8, bias
            add         out1, obase, off1
            bdnz        _loopHead10
            psq_l       tmp4, 8*1*sizeof(f32)(ws), 0, 0
            ps_msub     tmp9, tmp9, cc4, tmp7
            psq_l       tmp5, 8*3*sizeof(f32)(ws), 0, 0
            ps_sub      tmp3, tmp6, tmp7
            ps_add      tmp1, tmp8, tmp9
            psq_l       tmp6, 8*5*sizeof(f32)(ws), 0, 0
            ps_sub      tmp2, tmp8, tmp9
            psq_l       tmp7, 8*7*sizeof(f32)(ws), 0, 0
            ps_add      tmp8, tmp6, tmp5
            ps_sub      tmp6, tmp6, tmp5
            ps_add      tmp9, tmp4, tmp7
            ps_sub      tmp4, tmp4, tmp7
            ps_add      tmp7, tmp9, tmp8
            ps_sub      tmp5, tmp9, tmp8
            ps_add      tmp8, tmp6, tmp4
            ps_add      tmp9, tmp0, tmp7
            ps_mul      tmp8, tmp8, cc2
            ps_sub      tmp23, tmp0, tmp7
            ps_madd     tmp6, tmp6, cc2c6a, tmp8
            psq_st      tmp9, 0(out0), 0, 6
            ps_sub      tmp6, tmp6, tmp7
            ps_msub     tmp4, tmp4, cc2c6s, tmp8
            psq_st      tmp23, 24(out1), 0, 6
            ps_add      tmp9, tmp1, tmp6
            ps_msub     tmp5, tmp5, cc4, tmp6
            ps_sub      tmp22, tmp1, tmp6
            psq_st      tmp9, 8(out0), 0, 6
            ps_add      tmp8, tmp2, tmp5
            ps_add      tmp4, tmp4, tmp5
            psq_st      tmp22, 16(out1), 0, 6
            psq_st      tmp8, 16(out0), 0, 6
            ps_sub      tmp9, tmp3, tmp4
            ps_add      tmp20, tmp3, tmp4
            psq_st      tmp9, 24(out0), 0, 6
            ps_sub      tmp21, tmp2, tmp5
            psq_st      tmp20, 0(out1), 0, 6
            psq_st      tmp21, 8(out1), 0, 6
        }
        // clang-format on
    }
}

static void __THPInverseDCTY8(register THPCoeff* in, register u32 xPos) {
    register f32* q;
    register f32* ws;
    register f32 tmp0, tmp1, tmp2, tmp3, tmp4, tmp5, tmp6, tmp7, tmp8, tmp9;
    register f32 tmp10, tmp11, tmp12, tmp13;
    register f32 tmp20, tmp21, tmp22, tmp23;
    register f32 cc4 = 1.414213562F;
    register f32 cc2 = 1.847759065F;
    register f32 cc2c6s = 1.082392200F;
    register f32 cc2c6a = -2.613125930F;
    register f32 bias = 1024.0F;

    q  = Gq;
    ws = &__THPIDCTWorkspace[0] - 2;

    {
        register u32 itmp0, itmp1, itmp2, itmp3;

        // clang-format off
        asm {
            li          itmp2, 8
            mtctr       itmp2

        _loopHead0:
            psq_l       tmp10, 0(in), 0, 5
            psq_l       tmp11, 0(q), 0, 0
            lwz         itmp0, 12(in)
            lwz         itmp3, 8(in)
            ps_mul      tmp10, tmp10, tmp11
            lwz         itmp1, 4(in)
            lhz         itmp2, 2(in)
            or          itmp0, itmp0, itmp3

        _loopHead1:
            cmpwi       itmp0, 0
            bne         _regularIDCT
            ps_merge00  tmp0, tmp10, tmp10
            cmpwi       itmp1, 0
            psq_st      tmp0, 8(ws), 0, 0
            bne         _halfIDCT
            psq_st      tmp0, 16(ws), 0, 0
            cmpwi       itmp2, 0
            psq_st      tmp0, 24(ws), 0, 0
            bne         _quarterIDCT
            addi        q, q, 8*sizeof(f32)
            psq_stu     tmp0, 32(ws), 0, 0
            addi        in, in, 8*sizeof(THPCoeff)
            bdnz        _loopHead0
            b           _loopEnd

        _quarterIDCT:
            ps_msub     tmp2, tmp10, cc2, tmp10
            addi        in, in, 8*sizeof(THPCoeff)
            ps_merge00  tmp9, tmp10, tmp10
            addi        q, q, 8*sizeof(f32)
            ps_sub      tmp1, cc2, cc2c6s
            lwz         itmp1, 4(in)
            ps_msub     tmp3, tmp10, cc4, tmp2
            lhz         itmp2, 2(in)
            ps_merge11  tmp5, tmp10, tmp2
            psq_l       tmp11, 0(q), 0, 0
            ps_nmsub    tmp4, tmp10, tmp1, tmp3
            ps_add      tmp7, tmp9, tmp5
            psq_l       tmp10, 0(in), 0, 5
            ps_merge11  tmp6, tmp3, tmp4
            ps_sub      tmp5, tmp9, tmp5
            lwz         itmp0, 12(in)
            ps_add      tmp8, tmp9, tmp6
            lwz         itmp3, 8(in)
            ps_sub      tmp6, tmp9, tmp6
            psq_stu     tmp7, 8(ws), 0, 0
            ps_merge10  tmp6, tmp6, tmp6
            psq_stu     tmp8, 8(ws), 0, 0
            ps_merge10  tmp5, tmp5, tmp5
            or          itmp0, itmp0, itmp3
            psq_stu     tmp6, 8(ws), 0, 0
            ps_mul      tmp10, tmp10, tmp11
            psq_stu     tmp5, 8(ws), 0, 0
            bdnz        _loopHead1
            b           _loopEnd

        _halfIDCT:
            psq_l       tmp1, 4(in), 0, 5
            psq_l       tmp9, 8(q), 0, 0
            addi        in, in, 8*sizeof(THPCoeff)
            ps_mul      tmp1, tmp1, tmp9
            addi        q, q, 8*sizeof(f32)
            ps_sub      tmp3, tmp10, tmp1
            ps_add      tmp2, tmp10, tmp1
            lwz         itmp0, 12(in)
            ps_madd     tmp4, tmp1, cc4, tmp3
            ps_nmsub    tmp5, tmp1, cc4, tmp2
            ps_mul      tmp8, tmp3, cc2
            ps_merge00  tmp4, tmp2, tmp4
            lwz         itmp3, 8(in)
            ps_nmsub    tmp6, tmp1, cc2c6a, tmp8
            ps_merge00  tmp5, tmp5, tmp3
            lwz         itmp1, 4(in)
            ps_sub      tmp6, tmp6, tmp2
            ps_nmsub    tmp7, tmp10, cc2c6s, tmp8
            lhz         itmp2, 2(in)
            ps_merge11  tmp2, tmp2, tmp6
            ps_msub     tmp8, tmp3, cc4, tmp6
            psq_l       tmp10, 0(in), 0, 5
            ps_add      tmp9, tmp4, tmp2
            ps_sub      tmp7, tmp7, tmp8
            psq_l       tmp11, 0(q), 0, 0
            ps_merge11  tmp3, tmp8, tmp7
            ps_sub      tmp4, tmp4, tmp2
            psq_stu     tmp9, 8(ws), 0, 0
            ps_add      tmp0, tmp5, tmp3
            ps_sub      tmp1, tmp5, tmp3
            or          itmp0, itmp0, itmp3
            psq_stu     tmp0, 8(ws), 0, 0
            ps_merge10  tmp1, tmp1, tmp1
            ps_merge10  tmp4, tmp4, tmp4
            psq_stu     tmp1, 8(ws), 0, 0
            ps_mul      tmp10, tmp10, tmp11
            psq_stu     tmp4, 8(ws), 0, 0
            bdnz        _loopHead1
            b           _loopEnd

        _regularIDCT:
            psq_l       tmp9, 4(in), 0, 5
            psq_l       tmp5, 8(q), 0, 0
            ps_mul      tmp9, tmp9, tmp5
            psq_l       tmp2, 8(in), 0, 5
            psq_l       tmp6, 16(q), 0, 0
            ps_merge01  tmp0, tmp10, tmp9
            psq_l       tmp3, 12(in), 0, 5
            ps_merge01  tmp1, tmp9, tmp10
            psq_l       tmp7, 24(q), 0, 0
            addi        in, in, 8*sizeof(THPCoeff)
            ps_madd     tmp4, tmp2, tmp6, tmp0
            ps_nmsub    tmp5, tmp2, tmp6, tmp0
            ps_madd     tmp6, tmp3, tmp7, tmp1
            ps_nmsub    tmp7, tmp3, tmp7, tmp1
            addi        q, q, 8*sizeof(f32)
            ps_add      tmp0, tmp4, tmp6
            ps_sub      tmp3, tmp4, tmp6
            ps_msub     tmp2, tmp7, cc4, tmp6
            lwz         itmp0, 12(in)
            ps_sub      tmp8, tmp7, tmp5
            ps_add      tmp1, tmp5, tmp2
            ps_sub      tmp2, tmp5, tmp2
            ps_mul      tmp8, tmp8, cc2
            lwz         itmp3, 8(in)
            ps_merge00  tmp1, tmp0, tmp1
            ps_nmsub    tmp6, tmp5, cc2c6a, tmp8
            ps_msub     tmp4, tmp7, cc2c6s, tmp8
            lwz         itmp1, 4(in)
            ps_sub      tmp6, tmp6, tmp0
            ps_merge00  tmp2, tmp2, tmp3
            lhz         itmp2, 2(in)
            ps_madd     tmp5, tmp3, cc4, tmp6
            ps_merge11  tmp7, tmp0, tmp6
            psq_l       tmp10, 0(in), 0, 5
            ps_sub      tmp4, tmp4, tmp5
            ps_add      tmp3, tmp1, tmp7
            psq_l       tmp11, 0(q), 0, 0
            ps_merge11  tmp4, tmp5, tmp4
            ps_sub      tmp0, tmp1, tmp7
            ps_mul      tmp10, tmp10, tmp11
            ps_add      tmp5, tmp2, tmp4
            ps_sub      tmp6, tmp2, tmp4
            ps_merge10  tmp5, tmp5, tmp5
            psq_stu     tmp3, 8(ws), 0, 0
            ps_merge10  tmp0, tmp0, tmp0
            psq_stu     tmp6, 8(ws), 0, 0
            psq_stu     tmp5, 8(ws), 0, 0
            or          itmp0, itmp0, itmp3
            psq_stu     tmp0, 8(ws), 0, 0
            bdnz        _loopHead1

        _loopEnd:

        }
        // clang-format on

    }

    ws = &__THPIDCTWorkspace[0];

    {
        register THPSample *obase = Gbase;
        register u32 wid = Gwid;

        register u32 itmp0, off0, off1;
        register THPSample *out0, *out1;

        // clang-format off
        asm {
            psq_l       tmp10, 8*0*sizeof(f32)(ws), 0, 0
            slwi off0, wid, 3;
            psq_l       tmp11, 8*4*sizeof(f32)(ws), 0, 0
            slwi        xPos, xPos, 2
            psq_l       tmp12, 8*2*sizeof(f32)(ws), 0, 0
            slwi        off1, wid, 2
            ps_add      tmp6, tmp10, tmp11
            add         off0, off0, xPos
            psq_l       tmp13, 8*6*sizeof(f32)(ws), 0, 0
            ps_sub      tmp8, tmp10, tmp11
            add         off1, off0, off1
            ps_add      tmp6, tmp6, bias
            li          itmp0, 3
            ps_add      tmp7, tmp12, tmp13
            add         out0, obase, off0
            ps_sub      tmp9, tmp12, tmp13
            ps_add      tmp0, tmp6, tmp7
            add         out1, obase, off1
            ps_add      tmp8, tmp8, bias
            mtctr       itmp0

        _loopHead10:
            psq_l       tmp4, 8*1*sizeof(f32)(ws), 0, 0
            ps_msub     tmp9, tmp9, cc4, tmp7
            psq_l       tmp5, 8*3*sizeof(f32)(ws), 0, 0
            ps_sub      tmp3, tmp6, tmp7
            ps_add      tmp1, tmp8, tmp9
            psq_l       tmp6, 8*5*sizeof(f32)(ws), 0, 0
            ps_sub      tmp2, tmp8, tmp9
            psq_l       tmp7, 8*7*sizeof(f32)(ws), 0, 0
            ps_add      tmp8, tmp6, tmp5
            ps_sub      tmp6, tmp6, tmp5
            addi        ws, ws, 2*sizeof(f32)
            ps_add      tmp9, tmp4, tmp7
            ps_sub      tmp4, tmp4, tmp7
            psq_l       tmp10, 8*0*sizeof(f32)(ws), 0, 0
            ps_add      tmp7, tmp9, tmp8
            ps_sub      tmp5, tmp9, tmp8
            ps_add      tmp8, tmp6, tmp4
            psq_l       tmp11, 8*4*sizeof(f32)(ws), 0, 0
            ps_add      tmp9, tmp0, tmp7
            ps_mul      tmp8, tmp8, cc2
            psq_l       tmp12, 8*2*sizeof(f32)(ws), 0, 0
            ps_sub      tmp23, tmp0, tmp7
            ps_madd     tmp6, tmp6, cc2c6a, tmp8
            psq_l       tmp13, 8*6*sizeof(f32)(ws), 0, 0
            ps_sub      tmp6, tmp6, tmp7
            addi        off0, off0, 2*sizeof(THPSample)
            psq_st      tmp9, 0(out0), 0, 6
            ps_msub     tmp4, tmp4, cc2c6s, tmp8
            ps_add      tmp9, tmp1, tmp6
            ps_msub     tmp5, tmp5, cc4, tmp6
            ps_sub      tmp22, tmp1, tmp6
            psq_st      tmp9, 8(out0), 0, 6
            ps_add      tmp8, tmp2, tmp5
            ps_add      tmp4, tmp4, tmp5
            psq_st      tmp8, 16(out0), 0, 6
            addi        off1, off1, 2*sizeof(THPSample)
            ps_sub      tmp9, tmp3, tmp4
            ps_add      tmp20, tmp3, tmp4
            psq_st      tmp9, 24(out0), 0, 6
            ps_sub      tmp21, tmp2, tmp5
            ps_add      tmp6, tmp10, tmp11
            psq_st      tmp20, 0(out1), 0, 6
            ps_sub      tmp8, tmp10, tmp11
            ps_add      tmp6, tmp6, bias
            psq_st      tmp21, 8(out1), 0, 6
            ps_add      tmp7, tmp12, tmp13
            ps_sub      tmp9, tmp12, tmp13
            psq_st      tmp22, 16(out1), 0, 6
            add         out0, obase, off0
            ps_add      tmp0, tmp6, tmp7
            psq_st      tmp23, 24(out1), 0, 6
            ps_add      tmp8, tmp8, bias
            add         out1, obase, off1

            bdnz        _loopHead10
            psq_l       tmp4, 8*1*sizeof(f32)(ws), 0, 0
            ps_msub     tmp9, tmp9, cc4, tmp7
            psq_l       tmp5, 8*3*sizeof(f32)(ws), 0, 0
            ps_sub      tmp3, tmp6, tmp7
            ps_add      tmp1, tmp8, tmp9
            psq_l       tmp6, 8*5*sizeof(f32)(ws), 0, 0
            ps_sub      tmp2, tmp8, tmp9
            psq_l       tmp7, 8*7*sizeof(f32)(ws), 0, 0
            ps_add      tmp8, tmp6, tmp5
            ps_sub      tmp6, tmp6, tmp5
            ps_add      tmp9, tmp4, tmp7
            ps_sub      tmp4, tmp4, tmp7
            ps_add      tmp7, tmp9, tmp8
            ps_sub      tmp5, tmp9, tmp8
            ps_add      tmp8, tmp6, tmp4
            ps_add      tmp9, tmp0, tmp7
            ps_mul      tmp8, tmp8, cc2
            ps_sub      tmp23, tmp0, tmp7
            ps_madd     tmp6, tmp6, cc2c6a, tmp8
            psq_st      tmp9, 0(out0), 0, 6
            ps_sub      tmp6, tmp6, tmp7
            ps_msub     tmp4, tmp4, cc2c6s, tmp8
            psq_st      tmp23, 24(out1), 0, 6
            ps_add      tmp9, tmp1, tmp6
            ps_msub     tmp5, tmp5, cc4, tmp6
            ps_sub      tmp22, tmp1, tmp6
            psq_st      tmp9, 8(out0), 0, 6
            ps_add      tmp8, tmp2, tmp5
            ps_add      tmp4, tmp4, tmp5
            psq_st      tmp8, 16(out0), 0, 6
            ps_sub      tmp9, tmp3, tmp4
            psq_st      tmp22, 16(out1), 0, 6
            ps_add      tmp20, tmp3, tmp4
            psq_st      tmp9, 24(out0), 0, 6
            ps_sub      tmp21, tmp2, tmp5
            psq_st      tmp20, 0(out1), 0, 6
            psq_st      tmp21, 8(out1), 0, 6

        }
        // clang-format on
    }
}

static void __THPDecompressiMCURow640x480(void) {
    u8 num;
    u32 xPos;
    THPComponent* comp;

    LCQueueWait(3);

    for (num = 0; num < __THPInfo->xMCU; num++) {
        __THPHuffDecodeDCTCompY(__THPInfo, __THPMCUBuffer[0]);
        __THPHuffDecodeDCTCompY(__THPInfo, __THPMCUBuffer[1]);
        __THPHuffDecodeDCTCompY(__THPInfo, __THPMCUBuffer[2]);
        __THPHuffDecodeDCTCompY(__THPInfo, __THPMCUBuffer[3]);
        __THPHuffDecodeDCTCompU(__THPInfo, __THPMCUBuffer[4]);
        __THPHuffDecodeDCTCompV(__THPInfo, __THPMCUBuffer[5]);

        comp = &__THPInfo->components[0];
        Gbase = __THPLCWork640[0];
        xPos = (u32)(num * 16);
        Gwid = 640;
        Gq = __THPInfo->quantTabs[comp->quantizationTableSelector];
        __THPInverseDCTNoYPos(__THPMCUBuffer[0], xPos);
        __THPInverseDCTNoYPos(__THPMCUBuffer[1], xPos + 8);
        __THPInverseDCTY8(__THPMCUBuffer[2], xPos);
        __THPInverseDCTY8(__THPMCUBuffer[3], xPos + 8);

        comp = &__THPInfo->components[1];
        Gbase = __THPLCWork640[1];
        xPos /= 2;
        Gwid = 320;
        Gq = __THPInfo->quantTabs[comp->quantizationTableSelector];
        __THPInverseDCTNoYPos(__THPMCUBuffer[4], xPos);

        comp = &__THPInfo->components[2];
        Gbase = __THPLCWork640[2];
        Gq = __THPInfo->quantTabs[comp->quantizationTableSelector];
        __THPInverseDCTNoYPos(__THPMCUBuffer[5], xPos);

        if (__THPInfo->RST != 0) {
            __THPInfo->currMCU--;
            if (__THPInfo->currMCU == 0) {
                __THPInfo->currMCU = __THPInfo->nMCU;
                __THPInfo->cnt = 1 + ((__THPInfo->cnt + 6) & 0xFFFFFFF8);

                if (__THPInfo->cnt > 32) {
                    __THPInfo->cnt = 33;
                }

                __THPInfo->components[0].predDC = 0;
                __THPInfo->components[1].predDC = 0;
                __THPInfo->components[2].predDC = 0;
            }
        }
    }

    LCStoreData(__THPInfo->dLC[0], __THPLCWork640[0], 0x2800);
    LCStoreData(__THPInfo->dLC[1], __THPLCWork640[1], 0xA00);
    LCStoreData(__THPInfo->dLC[2], __THPLCWork640[2], 0xA00);

    __THPInfo->dLC[0] += 0x2800;
    __THPInfo->dLC[1] += 0xA00;
    __THPInfo->dLC[2] += 0xA00;
}

static void __THPDecompressiMCURowNxN(void) {
    u8 num;
    u32 xPos;
    u32 width;
    THPComponent* comp;

    width = __THPInfo->xPixelSize;
    LCQueueWait(3);

    for (num = 0; num < __THPInfo->xMCU; num++) {
        __THPHuffDecodeDCTCompY(__THPInfo, __THPMCUBuffer[0]);
        __THPHuffDecodeDCTCompY(__THPInfo, __THPMCUBuffer[1]);
        __THPHuffDecodeDCTCompY(__THPInfo, __THPMCUBuffer[2]);
        __THPHuffDecodeDCTCompY(__THPInfo, __THPMCUBuffer[3]);
        __THPHuffDecodeDCTCompU(__THPInfo, __THPMCUBuffer[4]);
        __THPHuffDecodeDCTCompV(__THPInfo, __THPMCUBuffer[5]);

        comp = &__THPInfo->components[0];
        Gbase = __THPLCWork640[0];
        xPos = (u32)(num * 16);
        Gwid = width;
        Gq = __THPInfo->quantTabs[comp->quantizationTableSelector];
        __THPInverseDCTNoYPos(__THPMCUBuffer[0], xPos);
        __THPInverseDCTNoYPos(__THPMCUBuffer[1], xPos + 8);
        __THPInverseDCTY8(__THPMCUBuffer[2], xPos);
        __THPInverseDCTY8(__THPMCUBuffer[3], xPos + 8);

        comp = &__THPInfo->components[1];
        Gbase = __THPLCWork640[1];
        xPos /= 2;
        Gwid = width / 2;
        Gq = __THPInfo->quantTabs[comp->quantizationTableSelector];
        __THPInverseDCTNoYPos(__THPMCUBuffer[4], xPos);

        comp = &__THPInfo->components[2];
        Gbase = __THPLCWork640[2];
        Gq = __THPInfo->quantTabs[comp->quantizationTableSelector];
        __THPInverseDCTNoYPos(__THPMCUBuffer[5], xPos);

        if (__THPInfo->RST != 0) {
            __THPInfo->currMCU--;
            if (__THPInfo->currMCU == 0) {
                __THPInfo->currMCU = __THPInfo->nMCU;
                __THPInfo->cnt = 1 + ((__THPInfo->cnt + 6) & 0xFFFFFFF8);

                if (__THPInfo->cnt > 32) {
                    __THPInfo->cnt = 33;
                }

                __THPInfo->components[0].predDC = 0;
                __THPInfo->components[1].predDC = 0;
                __THPInfo->components[2].predDC = 0;
            }
        }
    }

    LCStoreData(__THPInfo->dLC[0], __THPLCWork640[0], 4 * 64 * (width / 16));
    LCStoreData(__THPInfo->dLC[1], __THPLCWork640[1], 64 * (width / 16));
    LCStoreData(__THPInfo->dLC[2], __THPLCWork640[2], 64 * (width / 16));

    __THPInfo->dLC[0] += 4 * 64 * (width / 16);
    __THPInfo->dLC[1] += 64 * (width / 16);
    __THPInfo->dLC[2] += 64 * (width / 16);
}

// Decodes the next Huffman code. The first five bits are looked up in a table, longer codes are read bit by bit. cnt is the
// number of the next bit of the current word, from 1 to 32, and 33 after the last one.
static inline s32 __THPHuffDecodeTab(register THPFileInfo* info, register THPHuffmanTab* h) {
    register s32 code;
    register u32 cnt;
    register u32 cb;
    register u32 increment;
    register s32 tmp;

    // clang-format off
    asm {
            lwz         cnt, THPFileInfo.cnt(info)
            addi        code, cnt, 4
            lwz         cb, THPFileInfo.currByte(info)
            cmpwi       cnt, 28
            rlwnm       tmp, cb, code, 27, 31
            addi        increment, h, THPHuffmanTab.increment
            bgt         _notEnoughBits

            lbzx        code, h, tmp
            lbzx        increment, increment, tmp
            cmpwi       code, 0xFF
            beq         _moreThan5Bits
            add         cnt, cnt, increment
            stw         cnt, THPFileInfo.cnt(info)
    }
    // clang-format on
    return code;

    {
        register s32* maxCodePtr;
        register u32 maxCode;

        // clang-format off
        asm {
        _moreThan5Bits:
            addi        maxCodePtr, h, THPHuffmanTab.maxCode + 20
            li          code, 5
            addi        cnt, cnt, 5

        _nextBit:
            cmpwi       cnt, 33
            slwi        tmp, tmp, 1
            beq         _nextWord
            rlwnm       increment, cb, cnt, 31, 31
            lwzu        maxCode, 4(maxCodePtr)
            or          tmp, tmp, increment
            addi        cnt, cnt, 1
            b           _compare

        _nextWord:
            lwz         increment, THPFileInfo.c(info)
            li          cnt, 1
            lwzu        cb, 4(increment)
            lwzu        maxCode, 4(maxCodePtr)
            rlwimi      tmp, cb, 1, 31, 31
            stw         increment, THPFileInfo.c(info)
            stw         cb, THPFileInfo.currByte(info)
            b           _compareInNextWord

        _nextBitInNextWord:
            slwi        tmp, tmp, 1
            rlwnm       increment, cb, cnt, 31, 31
            lwzu        maxCode, 4(maxCodePtr)
            or          tmp, tmp, increment

        _compareInNextWord:
            cmpw        tmp, maxCode
            addi        cnt, cnt, 1
            addi        code, code, 1
            bgt         _nextBitInNextWord
            b           _found

        _compare:
            cmpw        tmp, maxCode
            addi        code, code, 1
            bgt         _nextBit
        }
        // clang-format on
    }

_found:
    info->cnt = cnt;
    return h->Vij[(s32)(tmp + h->valPtr[code])];

    // clang-format off
    asm {
        _notEnoughBits:
            cmpwi       cnt, 33
            lwz         tmp, THPFileInfo.c(info)
            beq         _noBits
            cmpwi       cnt, 32
            rlwnm       code, cb, code, 27, 31
            beq         _oneBit

            lbzx        tmp, h, code
            lbzx        increment, increment, code
            cmpwi       tmp, 0xFF
            add         code, cnt, increment
            beq         _readToEndOfWord
            cmpwi       code, 33
            stw         code, THPFileInfo.cnt(info)
            bgt         _readToEndOfWord
    }
    // clang-format on
    return tmp;

    // clang-format off
    asm {
        _oneBit:
            lwzu        cb, 4(tmp)
            stw         tmp, THPFileInfo.c(info)
            rlwimi      code, cb, 4, 28, 31
            lbzx        tmp, h, code
            lbzx        increment, increment, code
            cmpwi       tmp, 0xFF
            stw         increment, THPFileInfo.cnt(info)
            stw         cb, THPFileInfo.currByte(info)
            beq         _oneBitLongCode
    }
    // clang-format on
    return tmp;

    {
        register s32* maxCodePtr;
        register u32 maxCode;

        // clang-format off
        asm {
        _oneBitLongCode:
            slwi        tmp, code, 27
            addi        maxCodePtr, h, THPHuffmanTab.maxCode + 20
            rlwimi      tmp, cb, 31, 1, 31
            li          cnt, 5

        _oneBitNextBit:
            subfic      cb, cnt, 31
            lwzu        maxCode, 4(maxCodePtr)
            srw         code, tmp, cb
            addi        cnt, cnt, 1
            cmpw        code, maxCode
            bgt         _oneBitNextBit
        }
        // clang-format on
    }

    info->cnt = cnt;
_foundInWord:
    return h->Vij[(s32)(code + h->valPtr[cnt])];

    // clang-format off
    asm {
        _noBits:
            lwzu        cb, 4(tmp)
            stw         tmp, THPFileInfo.c(info)
            srwi        code, cb, 27
            lbzx        cnt, h, code
            lbzx        increment, increment, code
            cmpwi       cnt, 0xFF
            stw         cb, THPFileInfo.currByte(info)
            addi        increment, increment, 1
            beq         _noBitsLongCode
            stw         increment, THPFileInfo.cnt(info)
    }
    // clang-format on
    return cnt;

_noBitsLongCode:
    cnt = 5;
    do {
        // clang-format off
        asm {
            subfic      tmp, cnt, 31
            addi        cnt, cnt, 1
            srw         code, cb, tmp
        }
        // clang-format on
    } while (code > h->maxCode[cnt]);
    info->cnt = cnt + 1;
    goto _foundInWord;

_readToEndOfWord:
    {
        // Later the address of the entry of maxCode
        register u32 mask = 0xFFFFFFFF << (33 - cnt);
        register u32 maxCode;

        // clang-format off
        asm {
            lwz         tmp, THPFileInfo.c(info)
            andc        code, cb, mask
            addi        mask, h, THPHuffmanTab.maxCode
            subfic      maxCode, cnt, 33
            lwzu        cb, 4(tmp)
            addi        cnt, maxCode, 1
            slwi        maxCode, maxCode, 2
            stw         cb, THPFileInfo.currByte(info)
            add         mask, mask, maxCode
            slwi        code, code, 1
            stw         tmp, THPFileInfo.c(info)
            rlwimi      code, cb, 1, 31, 31
            li          tmp, 2
            lwzu        maxCode, 4(mask)
            b           _compareLast

        _nextBitLast:
            slwi        code, code, 1
            lwzu        maxCode, 4(mask)
            add         code, code, increment
            addi        tmp, tmp, 1
            addi        cnt, cnt, 1

        _compareLast:
            cmpw        code, maxCode
            rlwnm       increment, cb, tmp, 31, 31
            bgt         _nextBitLast
        }
        // clang-format on
    }

    info->cnt = tmp;
    return h->Vij[(s32)(code + h->valPtr[cnt])];
}

static void __THPHuffDecodeDCTCompY(register THPFileInfo* info, THPCoeff* block) {
    {
        register s32 t;
        register THPCoeff diff;

        __dcbz(block, 0);
        t = __THPHuffDecodeTab(info, Ydchuff);
        __dcbz(block, 32);
        diff = 0;
        __dcbz(block, 64);

        if (t) {
            register s32 v;
            register u32 cb;
            register u32 cnt;
            register u32 cnt33;
            register u32 tmp;
            register u32 cnt1;
            register u32 tmp1;

            // clang-format off
            asm {
            lwz         cnt, THPFileInfo.cnt(info)
            subfic      cnt33, cnt, 33
            lwz         cb, THPFileInfo.currByte(info)
            subfc.      tmp, cnt33, t
            subi        cnt1, cnt, 1
            bgt         _notEnoughBitsDC

            add         v, cnt, t
            stw         v, THPFileInfo.cnt(info)
            slw         cnt, cb, cnt1
            subfic      v, t, 32
            srw         diff, cnt, v
            b           _doneDC

        _notEnoughBitsDC:
            slw         v, cb, cnt1
            lwz         tmp1, THPFileInfo.c(info)
            lwzu        cb, 4(tmp1)
            addi        tmp, tmp, 1
            stw         cb, THPFileInfo.currByte(info)
            srw         cb, cb, cnt33
            stw         tmp1, THPFileInfo.c(info)
            add         v, cb, v
            stw         tmp, THPFileInfo.cnt(info)
            subfic      tmp, t, 32
            srw         diff, v, tmp

        _doneDC:
            }
            // clang-format on

            if (__cntlzw(diff) > 32 - t) {
                diff += (0xFFFFFFFF << t) + 1;
            }
        }

        __dcbz(block, 96);
        info->components[0].predDC += diff;
        block[0] = info->components[0].predDC;
    }

    {
        register s32 k;
        register s32 code;
        register u32 cnt;
        register u32 cb;
        register u32 increment;
        register s32 tmp;
        register THPHuffmanTab* h = Yachuff;

        // clang-format off
        asm {
            lwz         cnt, THPFileInfo.cnt(info)
            addi        increment, h, THPHuffmanTab.increment
            lwz         cb, THPFileInfo.currByte(info)
        }
        // clang-format on

        for (k = 1; k < 64; k++) {
            register s32 ssss;
            register s32 rrrr;

            // clang-format off
            asm {
            addi        code, cnt, 4
            cmpwi       cnt, 28
            rlwnm       tmp, cb, code, 27, 31
            bgt         _notEnoughBits

            lbzx        ssss, h, tmp
            lbzx        code, increment, tmp
            cmpwi       ssss, 0xFF
            beq         _moreThan5Bits
            add         cnt, cnt, code
            b           _decoded
            }
            // clang-format on

            {
                register s32* maxCodePtr;
                register u32 maxCode;

                // clang-format off
                asm {
        _moreThan5Bits:
            addi        maxCodePtr, h, THPHuffmanTab.maxCode + 20
            li          code, 5
            addi        cnt, cnt, 5

        _nextBit:
            cmpwi       cnt, 33
            slwi        tmp, tmp, 1
            beq         _nextWord
            rlwnm       ssss, cb, cnt, 31, 31
            lwzu        maxCode, 4(maxCodePtr)
            or          tmp, tmp, ssss
            addi        cnt, cnt, 1
            b           _compare

        _nextWord:
            lwz         ssss, THPFileInfo.c(info)
            li          cnt, 1
            lwzu        cb, 4(ssss)
            lwzu        maxCode, 4(maxCodePtr)
            rlwimi      tmp, cb, 1, 31, 31
            stw         ssss, THPFileInfo.c(info)
            b           _compareInNextWord

        _nextBitInNextWord:
            slwi        tmp, tmp, 1
            rlwnm       ssss, cb, cnt, 31, 31
            lwzu        maxCode, 4(maxCodePtr)
            or          tmp, tmp, ssss

        _compareInNextWord:
            cmpw        tmp, maxCode
            addi        cnt, cnt, 1
            addi        code, code, 1
            bgt         _nextBitInNextWord
            b           _found

        _compare:
            cmpw        tmp, maxCode
            addi        code, code, 1
            bgt         _nextBit
                }
                // clang-format on
            }

        _found:
            ssss = h->Vij[(s32)(tmp + h->valPtr[code])];
            goto _decoded;

            // clang-format off
            asm {
        _notEnoughBits:
            cmpwi       cnt, 33
            lwz         tmp, THPFileInfo.c(info)
            beq         _noBits
            cmpwi       cnt, 32
            rlwnm       code, cb, code, 27, 31
            beq         _oneBit

            lbzx        ssss, h, code
            lbzx        rrrr, increment, code
            cmpwi       ssss, 0xFF
            add         code, cnt, rrrr
            beq         _readToEndOfWord
            cmpwi       code, 33
            bgt         _readToEndOfWord
            mr          cnt, code
            b           _decoded

        _noBits:
            lwzu        cb, 4(tmp)
            stw         tmp, THPFileInfo.c(info)
            srwi        code, cb, 27
            lbzx        ssss, h, code
            lbzx        tmp, increment, code
            cmpwi       ssss, 0xFF
            addi        cnt, tmp, 1
            beq         _noBitsLongCode
            b           _decoded
            }
            // clang-format on

        _noBitsLongCode:
            ssss = 5;
            do {
                // clang-format off
                asm {
            subfic      tmp, ssss, 31
            addi        ssss, ssss, 1
            srw         code, cb, tmp
                }
                // clang-format on
            } while (code > h->maxCode[ssss]);
            cnt = ssss + 1;
            ssss = h->Vij[(s32)(code + h->valPtr[ssss])];
            goto _decoded;

            // clang-format off
            asm {
        _oneBit:
            lwzu        cb, 4(tmp)
            stw         tmp, THPFileInfo.c(info)
            rlwimi      code, cb, 4, 28, 31
            lbzx        ssss, h, code
            lbzx        cnt, increment, code
            cmpwi       ssss, 0xFF
            beq         _oneBitLongCode
            b           _decoded
            }
            // clang-format on

            {
                register s32* maxCodePtr;
                register u32 maxCode;

                // clang-format off
                asm {
        _oneBitLongCode:
            slwi        tmp, code, 27
            addi        maxCodePtr, h, THPHuffmanTab.maxCode + 20
            rlwimi      tmp, cb, 31, 1, 31
            li          cnt, 5

        _oneBitNextBit:
            subfic      ssss, cnt, 31
            lwzu        maxCode, 4(maxCodePtr)
            srw         code, tmp, ssss
            addi        cnt, cnt, 1
            cmpw        code, maxCode
            bgt         _oneBitNextBit
                }
                // clang-format on
            }

            ssss = h->Vij[(s32)(code + h->valPtr[cnt])];
            goto _decoded;

        _readToEndOfWord:
            {
                // Later the address of the entry of maxCode
                register u32 mask = 0xFFFFFFFF << (33 - cnt);
                register u32 maxCode;

                // clang-format off
                asm {
            lwz         tmp, THPFileInfo.c(info)
            andc        code, cb, mask
            addi        mask, h, THPHuffmanTab.maxCode
            subfic      maxCode, cnt, 33
            lwzu        cb, 4(tmp)
            addi        ssss, maxCode, 1
            slwi        maxCode, maxCode, 2
            slwi        code, code, 1
            stw         tmp, THPFileInfo.c(info)
            add         mask, mask, maxCode
            rlwimi      code, cb, 1, 31, 31
            li          cnt, 2
            lwzu        maxCode, 4(mask)
            b           _compareLast

        _nextBitLast:
            slwi        code, code, 1
            lwzu        maxCode, 4(mask)
            add         code, code, rrrr
            addi        cnt, cnt, 1
            addi        ssss, ssss, 1

        _compareLast:
            cmpw        code, maxCode
            rlwnm       rrrr, cb, cnt, 31, 31
            bgt         _nextBitLast
                }
                // clang-format on
            }

            ssss = h->Vij[(s32)(code + h->valPtr[ssss])];

            // clang-format off
            asm {
        _decoded:
            andi.       rrrr, ssss, 15
            srawi       ssss, ssss, 4
            beq         _noValue
            }
            // clang-format on

            {
                register u32 cnt1;
                register s32 v;

                k += ssss;

                // clang-format off
                asm {
            subfic      code, cnt, 33
            subfc.      tmp, code, rrrr
            subi        cnt1, cnt, 1
            bgt         _notEnoughBitsAC

            add         cnt, cnt, rrrr
            slw         v, cb, cnt1
            subfic      cnt1, rrrr, 32
            srw         ssss, v, cnt1
            b           _doneAC

        _notEnoughBitsAC:
            slw         cnt1, cb, cnt1
            lwz         v, THPFileInfo.c(info)
            lwzu        cb, 4(v)
            addi        cnt, tmp, 1
            stw         v, THPFileInfo.c(info)
            srw         v, cb, code
            add         cnt1, v, cnt1
            subfic      tmp, rrrr, 32
            srw         ssss, cnt1, tmp

        _doneAC:
                }
                // clang-format on

                if (__cntlzw(ssss) > 32 - rrrr) {
                    ssss += (0xFFFFFFFF << rrrr) + 1;
                }

                block[__THPJpegNaturalOrder[k]] = (THPCoeff)ssss;
                goto _nextCoefficient;
            }

        _noValue:
            if (ssss != 15) {
                break;
            }
            k += 15;

        _nextCoefficient:;
        }

        info->cnt = cnt;
        info->currByte = cb;
    }
}

static void __THPHuffDecodeDCTCompU(register THPFileInfo* info, THPCoeff* block) {
    register s32 t;
    register THPCoeff diff;
    register s32 v;
    register u32 cb;
    register u32 cnt;
    register u32 cnt33;
    register u32 tmp;
    register u32 cnt1;
    register u32 tmp1;
    register s32 k;
    register s32 ssss;
    register s32 rrrr;

    __dcbz(block, 0);
    t = __THPHuffDecodeTab(info, Udchuff);
    __dcbz(block, 32);
    diff = 0;
    __dcbz(block, 64);

    if (t) {
        // clang-format off
        asm {
            lwz         cnt, THPFileInfo.cnt(info)
            subfic      cnt33, cnt, 33
            lwz         cb, THPFileInfo.currByte(info)
            subfc.       tmp, cnt33, t
            subi        cnt1, cnt, 1
            bgt         _notEnoughBitsDC

            add         v, cnt, t
            stw         v, THPFileInfo.cnt(info)
            slw         cnt, cb, cnt1
            subfic      v, t, 32
            srw         diff, cnt, v
            b           _doneDC

        _notEnoughBitsDC:
            slw         v, cb, cnt1
            lwz         tmp1, THPFileInfo.c(info)
            lwzu        cb, 4(tmp1)
            addi        tmp, tmp, 1
            stw         cb, THPFileInfo.currByte(info)
            srw         cb, cb, cnt33
            stw         tmp1, THPFileInfo.c(info)
            add         v, cb, v
            stw         tmp, THPFileInfo.cnt(info)
            subfic      tmp, t, 32
            srw         diff, v, tmp

        _doneDC:
        }
        // clang-format on

        if (__cntlzw(diff) > 32 - t) {
            diff += (0xFFFFFFFF << t) + 1;
        }
    }

    __dcbz(block, 96);
    info->components[1].predDC += diff;
    block[0] = info->components[1].predDC;

    for (k = 1; k < 64; k++) {
        t = __THPHuffDecodeTab(info, Uachuff);
        rrrr = t >> 4;
        ssss = t & 15;

        if (ssss) {
            k += rrrr;

            // clang-format off
            asm {
            lwz         cnt, THPFileInfo.cnt(info)
            subfic      cnt33, cnt, 33
            lwz         cb, THPFileInfo.currByte(info)
            subf.       tmp, cnt33, ssss
            subi        cnt1, cnt, 1
            bgt         _notEnoughBitsAC

            add         v, cnt, ssss
            stw         v, THPFileInfo.cnt(info)
            slw         cnt, cb, cnt1
            subfic      v, ssss, 32
            srw         rrrr, cnt, v
            b           _doneAC

        _notEnoughBitsAC:
            slw         v, cb, cnt1
            lwz         tmp1, THPFileInfo.c(info)
            lwzu        cb, 4(tmp1)
            addi        tmp, tmp, 1
            stw         cb, THPFileInfo.currByte(info)
            srw         cb, cb, cnt33
            stw         tmp1, THPFileInfo.c(info)
            add         v, cb, v
            stw         tmp, THPFileInfo.cnt(info)
            subfic      tmp, ssss, 32
            srw         rrrr, v, tmp

        _doneAC:
            }
            // clang-format on

            if (__cntlzw(rrrr) > 32 - ssss) {
                rrrr += (0xFFFFFFFF << ssss) + 1;
            }

            block[__THPJpegNaturalOrder[k]] = (THPCoeff)rrrr;
        } else {
            if (rrrr != 15) {
                break;
            }
            k += 15;
        }
    }
}

static void __THPHuffDecodeDCTCompV(register THPFileInfo* info, THPCoeff* block) {
    register s32 t;
    register THPCoeff diff;
    register s32 v;
    register u32 cb;
    register u32 cnt;
    register u32 cnt33;
    register u32 tmp;
    register u32 cnt1;
    register u32 tmp1;
    register s32 k;
    register s32 ssss;
    register s32 rrrr;

    __dcbz(block, 0);
    t = __THPHuffDecodeTab(info, Vdchuff);
    __dcbz(block, 32);
    diff = 0;
    __dcbz(block, 64);

    if (t) {
        // clang-format off
        asm {
            lwz         cnt, THPFileInfo.cnt(info)
            subfic      cnt33, cnt, 33
            lwz         cb, THPFileInfo.currByte(info)
            subf.        tmp, cnt33, t
            subi        cnt1, cnt, 1
            bgt         _notEnoughBitsDC

            add         v, cnt, t
            stw         v, THPFileInfo.cnt(info)
            slw         cnt, cb, cnt1
            subfic      v, t, 32
            srw         diff, cnt, v
            b           _doneDC

        _notEnoughBitsDC:
            slw         v, cb, cnt1
            lwz         tmp1, THPFileInfo.c(info)
            lwzu        cb, 4(tmp1)
            addi        tmp, tmp, 1
            stw         cb, THPFileInfo.currByte(info)
            srw         cb, cb, cnt33
            stw         tmp1, THPFileInfo.c(info)
            add         v, cb, v
            stw         tmp, THPFileInfo.cnt(info)
            subfic      tmp, t, 32
            srw         diff, v, tmp

        _doneDC:
        }
        // clang-format on

        if (__cntlzw(diff) > 32 - t) {
            diff += (0xFFFFFFFF << t) + 1;
        }
    }

    __dcbz(block, 96);
    info->components[2].predDC += diff;
    block[0] = info->components[2].predDC;

    for (k = 1; k < 64; k++) {
        t = __THPHuffDecodeTab(info, Vachuff);
        rrrr = t >> 4;
        ssss = t & 15;

        if (ssss) {
            k += rrrr;

            // clang-format off
            asm {
            lwz         cnt, THPFileInfo.cnt(info)
            subfic      cnt33, cnt, 33
            lwz         cb, THPFileInfo.currByte(info)
            subf.       tmp, cnt33, ssss
            subi        cnt1, cnt, 1
            bgt         _notEnoughBitsAC

            add         v, cnt, ssss
            stw         v, THPFileInfo.cnt(info)
            slw         cnt, cb, cnt1
            subfic      v, ssss, 32
            srw         rrrr, cnt, v
            b           _doneAC

        _notEnoughBitsAC:
            slw         v, cb, cnt1
            lwz         tmp1, THPFileInfo.c(info)
            lwzu        cb, 4(tmp1)
            addi        tmp, tmp, 1
            stw         cb, THPFileInfo.currByte(info)
            srw         cb, cb, cnt33
            stw         tmp1, THPFileInfo.c(info)
            add         v, cb, v
            stw         tmp, THPFileInfo.cnt(info)
            subfic      tmp, ssss, 32
            srw         rrrr, v, tmp

        _doneAC:
            }
            // clang-format on

            if (__cntlzw(rrrr) > 32 - ssss) {
                rrrr += (0xFFFFFFFF << ssss) + 1;
            }

            block[__THPJpegNaturalOrder[k]] = (THPCoeff)rrrr;
        } else {
            if (rrrr != 15) {
                break;
            }
            k += 15;
        }
    }
}

BOOL THPInit(void) {
    u8* base;

    OSRegisterVersion(__THPVersion);

    base = (u8*)0xE0000000;

    __THPLCWork512[0] = base;
    base += 0x2000;
    __THPLCWork512[1] = base;
    base += 0x800;
    __THPLCWork512[2] = base;

    base = (u8*)0xE0000000;
    __THPLCWork640[0] = base;
    base += 0x2A00;
    __THPLCWork640[1] = base;
    base += 0xA80;
    __THPLCWork640[2] = base;

    OSInitFastCast();

    __THPInitFlag = TRUE;
    return TRUE;
}
