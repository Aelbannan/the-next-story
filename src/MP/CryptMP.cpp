#include "MP/CryptMP.h"

#include "MP/ManagerMP.h"
#include "MP/PacketPackMP.h"

#include "RandomGenerator.h"
#include "atn/MemoryManager.h"

#include <revolution/os/OSCrc.h>
#include <tns/endian.hpp>
#include <string.h>

namespace MP {

const char* CryptMP::GetKey() {
    if (mIsSourceMade == 0) {
        RandomGenerator rand(0xFC06A148, 0.0, 1.0);
        int i = 0;
        for (; i < GetKeySize() * 2; i++) {
            mSourceBuffer[i] = (char)((int)(rand() * 93.0) + 0x21);
        }
        mSourceBuffer[i] = '\0';
        mIsSourceMade = 1;
    }

    int idx = 0;
    for (int i = 0; i < GetKeySize() * 2; i++) {
        if (i % 2 == 0) {
            mKey[idx++] = mSourceBuffer[i];
        }
    }
    int offset = 0;
    mKey[idx] = '\0';

    unsigned int key = tns::dwc::GetLastMatchingType();
    for (int i = 0; i < GetKeySize() / 4; i++, offset += 4) {
        key ^= tns::be_load<unsigned int>(mKey + offset);
        const unsigned int block = tns::be_swap(key);
        memcpy(mKey + offset, &block, sizeof(block));
    }
    return mKey;
}

unsigned int CryptMP::GetKeySize() {
    return 0x20;
}

char* CryptMP::GetInitVector(unsigned int mode, char* buffer, int size) {
    int i;
    char* result;
    if (mode == 0) {
        result = buffer + size;
        for (i = 0; i < 16; i++) {
            result[i] = (char)((int)((*GetRandomGenerator())() * 93.0) + 0x21);
        }
    } else {
        result = buffer + (size - 16);
    }
    return result;
}

int CryptMP::AddChecksum(char* dest, unsigned int destSize, const char* data, unsigned int dataSize) {
    tns::be_u16 checksum = OSCalcCRC16((const u8*)data, dataSize);
    if (dataSize + 2 > destSize) {
        return 0;
    }
    memcpy(dest + dataSize, &checksum, 2);
    return 1;
}

int CryptMP::VerifyChecksum(char* buffer, int size) {
    if (ManagerMP::Instance() == 0) {
        return 0;
    }
    // The data come from another console: no message may go beyond them, nor the checksum behind the end.
    atn::net::PacketPack* pack = ManagerMP::Instance()->GetPacketPack();
    char* cursor = buffer;
    for (;;) {
        int rest = size - (int)(cursor - buffer);
        if (rest < 3) {
            return 0;
        }
        atn::net::FuncMessage* message = pack->GetMessage(*cursor);
        if (message != 0 && rest < (int)sizeof(atn::net::FuncMessageRecord) + message->GetPayloadSize() + 3) {
            return 0;
        }
        if (pack->ReadMessage(&cursor, 0) == pack->GetEndId()) {
            break;
        }
    }
    cursor++;
    unsigned short checksum = OSCalcCRC16((const u8*)buffer, cursor - buffer);
    tns::be_u16 stored;
    memcpy(&stored, cursor, 2);
    return checksum == stored;
}

CryptMP::~CryptMP() {
    char* sourceBuffer = mSourceBuffer;
    if (sourceBuffer != 0) {
        atn::MemoryManager::Instance()->Free(sourceBuffer);
        mSourceBuffer = 0;
    }
    char* key = mKey;
    if (key != 0) {
        atn::MemoryManager::Instance()->Free(key);
        mKey = 0;
    }
}

}  // namespace MP
