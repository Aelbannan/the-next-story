#pragma once
#ifndef ENEMYMANAGER_H
#define ENEMYMANAGER_H

#include "CharaManager.h"
#include "atn/MindowsScopePtr.h"

// sizeof 0x60 (allocation in 0x80334B38). Primary vtable 0x807890F8, instance pointer 0x8087F408.
// Execute, Draw and slot 5 are inherited from CharaManager<EnemyTask>.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class EnemyManager : public CharaManager<EnemyTask> {
public:
    static EnemyManager* SetTask(atn::Task* parent);  // 0x80334B38; the name follows ChaseManager

    explicit EnemyManager(atn::Task* parent);
    virtual ~EnemyManager();  // 0x80334BCC
    virtual bool Query();     // 0x80334C5C

    atn::MindowsFolder* GetFolder() { return mDebugFolder; }  // inlined at 0x803C0E44; the name is descriptive

    // 0x801A03E0 where it is not inlined, name in LastWorld_tools.rso, assigned by elimination
    static EnemyManager* Order() { return instance_; }
    static EnemyManager* instance_;  // 0x8087F408

private:
    atn::MindowsScopePtr mFolder;      // +0x54
    atn::MindowsFolder* mDebugFolder;  // +0x58, folder returned by CreateFolder("EnemyManager")
    int mUnk5C;                        // +0x5C, not initialised, never used
};

#endif  // ENEMYMANAGER_H
