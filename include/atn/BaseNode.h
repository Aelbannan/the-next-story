#ifndef ATN_BASENODE_H
#define ATN_BASENODE_H

namespace atn {

class BaseNode {
public:
    virtual ~BaseNode() {}
    virtual float Eval() = 0;
    // Results of GetType. Names from the classes that give them.
    enum { TYPE_VALUE = 1, TYPE_VARIABLE = 2, TYPE_OPERATOR = 3 };

    virtual int GetType() const = 0;
};

}  // namespace atn

#endif  // ATN_BASENODE_H
