#include "atn/LH_ColliTree.h"

#include "HcColliOctTreeReader.h"
#include "atn/LoadColliTree.h"
#include "atn/Loader.h"

namespace atn {

LoadColliTree::~LoadColliTree() {}

void LoadColliTree::Setup() {
    if (mState == LoadHandle::STATE_READ) {
        HcColliOctTreeReader file(mBuffer);
        mTreeData = file.mTreeData;
        SetState(LoadHandle::STATE_READY);
    }
}

HC_COLLI_OCT_TREE_IMAGE* LH_ColliTree::GetTreeData() const {
    return mCore != 0 ? ((LoadColliTree*)mCore)->mTreeData : 0;
}

void LH_ColliTree::LoadRequest(const char* name) {
    Release();
    mCore = Loader::sInstance->Request<LoadColliTree>(name, 1);
}

} // namespace atn
