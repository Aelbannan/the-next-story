#ifndef ATN_LH_COLLITREE_H
#define ATN_LH_COLLITREE_H

#include "atn/LoadHandle.h"

struct HC_COLLI_OCT_TREE_IMAGE;

namespace atn {


class LH_ColliTree : public LoadHandle {
public:
    virtual void LoadRequest(const char* name);

    HC_COLLI_OCT_TREE_IMAGE* GetTreeData() const;  // 0x80472D64, name descriptive
};

} // namespace atn

#endif // ATN_LH_COLLITREE_H
