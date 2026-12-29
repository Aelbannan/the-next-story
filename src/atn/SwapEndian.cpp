// The name of the file is descriptive. It is not a part of EffDraw.cpp, whose static initialiser ends at 0x802371BC.
#include "atn/SwapEndian.h"

using namespace atn;

// 0x802371BC
int SwapStruct(char* data, const SwapFormat* format) {
    int size = 0;
    if (format != 0) {
        while (format->mType != SwapFormat::TYPE_END) {
            int num = format->mNum;
            switch (format->mType) {
                case SwapFormat::TYPE_SKIP:
                    data += num;
                    size += num;
                    break;
                case SwapFormat::TYPE_16:
                    while (num-- > 0) {
                        *(unsigned short*)data = SwapEndian(*(unsigned short*)data);
                        data += sizeof(unsigned short);
                        size += sizeof(unsigned short);
                    }
                    break;
                case SwapFormat::TYPE_32:
                    while (num-- > 0) {
                        *(unsigned int*)data = SwapEndian(*(unsigned int*)data);
                        data += sizeof(unsigned int);
                        size += sizeof(unsigned int);
                    }
                    break;
                case SwapFormat::TYPE_64:
                    while (num-- > 0) {
                        *(unsigned long long*)data = SwapEndian(*(unsigned long long*)data);
                        data += sizeof(unsigned long long);
                        size += sizeof(unsigned long long);
                    }
                    break;
                case SwapFormat::TYPE_STRUCT:
                    for (int i = 0; i < num; i++) {
                        int structSize = SwapStruct(data, format->mStruct);
                        data += structSize;
                        size += structSize;
                    }
                    break;
            }
            format++;
        }
    }
    return size;
}
