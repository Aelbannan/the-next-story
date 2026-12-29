#include <revolution/CX.h>

void CXUncompressAny(const void* src, void* dest) {
    switch (*(const u8*)src & CX_COMPRESSION_TYPE_MASK) {
    case CX_COMPRESSION_RL:
        CXUncompressRL(src, dest);
        break;
    case CX_COMPRESSION_LZ:
        CXUncompressLZ(src, dest);
        break;
    case CX_COMPRESSION_HUFFMAN:
        CXUncompressHuffman(src, dest);
        break;
    case CX_COMPRESSION_DIFF:
        CXUnfilterDiff(src, dest);
        break;
    }
}

void CXUncompressRL(const void* src, void* dest) {
    const u8* srcp = (const u8*)src;
    u8* destp = (u8*)dest;
    u32 destCount = CXiConvertEndian32(*(const u32*)srcp) >> 8;

    srcp += 4;
    if (destCount == 0) {
        destCount = CXiConvertEndian32(*(const u32*)srcp);
        srcp += 4;
    }

    while (destCount > 0) {
        u8 flags = *srcp++;
        u32 length = flags & 0x7F;

        if (!(flags & 0x80)) {
            length++;
            if (length > destCount) {
                length = destCount;
            }

            destCount -= length;
            do {
                *destp++ = *srcp++;
            } while (--length > 0);
        } else {
            u8 value;

            length += 3;
            if (length > destCount) {
                length = destCount;
            }

            destCount -= length;
            value = *srcp++;
            do {
                *destp++ = value;
            } while (--length > 0);
        }
    }
}

void CXUncompressLZ(const void* src, void* dest) {
    const u8* srcp = (const u8*)src;
    u8* destp = (u8*)dest;
    BOOL exFormat;
    u32 destCount;

    destCount = CXiConvertEndian32(*(const u32*)srcp) >> 8;
    exFormat = (*srcp & 0x0F) != 0;

    srcp += 4;
    if (destCount == 0) {
        destCount = CXiConvertEndian32(*(const u32*)srcp);
        srcp += 4;
    }

    while (destCount > 0) {
        u32 i;
        u32 flags = *srcp++;

        for (i = 0; i < 8; i++) {
            if (!(flags & 0x80)) {
                *destp++ = *srcp++;
                destCount--;
            } else {
                s32 length = *srcp >> 4;
                s32 offset;

                if (!exFormat) {
                    length += 3;
                } else if (length == 1) {
                    length = (*srcp++ & 0x0F) << 12;
                    length |= *srcp++ << 4;
                    length |= *srcp >> 4;
                    length += 0xFF + 0xF + 3;
                } else if (length == 0) {
                    length = (*srcp++ & 0x0F) << 4;
                    length |= *srcp >> 4;
                    length += 0xF + 2;
                } else {
                    length += 1;
                }

                offset = (*srcp++ & 0x0F) << 8;
                offset = (offset | *srcp++) + 1;

                if (length > destCount) {
                    length = destCount;
                }

                destCount -= length;
                do {
                    *destp = destp[-offset];
                    destp++;
                } while (--length > 0);
            }

            if (destCount == 0) {
                break;
            }
            flags <<= 1;
        }
    }
}

void CXUncompressHuffman(const void* src, void* dest) {
    const u8* srcp = (const u8*)src;
    u32* destp = (u32*)dest;
    s32 destCount = CXiConvertEndian32(*(const u32*)srcp) >> 8;
    const u8* treep = (destCount != 0) ? srcp + 4 : srcp + 8;
    const u8* treeStartp = treep + 1;
    u32 bitSize = *srcp & 0x0F;
    u32 destTmp = 0;
    u32 destTmpCount = 0;
    u32 destTmpDataNum = 4 + (bitSize & 7);

    if (destCount == 0) {
        destCount = CXiConvertEndian32(*(const u32*)(srcp + 4));
    }

    srcp = treep + ((*treep + 1) << 1);
    treep = treeStartp;

    while (destCount > 0) {
        s32 srcCount = 32;
        u32 srcTmp = CXiConvertEndian32(*(const u32*)srcp);

        srcp += 4;

        while (--srcCount >= 0) {
            u32 treeShift = srcTmp >> 31;
            u32 treeCheck = *treep;

            // Low 6 bits: offset to the two children; high bits: the child is a leaf
            treeCheck <<= treeShift;
            treep = (const u8*)((((u32)treep >> 1) << 1) +
                                (((*treep & 0x3F) + 1) << 1) + treeShift);

            if (treeCheck & 0x80) {
                destTmp >>= bitSize;
                destTmp |= *treep << (32 - bitSize);
                treep = treeStartp;
                ++destTmpCount;

                if (destTmpCount == destTmpDataNum) {
                    *destp++ = CXiConvertEndian32(destTmp);
                    destCount -= 4;
                    destTmpCount = 0;
                }
            }

            if (destCount <= 0) {
                break;
            }
            srcTmp <<= 1;
        }
    }
}

void CXUnfilterDiff(const void* src, void* dest) {
    const u8* srcp = (const u8*)src;
    u8* destp = (u8*)dest;
    u32 unitSize = *srcp & 0x0F;
    s32 destCount = CXiConvertEndian32(*(const u32*)srcp) >> 8;
    u32 sum = 0;

    srcp += 4;

    if (unitSize != 1) {
        do {
            u8 value = *srcp++;

            destCount--;
            sum += value;
            *destp++ = (u8)sum;
        } while (destCount > 0);
    } else {
        do {
            u16 value = CXiConvertEndian16(*(const u16*)srcp);

            srcp += 2;
            destCount -= 2;
            sum += value;
            *(u16*)destp = CXiConvertEndian16((u16)sum);
            destp += 2;
        } while (destCount > 0);
    }
}
