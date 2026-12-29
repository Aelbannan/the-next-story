#pragma once
#ifndef MENULOADTASK_H
#define MENULOADTASK_H

#include "CampSaveLoad.h"

class GameLoadBackground;
class GameLoadTask;

// sizeof 0x4D0. Creator 0x80117914 with the constructor inlined in it, destructor 0x80117A48, vtable 0x80779FA0.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
class MenuLoadTask : public CampSaveLoad {
public:
    MenuLoadTask(atn::Task* parent, GameLoadTask* loadTask, GameLoadBackground* background);
    virtual ~MenuLoadTask();  // slot 0, 0x80117A48

    // 0x80117914
    static MenuLoadTask* SetTask(atn::Task* parent, GameLoadTask* loadTask, GameLoadBackground* background);

    static MenuLoadTask* instance_;  // 0x8087F06C, name from LastWorld_tools.rso
};

#endif  // MENULOADTASK_H
