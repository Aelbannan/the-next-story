#include "atn/net/Crypt.h"

#include "revoex/net_aes.h"

namespace atn {
namespace net {

// Encrypts (mode 0) or decrypts the buffer. The size becomes that of the encrypted data with the initialization vector
// behind it, also when it decrypts.
int Crypt::Process(unsigned int mode, char* buffer, int* size) {
    // Data from another console: whole blocks, at least one of them before the initialization vector.
    if (mode != 0 && (*size < 32 || *size > mBufferSize || *size % 16 != 0)) {
        return 0;
    }
    int result = 1;
    if (mode == 0) {
        if (!AddChecksum(buffer, mBufferSize, buffer, *size)) {
            return 0;
        }
        *size += 2;
    }
    *size = (*size + 15) / 16 * 16;

    const char* iv;
    if (mode == 0) {
        iv = GetInitVector(mode, mEncrypted, *size);
    } else {
        iv = GetInitVector(mode, buffer, *size);
    }

    AESContext context;
    NETAESCreate(&context, GetKey(), GetKeySize(), iv);
    if (mode == 0) {
        NETAESEncrypt(&context, (u32*)mEncrypted, (const u32*)buffer, *size);
        *size += 16;
    } else {
        NETAESDecrypt(&context, (u32*)mDecrypted, (const u32*)buffer, *size - 16);
        result = VerifyChecksum(mDecrypted, *size - 16);
    }
    NETAESDelete(&context);
    return result;
}

}  // namespace net
}  // namespace atn
