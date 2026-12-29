#ifndef ATN_OPERATORNODE_H
#define ATN_OPERATORNODE_H

#include "atn/BaseNode.h"

#include <math.h>

namespace atn {

class OperatorNode : public BaseNode {
public:
    OperatorNode() : mOp(0), mLeft(0), mRight(0) {}
    virtual ~OperatorNode() {}
    virtual float Eval() {
        float lhs = mLeft ? mLeft->Eval() : 0.0f;
        float rhs = mRight ? mRight->Eval() : 0.0f;
        switch (mOp) {
        case '+':
            return lhs + rhs;
        case '-':
            return lhs - rhs;
        case '*':
            return lhs * rhs;
        case '/':
            return lhs / rhs;
        case 'm':
            return (float)((int)lhs % (int)rhs);
        case 'x':
            return (lhs > rhs) ? lhs : rhs;
        case 'n':
            return (lhs < rhs) ? lhs : rhs;
        case 'p':
            return (float)pow(lhs, rhs);
        case 'i':
            return (float)floor(lhs);
        default:
            return 0.0f;
        }
    }
    virtual int GetType() const { return TYPE_OPERATOR; }

    char GetOperator() const { return mOp; }
    BaseNode* GetLeft() const { return mLeft; }
    BaseNode* GetRight() const { return mRight; }
    void SetOperator(char op) { mOp = op; }
    void SetLeft(BaseNode* node) { mLeft = node; }
    void SetRight(BaseNode* node) { mRight = node; }

private:
    char mOp;
    BaseNode* mLeft;
    BaseNode* mRight;
};

}  // namespace atn

#endif  // ATN_OPERATORNODE_H
