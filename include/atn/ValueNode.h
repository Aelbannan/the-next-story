#ifndef ATN_VALUENODE_H
#define ATN_VALUENODE_H

#include "atn/BaseNode.h"

namespace atn {

class ValueNode : public BaseNode {
public:
    ValueNode() : mValue(0.0f) {}
    virtual ~ValueNode() {}
    virtual float Eval() { return mValue; }
    virtual int GetType() const { return TYPE_VALUE; }

    const float& GetValue() const { return mValue; }
    void SetValue(float value) { mValue = value; }

private:
    float mValue;
};

}  // namespace atn

#endif  // ATN_VALUENODE_H
