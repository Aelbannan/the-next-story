#include "atn/LH_Xsca.h"

#include "atn/LoadXsca.h"
#include "MemoryTag.h"
#include "atn/Loader.h"
#include "atn/XSCAObject.h"

namespace atn {

LoadXsca::~LoadXsca() {
    if (mXscaData != 0) {
        delete mXscaData;
    }
}

void LoadXsca::Setup() {
    if (mState == LoadHandle::STATE_READ) {
        mXscaData = new (MEMORY_TAG_6, "", "", 0) XSCAObject(mBuffer);
        SetState(LoadHandle::STATE_READY);
    }
}

void LH_Xsca::LoadRequest(const char* name) {
    Release();
    mCore = Loader::sInstance->Request<LoadXsca>(name, 1);
}

XSCAObject* LH_Xsca::GetXsca() {
    return mCore != 0 ? ((LoadXsca*)mCore)->mXscaData : 0;
}

} // namespace atn
