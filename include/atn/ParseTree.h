#pragma once
#ifndef ATN_PARSETREE_H
#define ATN_PARSETREE_H

namespace atn {

class BaseNode;
class OperatorNode;
class ValueNode;
class VariableNode;

// Tree of a parsed formula. sizeof 0x18, constructor 0x800A5D14, primary vtable 0x80778B20. The names of the
// methods are descriptive.
class ParseTree {
public:
    ParseTree();
    virtual ~ParseTree();                            // slot 0, 0x800A5D6C
    virtual BaseNode* CreateLeaf(const char* text);  // slot 1, 0x800A67D4: a number; derived classes add names

    BaseNode* GetRoot() const { return mRoot; }
    int GetOperatorNum() const { return mOperatorNum; }
    int Parse(const char* text);  // 0x800A5E00, 0 if the formula is not valid

protected:
    ValueNode* CreateValue();        // 0x800A686C: 0
    VariableNode* CreateVariable();  // 0x800A68D4: without a variable

private:
    OperatorNode* CreateOperator();

    // Counts the nodes, 0 if the formula is not valid.
    int Count(const char* text, int* operandNum, int* operatorNum);  // 0x800A5F18
    // Builds the nodes of a part. function is the one that the part is the operand of, or -1.
    BaseNode* Build(const char* text, int function);  // 0x800A6198

    BaseNode* mRoot;                // +0x04
    unsigned char* mNodeBuffer;     // +0x08: owned, a leaf and an operator per operator (ParseTree::Parse)
    // +0x0C: place of the first number or variable (ParseTree::CreateLeaf), a vtable pointer and a member
    alignas(void*) unsigned char mValueBuffer[2 * sizeof(void*)];
    int mOperatorNum;               // +0x14
};

}  // namespace atn

#endif  // ATN_PARSETREE_H
