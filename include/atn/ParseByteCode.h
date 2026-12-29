#pragma once
#ifndef ATN_PARSEBYTECODE_H
#define ATN_PARSEBYTECODE_H

#include "atn/SimpleArray.h"
#include "std/map.h"
#include "std/vector.h"

namespace atn {

class BaseNode;
class ParseTree;

// Formula in the form that Calculate works out, made from a ParseTree. The names are descriptive.
class ParseByteCode {
public:
    ParseByteCode();  // 0x800A6F7C
    ~ParseByteCode();  // 0x800A6F88

    int Set(const ParseTree* tree);  // 0x800A6FF0, 0 without a tree

    float Calculate() const { return Calculate(mCode); }  // inlined in CharaStatus::CalcLevelParam

    // The second one also sets the variable that the formulas of a layout use.
    static float Calculate(const unsigned char* code);                  // 0x800A6BDC
    static float Calculate(const unsigned char* code, float variable);  // 0x800A6BD4

    // Inlined in GameTask::SetMemberLevels for the formulas of db::GrowthCurve; the name is
    // that of the static function.

    // Replaces the numbers of the variables by addresses. The formulas are one after the other.
    static void Link(SimpleArray<unsigned char>* formulas, const std::vector<float*>& variables);  // 0x800A6E8C
    // Removed by the linker, the name is descriptive. The numbers of the variables start at 1.
    static void Unlink(SimpleArray<unsigned char>* formulas, const SimpleArray<unsigned char>& linked,
                       std::map<float*, unsigned int>& numbers);

private:
    static void Write(unsigned char* code, const BaseNode* node, int* position);  // 0x800A693C

    unsigned char* mCode;  // +0x00, operations with their operands, ended by 0xFF
};

}  // namespace atn

#endif  // ATN_PARSEBYTECODE_H
