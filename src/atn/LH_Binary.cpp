#include "atn/LH_Binary.h"

#include "atn/Loader.h"

namespace atn {

const char* LH_Binary::GetBuffer() const {
    return mCore != 0 ? mCore->mBuffer : 0;
}

char* LH_Binary::GetBuffer() {
    return mCore != 0 ? mCore->mBuffer : 0;
}

unsigned int LH_Binary::GetSize() const {
    return mCore != 0 ? mCore->mBufferSize : 0;
}

void LH_Binary::LoadRequest(const char* name) {
    Release();
    mCore = Loader::sInstance->Request<LoadCore>(name, 1);
}

} // namespace atn
