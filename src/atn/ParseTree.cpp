#include "atn/ValueNode.h"
#include "atn/VariableNode.h"
#include "atn/OperatorNode.h"
#include "atn/ParseTree.h"

#include "MemoryTag.h"
#include "atn/ParseByteCode.h"
#include "atn/StringUtil.h"

#include <math.h>
#include <new>
#include <stdint.h>
#include <string.h>

#include <tns/endian.hpp>

#include "../tns/sys/host_alloc.hpp"

namespace atn {

static int sNodeOffset;    // place of the next node in mNodeBuffer
static int sIsFirstLeaf;  // the next number or variable is the first one, which goes to mValueBuffer

static inline bool IsInt(const char* text) {
    return strncmp(text, "INT", 3) == 0;
}

static inline bool IsFunction(const char* text) {
    if (strncmp(text, "MAX", 3) == 0) {
        return true;
    }
    if (strncmp(text, "MIN", 3) == 0) {
        return true;
    }
    if (strncmp(text, "POW", 3) == 0) {
        return true;
    }
    if (strncmp(text, "MOD", 3) == 0) {
        return true;
    }
    return false;
}

// Functions with two arguments, from their words in the formula.
enum { FUNCTION_NONE = -1, FUNCTION_MAX = 0, FUNCTION_MIN = 1, FUNCTION_POW = 2, FUNCTION_MOD = 3 };

static inline int GetIntType(const char* text) {
    return strncmp(text, "INT", 3) ? -1 : 0;
}

static inline int GetFunctionType(const char* text) {
    if (strncmp(text, "MAX", 3) == 0) {
        return FUNCTION_MAX;
    }
    if (strncmp(text, "MIN", 3) == 0) {
        return FUNCTION_MIN;
    }
    if (strncmp(text, "POW", 3) == 0) {
        return FUNCTION_POW;
    }
    return strncmp(text, "MOD", 3) ? FUNCTION_NONE : FUNCTION_MOD;
}

static inline bool IsOperator(char c) {
    return c == '+' || c == '-' || c == '*' || c == '/' || c == '%';
}

static inline bool IsName(char c) {
    return ('A' <= c && c <= 'z') || ('0' <= c && c <= '9') || c == '.' || c == '_';
}

// Copies the next token and returns the text after it (0x800A5B40).
const char* GetToken(char* token, const char* text) {
    *token = *text++;
    if (IsInt(token)) {
        return text;
    }
    if (IsFunction(token)) {
        return text;
    }
    if (IsOperator(*token)) {
        return text;
    }
    if (*token == ',') {
        return text;
    }
    if (*token == '(') {
        return text;
    }
    if (*token == ')') {
        return text;
    }
    token++;
    while (*text != 0) {
        if (!IsName(*text)) {
            break;
        }
        *token++ = *text++;
    }
    return text;
}

// Copies the text up to the bracket that closes the one before it. Returns the text after that bracket.
static inline const char* GetBracket(char* part, const char* text) {
    text++;
    int depth = 1;
    while (*text != 0) {
        if (*text == '(') {
            depth++;
        } else if (*text == ')') {
            depth--;
            if (depth == 0) {
                return text + 1;
            }
        }
        *part++ = *text++;
    }
    return 0;
}

ParseTree::ParseTree() : mRoot(0), mNodeBuffer(0), mOperatorNum(0) {
    memset(mValueBuffer, 0, sizeof(mValueBuffer));
}

ParseTree::~ParseTree() {
    if (mNodeBuffer != 0) {
        delete[] mNodeBuffer;
        mNodeBuffer = 0;
    }
    memset(mValueBuffer, 0, sizeof(mValueBuffer));
    mOperatorNum = 0;
    mRoot = 0;
}

int ParseTree::Parse(const char* text) {
    if (mNodeBuffer != 0) {
        delete[] mNodeBuffer;
        mNodeBuffer = 0;
    }
    memset(mValueBuffer, 0, sizeof(mValueBuffer));
    mOperatorNum = 0;
    mRoot = 0;

    int operandNum = 0;
    if (Count(text, &operandNum, &mOperatorNum)) {
        if (mOperatorNum > 0) {
            unsigned int size = mOperatorNum * sizeof(ValueNode) + mOperatorNum * sizeof(OperatorNode);
            mNodeBuffer = new (MEMORY_TAG_8, "", "", 0) unsigned char[size];
            memset(mNodeBuffer, 0, size);
        }
        sNodeOffset = 0;
        sIsFirstLeaf = 1;
        mRoot = Build(text, -1);
    }
    if (mRoot == 0) {
        return 0;
    }
    return 1;
}

inline OperatorNode* ParseTree::CreateOperator() {
    OperatorNode* node = new (mNodeBuffer + sNodeOffset) OperatorNode();
    sNodeOffset += sizeof(OperatorNode);
    return node;
}

int ParseTree::Count(const char* text, int* operandNum, int* operatorNum) {
    char token[64];
    const char* p = text;
    int isOperand = 0;
    int depth = 0;
    int commaNum = 0;
    int num = 0;

    while (*p != 0) {
        memset(token, 0, sizeof(token));
        p = GetToken(token, p);
        if (IsInt(token)) {
            num++;
        } else if (IsFunction(token)) {
            num++;
            commaNum++;
        } else if (IsOperator(token[0])) {
            isOperand = 0;
            num++;
        } else if (IsName(token[0])) {
            isOperand = 1;
        } else if (strcmp(token, ",") == 0) {
            commaNum--;
        } else if (strcmp(token, "(") == 0) {
            isOperand = 0;
            depth++;
        } else if (strcmp(token, ")") == 0) {
            isOperand = 0;
            depth--;
        } else {
            return 0;
        }
    }

    if (!isOperand && strcmp(token, ")") != 0) {
        return 0;
    }
    if (depth != 0) {
        return 0;
    }
    if (commaNum != 0) {
        return 0;
    }
    *operandNum = num + 1;
    *operatorNum = num;
    return 1;
}

BaseNode* ParseTree::Build(const char* text, int function) {
    const char* p = text;
    BaseNode* root = 0;
    OperatorNode* last = 0;

    while (*p != 0) {
        char token[64];
        memset(token, 0, sizeof(token));
        if (IsInt(p)) {
            p = GetToken(token, p);
            int type = GetIntType(token);
            OperatorNode* node = CreateOperator();
            if (type == 0) {
                node->SetOperator('i');
            }
            if (*p == '(') {
                p = GetBracket(token, p);
                node->SetLeft(Build(token, type));
                node->SetRight(CreateLeaf("0"));
                if (last != 0 && last->GetRight() == 0) {
                    last->SetRight(node);
                } else if (root == 0) {
                    root = node;
                }
            }
        } else if (IsFunction(p)) {
            p = GetToken(token, p);
            int type = GetFunctionType(token);
            if (*p == '(') {
                p = GetBracket(token, p);
                BaseNode* node = Build(token, type);
                if (last != 0 && last->GetRight() == 0) {
                    last->SetRight(node);
                } else if (root == 0) {
                    root = node;
                }
            }
        } else if (IsName(*p)) {
            p = GetToken(token, p);
            BaseNode* node = CreateLeaf(token);
            if (last != 0 && last->GetRight() == 0) {
                last->SetRight(node);
            } else if (root == 0) {
                root = node;
            }
        } else if (*p == '(') {
            p = GetBracket(token, p);
            BaseNode* node = Build(token, FUNCTION_NONE);
            if (last != 0 && last->GetRight() == 0) {
                last->SetRight(node);
            } else if (root == 0) {
                root = node;
            }
        } else if (*p == ',' && function >= 0) {
            p = GetToken(token, p);
            last = CreateOperator();
            switch (function) {
            case FUNCTION_MAX:
                last->SetOperator('x');
                break;
            case FUNCTION_MIN:
                last->SetOperator('n');
                break;
            case FUNCTION_POW:
                last->SetOperator('p');
                break;
            case FUNCTION_MOD:
                last->SetOperator('m');
                break;
            }
            last->SetLeft(root);
            root = last;
        } else if (IsOperator(*p)) {
            OperatorNode* node = CreateOperator();
            node->SetOperator(*p++);
            if (last == 0) {
                node->SetLeft(root);
                root = node;
                last = node;
            } else if (node->GetOperator() == '*' || node->GetOperator() == '/') {
                if (last->GetOperator() == '*' || last->GetOperator() == '/') {
                    node->SetLeft(last->GetLeft());
                    last->SetLeft(node);
                    last = node;
                } else {
                    node->SetLeft(last->GetRight());
                    last->SetRight(node);
                    last = node;
                }
            } else {
                // BUG: in the second operand of a function this takes the whole function as its left side.
                node->SetLeft(root);
                root = node;
                last = node;
            }
        } else {
            p++;
        }
    }
    return root;
}

BaseNode* ParseTree::CreateLeaf(const char* text) {
    ValueNode* node = CreateValue();
    node->SetValue(atof(text));
    return node;
}

ValueNode* ParseTree::CreateValue() {
    ValueNode* node;
    if (sIsFirstLeaf) {
        node = new (mValueBuffer) ValueNode();
        sIsFirstLeaf = 0;
    } else {
        node = new (mNodeBuffer + sNodeOffset) ValueNode();
        sNodeOffset += sizeof(ValueNode);
    }
    return node;
}

VariableNode* ParseTree::CreateVariable() {
    VariableNode* node;
    if (sIsFirstLeaf) {
        node = new (mValueBuffer) VariableNode();
        sIsFirstLeaf = 0;
    } else {
        node = new (mNodeBuffer + sNodeOffset) VariableNode();
        sNodeOffset += sizeof(VariableNode);
    }
    return node;
}

// Operations of a formula. A value and a variable are followed by four bytes.
// On the Wii the four bytes of a variable are its address, or 0 for none. That does not fit on 64-bit hosts, and the
// formulas of layouts come from files, so the size of the operand cannot change: here they are a number of
// the table below, which starts at 1.
enum {
    CODE_VALUE = 0,
    CODE_VARIABLE = 1,
    CODE_ADD = 2,
    CODE_SUB = 3,
    CODE_MUL = 4,
    CODE_DIV = 5,
    CODE_MAX = 6,
    CODE_MIN = 7,
    CODE_POW = 8,
    CODE_MOD = 9,
    CODE_INT = 16,
    CODE_END = 0xFF
};

static float sVariable;

// The variables of all formulas. A formula does not tell when it is deleted, so an entry stays; the memory of a deleted
// variable is used again, and with it its entry.
class VariableTable {
public:
    unsigned int GetNumber(float* variable) {
        if (variable == 0) {
            return 0;
        }
        unsigned int slot = Find(variable);
        if (mSlots[slot] == 0) {
            mVariables.push_back(variable);
            mSlots[slot] = (unsigned int)mVariables.size();
            if (mVariables.size() * 2 > mSlots.size()) {
                Grow();
            }
            return (unsigned int)mVariables.size();
        }
        return mSlots[slot];
    }
    float* Get(unsigned int number) const { return number == 0 ? 0 : mVariables[number - 1]; }

private:
    // Slot with the variable, or the empty one where it belongs. The size is a power of two.
    unsigned int Find(const float* variable) const {
        unsigned int mask = (unsigned int)mSlots.size() - 1;
        unsigned int slot = (unsigned int)(((unsigned long long)(uintptr_t)variable >> 2) * 0x9E3779B97F4A7C15ull >> 32) & mask;
        while (mSlots[slot] != 0 && mVariables[mSlots[slot] - 1] != variable) {
            slot = (slot + 1) & mask;
        }
        return slot;
    }
    void Grow() {
        mSlots.assign(mSlots.size() * 2, 0);
        for (unsigned int i = 0; i < mVariables.size(); i++) {
            mSlots[Find(mVariables[i])] = i + 1;
        }
    }

