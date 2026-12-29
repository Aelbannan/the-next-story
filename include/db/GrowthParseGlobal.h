#pragma once
#ifndef DB_GROWTHPARSEGLOBAL_H
#define DB_GROWTHPARSEGLOBAL_H

#include "atn/ParseTree.h"

namespace db {

// Formula of the growth table; knows one variable besides the numbers. sizeof 0x1C, on the stack in
// db::LoadGrowthCurve, where the constructor is inlined. Primary vtable 0x80783090.
class GrowthParseGlobal : public atn::ParseTree {
public:
    GrowthParseGlobal() : mLevel(0) {}
    virtual ~GrowthParseGlobal();                         // slot 0, 0x8020FB6C
    virtual atn::BaseNode* CreateLeaf(const char* text);  // slot 1, 0x8020F7D0

    float* mLevel;  // +0x18: value of the variable "Level"
};

}  // namespace db

#endif  // DB_GROWTHPARSEGLOBAL_H
