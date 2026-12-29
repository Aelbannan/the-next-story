#ifndef ATN_LOADCOLLITREE_H
#define ATN_LOADCOLLITREE_H

#include "atn/LoadCore.h"

struct HC_COLLI_OCT_TREE_IMAGE;

namespace atn {


class LoadColliTree : public LoadCore {
public:
    explicit LoadColliTree(const char* name) : LoadCore(name), mTreeData(0) {}
    virtual ~LoadColliTree();
    virtual void Setup();

    HC_COLLI_OCT_TREE_IMAGE* mTreeData; // +0x5C
};

} // namespace atn

#endif // ATN_LOADCOLLITREE_H
