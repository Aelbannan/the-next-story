#pragma once
#ifndef ATN_MINDOWS_H
#define ATN_MINDOWS_H

#include "atn/MindowsFolder.h"

namespace atn {

class Task;

// The debug menu. sizeof 0xF4 (0x80089620). The names of the class, instance_ and DeleteParam are in
// LastWorld_tools.rso.
class Mindows {
public:
    explicit Mindows(Task* task);  // inlined in Create

    static void Create(Task* task);            // 0x80089620, does nothing if there is one; the name is descriptive
    int IsOpen() const { return mIsOpen; }  // inlined, name in LastWorld_tools.rso
    static void SetDebugMenu();                // removed by the linker, the name is descriptive
    void DeleteParam(MindowsCommon* param);    // 0x800897D8

    static Mindows* instance_;  // 0x8087EF10

    Task* mTask;          // +0x00
    int mIsOpen;          // +0x04, only set by the constructor
    int mField08;         // +0x08, only set by the constructor
    int mField0C;         // +0x0C, only set by the constructor
    MindowsFolder mRoot;  // +0x10
    MindowsFolder mTemp;  // +0x74, returned by AddFolder when there is no memory
    float mFieldD8;       // +0xD8, only set by the constructor
    float mFieldDC;       // +0xDC, only set by the constructor
    float mFieldE0;       // +0xE0, only set by the constructor
    float mFieldE4;       // +0xE4, only set by the constructor
    int mFieldE8;         // +0xE8, only set by the constructor
    int mFieldEC;         // +0xEC, only set by the constructor
    int mFieldF0;         // +0xF0, only set by the constructor
};

}  // namespace atn

#endif  // ATN_MINDOWS_H
