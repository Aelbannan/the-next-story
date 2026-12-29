#include "atn/LH_Efp.h"

#include "atn/LoadEfp.h"
#include "atn/Loader.h"

namespace atn {

LoadEfp::~LoadEfp() {}

void LoadEfp::Setup() {
    if (mState == LoadHandle::STATE_READ) {
        if (mData.UpdateLoad(mBuffer, mBufferSize) == 0) {
            SetState(LoadHandle::STATE_READY);
            Clear();
        }
    }
}

EfpCore* LH_Efp::GetData() const {
    return mCore != 0 ? &((LoadEfp*)mCore)->mData : 0;
}

void LH_Efp::LoadRequest(const char* name) {
    Release();
    mCore = Loader::sInstance->Request<LoadEfp>(name, 1);
}

} // namespace atn
