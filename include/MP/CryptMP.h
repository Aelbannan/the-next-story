#pragma once
#ifndef MP_CRYPTMP_H
#define MP_CRYPTMP_H

#include "atn/net/Crypt.h"

namespace MP {

class CryptMP : public atn::net::Crypt {
public:
    CryptMP() : mIsSourceMade(0), mSourceBuffer(0), mKey(0) {
        mSourceBuffer =
            (char*)atn::MemoryManager::Instance()->Alloc(GetKeySize() * 2 + 1, 4, MEMORY_TAG_5, "", "", 0);
        mKey = (char*)atn::MemoryManager::Instance()->Alloc(GetKeySize() + 1, 4, MEMORY_TAG_5, "", "", 0);
    }
    virtual ~CryptMP();
    virtual const char* GetKey();
    virtual unsigned int GetKeySize();
    virtual int AddChecksum(char* dest, unsigned int destSize, const char* data, unsigned int dataSize);
    virtual int VerifyChecksum(char* buffer, int size);
    virtual char* GetInitVector(unsigned int mode, char* buffer, int size);

private:
    unsigned char mIsSourceMade;
    char mPad11[3];
    char* mSourceBuffer;  // random letters, every second one goes into the key
    char* mKey;
};

}  // namespace MP

#endif  // MP_CRYPTMP_H
