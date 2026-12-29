#include "atn/LH_MotionCommandData.h"

#include "atn/LoadMotionCommandData.h"
#include "atn/Loader.h"

namespace atn {

LoadMotionCommandData::~LoadMotionCommandData() {}

void LoadMotionCommandData::Setup() {
    if (mState == LoadHandle::STATE_READ) {
        if (mNeedsParse != 0) {
            if (mCallback != 0) {
                mCallback(&mSub, mBuffer, mBufferSize);
            }
            if (mHoldBuffer == 0) {
                Clear();
            }
            mNeedsParse = 0;
        } else if (mSub.IsLoading() == 0) {
            SetState(LoadHandle::STATE_READY);
        }
    }
}

void LH_MotionCommandData::LoadRequest(const char* name) {
    LoadMotionCommandData* core;
    Release();
    core = Loader::sInstance->Request<LoadMotionCommandData>(name, 1);
    mCore = core;
    core->mCallback = mCallback;
}

MotionCommandData* LH_MotionCommandData::GetData() const {
    return mCore != 0 ? &((LoadMotionCommandData*)mCore)->mSub : 0;
}

} // namespace atn
