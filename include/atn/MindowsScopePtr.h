#pragma once
#ifndef ATN_MINDOWSSCOPEPTR_H
#define ATN_MINDOWSSCOPEPTR_H

#include "atn/Mindows.h"

namespace atn {

// Owns one debug-menu folder and removes it from the Mindows tree on destruction. sizeof 4.
// Names from LastWorld_tools.rso: __ct__, __dt__, CreateFolder__Q23atn15MindowsScopePtrFPCc.
class MindowsScopePtr {
public:
    MindowsScopePtr() : mFolder(0) {}
    ~MindowsScopePtr() {
        if (mFolder != 0 && Mindows::instance_ != 0) {
            Mindows::instance_->DeleteParam(mFolder);
        }
    }

    // Adds a folder to the root of the menu; inlined at every use. Returns 0 if nothing was created
    // (0x804A21C0 in MarketTask::Query).
    MindowsFolder* CreateFolder(const char* name) {
        if (mFolder == 0 && Mindows::instance_ != 0) {
            mFolder = Mindows::instance_->mRoot.AddFolder(name);
            return mFolder;
        }
        return 0;
    }

    // The same with a parent folder; inlined in the gimmicks. Returns 0 if nothing was created.
    MindowsFolder* CreateFolder(MindowsFolder* parent, const char* name) {
        if (mFolder == 0 && parent != 0 && Mindows::instance_ != 0) {
            mFolder = parent->AddFolder(name);
            return mFolder;
        }
        return 0;
    }

private:
    MindowsFolder* mFolder;  // +0x00
};

}  // namespace atn

#endif  // ATN_MINDOWSSCOPEPTR_H