    // Memory of the host, because the heaps of the game do not last as long as the table.
    tns::HostVector<float*> mVariables;
    tns::HostVector<unsigned int> mSlots = tns::HostVector<unsigned int>(1024, 0);
};

static VariableTable& GetVariableTable() {
    static tns::NeverDestroyed<VariableTable> sVariableTable;
    return sVariableTable.get();
}

static void StoreVariable(unsigned char* operand, float* variable) {
    unsigned int number = GetVariableTable().GetNumber(variable);
    memcpy(operand, &number, sizeof(number));
}

static float* LoadVariable(const unsigned char* operand) {
    unsigned int number;
    memcpy(&number, operand, sizeof(number));
    return GetVariableTable().Get(number);
}

void ParseByteCode::Write(unsigned char* code, const BaseNode* node, int* position) {
    if (node == 0) {
        return;
    }

    int type = node->GetType();
    if (type == BaseNode::TYPE_VALUE) {
        code[(*position)++] = CODE_VALUE;
        memcpy(&code[*position], &static_cast<const ValueNode*>(node)->GetValue(), sizeof(float));
        *position += 4;
    } else if (type == BaseNode::TYPE_VARIABLE) {
        code[(*position)++] = CODE_VARIABLE;
        float* variable = static_cast<const VariableNode*>(node)->GetVariable();
        if ((uintptr_t)variable == UINTPTR_MAX) {
            StoreVariable(&code[*position], &sVariable);
        } else {
            StoreVariable(&code[*position], variable);
        }
        *position += 4;
    } else if (type == BaseNode::TYPE_OPERATOR) {
        const OperatorNode* op = static_cast<const OperatorNode*>(node);
        if (op->GetLeft() == 0) {
            code[(*position)++] = CODE_VALUE;
            float zero = 0.0f;
            memcpy(&code[*position], &zero, sizeof(float));
            *position += 4;
        } else {
            Write(code, op->GetLeft(), position);
        }
        Write(code, op->GetRight(), position);
        // BUG: '%' is read as an operator, but has no code.
        switch (op->GetOperator()) {
        case '+':
            code[(*position)++] = CODE_ADD;
            break;
        case '-':
            code[(*position)++] = CODE_SUB;
            break;
        case '*':
            code[(*position)++] = CODE_MUL;
            break;
        case '/':
            code[(*position)++] = CODE_DIV;
            break;
        case 'm':
            code[(*position)++] = CODE_MOD;
            break;
        case 'x':
            code[(*position)++] = CODE_MAX;
            break;
        case 'n':
            code[(*position)++] = CODE_MIN;
            break;
        case 'p':
            code[(*position)++] = CODE_POW;
            break;
        case 'i':
            code[(*position)++] = CODE_INT;
            break;
        }
    }
}

float ParseByteCode::Calculate(const unsigned char* code, float variable) {
    sVariable = variable;
    return Calculate(code);
}

float ParseByteCode::Calculate(const unsigned char* code) {
    float stack[32];
    int num = 0;

    stack[0] = 0.0f;
    while (*code != CODE_END) {
        switch (*code) {
        case CODE_VALUE: {
            float value = 0.0f;
            memcpy(&value, code + 1, sizeof(float));
            stack[num] = value;
            code += 5;
            num++;
            break;
        }
        case CODE_VARIABLE: {
            const float* variable = LoadVariable(code + 1);
            if (variable != 0) {
                stack[num] = *variable;
                num++;
            } else {
                stack[num] = 0.0f;
                num++;
            }
            code += 5;
            break;
        }
        case CODE_ADD:
            code++;
            stack[num - 2] = stack[num - 2] + stack[num - 1];
            num--;
            break;
        case CODE_SUB:
            code++;
            stack[num - 2] = stack[num - 2] - stack[num - 1];
            num--;
            break;
        case CODE_MUL:
            code++;
            stack[num - 2] = stack[num - 2] * stack[num - 1];
            num--;
            break;
        case CODE_DIV:
            code++;
            stack[num - 2] = stack[num - 2] / stack[num - 1];
            num--;
            break;
        case CODE_MOD:
            code++;
            stack[num - 2] = (int)stack[num - 2] % (int)stack[num - 1];
            num--;
            break;
        case CODE_MAX:
            code++;
            stack[num - 2] = stack[num - 2] > stack[num - 1] ? stack[num - 2] : stack[num - 1];
            num--;
            break;
        case CODE_MIN:
            code++;
            stack[num - 2] = stack[num - 2] < stack[num - 1] ? stack[num - 2] : stack[num - 1];
            num--;
            break;
        case CODE_POW:
            code++;
            stack[num - 2] = powf(stack[num - 2], stack[num - 1]);
            num--;
            break;
        case CODE_INT:
            code++;
            stack[num - 2] = floor(stack[num - 2]);
            num--;
            break;
        }
    }
    return stack[0];
}

void ParseByteCode::Link(SimpleArray<unsigned char>* formulas, const std::vector<float*>& variables) {
    if (formulas->size() == 0) {
        return;
    }

    unsigned char* code = formulas->GetData();
    while (code < formulas->GetData() + formulas->size()) {
        while (*code != CODE_END) {
            switch (*code) {
            case CODE_VALUE:
                // The numbers of the file are big-endian.
                tns::be_swap_in_place<float>(code + 1);
                code += 5;
                break;
            case CODE_VARIABLE: {
                unsigned char* operand = code + 1;
                unsigned int number;
                number = tns::be_load<unsigned int>(operand);
                if (number != 0) {
                    if (number == 0xFFFFFFFF) {
                        StoreVariable(operand, &sVariable);
                    } else {
                        StoreVariable(operand, variables[number - 1]);
                    }
                }
                code += 5;
                break;
            }
            case CODE_ADD:
            case CODE_SUB:
            case CODE_MUL:
            case CODE_DIV:
            case CODE_MAX:
            case CODE_MIN:
            case CODE_POW:
            case CODE_MOD:
            case CODE_INT:
                code++;
                break;
            }
        }
        code++;
    }
}

// Removed by the linker. Reconstructed from the text "tree::insert length error" at 0x80732A05 and the strings of
// SimpleArray<unsigned char>::Create at 0x8087D820, the reverse of Link in a new array;
// the name and body are not proven.
void ParseByteCode::Unlink(SimpleArray<unsigned char>* formulas, const SimpleArray<unsigned char>& linked,
                           std::map<float*, unsigned int>& numbers) {
    *formulas = linked;
    if (formulas->size() == 0) {
        return;
    }

    unsigned char* code = formulas->GetData();
    while (code < formulas->GetData() + formulas->size()) {
        while (*code != CODE_END) {
            if (*code == CODE_VALUE) {
                tns::be_swap_in_place<float>(code + 1);
                code += 5;
            } else if (*code == CODE_VARIABLE) {
                float* variable = LoadVariable(code + 1);
                if (variable != 0) {
                    unsigned int number = variable == &sVariable ? 0xFFFFFFFF : numbers[variable];
                    number = tns::be_swap(number);
                    memcpy(code + 1, &number, sizeof(number));
                }
                code += 5;
            } else {
                code++;
            }
        }
        code++;
    }
}

ParseByteCode::ParseByteCode() : mCode(0) {}

ParseByteCode::~ParseByteCode() {
    if (mCode != 0) {
        delete[] mCode;
        mCode = 0;
    }
}

int ParseByteCode::Set(const ParseTree* tree) {
    if (tree == 0 || tree->GetRoot() == 0) {
        return 0;
    }

    if (mCode != 0) {
        delete[] mCode;
        mCode = 0;
    }

    // One byte per operator, five per operand and one for the end, made even.
    int size = tree->GetOperatorNum() + (tree->GetOperatorNum() + 1) * 5 + 1;
    if (size % 2 == 1) {
        size++;
    }
    mCode = new (MEMORY_TAG_8, "", "", 0) unsigned char[size];

    unsigned char* code = mCode;
    int position = 0;
    Write(code, tree->GetRoot(), &position);
    code[position++] = CODE_END;
    if (position % 2 == 1) {
        position++;
    }
    return 1;
}

}  // namespace atn
