#pragma once
#ifndef ATN_NET_CRYPT_H
#define ATN_NET_CRYPT_H

#include "atn/MemoryManager.h"

namespace atn {
namespace net {

// AES for the packets. The names of the methods and members are descriptive.
class Crypt {
public:
    // Inlined in MP::Manager2::Manager2, like the constructors of the derived classes.
    Crypt() : mBufferSize(0x1000) {
        mEncrypted = (char*)MemoryManager::Instance()->Alloc(0x1000, 32, MEMORY_TAG_5, "", "", 0);
        mDecrypted = (char*)MemoryManager::Instance()->Alloc(0x1000, 32, MEMORY_TAG_5, "", "", 0);
    }
    virtual ~Crypt() {
        char* encrypted = mEncrypted;
        if (encrypted != 0) {
            atn::MemoryManager::Instance()->Free(encrypted);
            mEncrypted = 0;
        }
        char* decrypted = mDecrypted;
        if (decrypted != 0) {
            atn::MemoryManager::Instance()->Free(decrypted);
            mDecrypted = 0;
        }
    }
    virtual const char* GetKey() = 0;
    virtual unsigned int GetKeySize() = 0;  // in bytes
    virtual int AddChecksum(char* dest, unsigned int destSize, const char* data, unsigned int dataSize) = 0;
    virtual int VerifyChecksum(char* buffer, int size) = 0;
    // The 16 bytes behind the data: mode 0 makes them behind size bytes, else they are the last ones of size bytes.
    virtual char* GetInitVector(unsigned int mode, char* buffer, int size) = 0;

    int Process(unsigned int mode, char* buffer, int* size);  // 0x805089E4, name descriptive: encrypts or decrypts

    // The results of both modes, inlined in net::PacketPack::SendMessage and Decrypt. The names are descriptive.
    char* GetEncrypted() { return mEncrypted; }
    char* GetDecrypted() { return mDecrypted; }

protected:
    int mBufferSize;
    char* mEncrypted;
    char* mDecrypted;
};

}  // namespace net
}  // namespace atn

#endif  // ATN_NET_CRYPT_H
