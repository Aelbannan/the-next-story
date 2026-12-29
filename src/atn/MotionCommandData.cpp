#include "atn/LoadMotionCommandData.h"

namespace atn {

int MotionCommandData::IsLoading() {
    for (unsigned int i = 0; i < mEffs.size(); i++) {
        if (mEffs[i].IsLoading()) {
            return 1;
        }
    }
    for (unsigned int i = 0; i < mEfps.size(); i++) {
        if (mEfps[i].IsLoading()) {
            return 1;
        }
    }
    return 0;
}

}  // namespace atn
