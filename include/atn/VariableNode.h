#ifndef ATN_VARIABLENODE_H
#define ATN_VARIABLENODE_H

#include "atn/BaseNode.h"

namespace atn {

class VariableNode : public BaseNode {
public:
    VariableNode() : mValuePtr(0) {}
    virtual ~VariableNode() {}
    virtual float Eval() {
        if (mValuePtr != 0) {
            return *mValuePtr;
        }
        return 0.0f;
    }
    virtual int GetType() const { return TYPE_VARIABLE; }

    float* GetVariable() const { return mValuePtr; }
    void SetVariable(float* variable) { mValuePtr = variable; }

private:
    float* mValuePtr;
};

}  // namespace atn

#endif  // ATN_VARIABLENODE_H
