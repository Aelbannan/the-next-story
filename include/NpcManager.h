#pragma once
#ifndef NPCMANAGER_H
#define NPCMANAGER_H

#include "CharaManager.h"
#include "atn/MindowsScopePtr.h"
#include "boost/array.h"

// sizeof 0x78 (allocation in NpcManager::SetTask). Primary vtable 0x80794740, instance pointer 0x8087F890.
// Execute, Draw and slot 5 are inherited from CharaManager<NpcTask>.
// The names of the members are descriptive, unless a comment says something else.
class NpcManager : public CharaManager<NpcTask> {
public:
    explicit NpcManager(atn::Task* parent);
    virtual ~NpcManager();  // 0x80547878
    virtual bool Query();   // 0x80547908

    // Creates and returns instance_. Named like the functions of PlayerManager and NpcTask that do the same.
    static NpcManager* SetTask(atn::Task* parent);  // 0x805477CC
    void CreateNpcs();   // 0x80547984, name descriptive: creates the characters of mTpcs, except the fourth
    void DeleteNpcs();   // 0x80547A24, name descriptive: deletes the characters of mTpcs
    void DeleteOtherNpcs();  // 0x80547A88, name descriptive: deletes the other characters
    // 0x80547B58, name descriptive: not 0 while a character of mTpcs is loading, freezes the loaded ones
    int IsNpcsLoading();

    atn::MindowsFolder* GetFolder() { return mMindowsFolder; }  // inlined at 0x803C0820; the name is descriptive

    static NpcManager* GetInstance() { return instance_; }  // 0x8052C658, name descriptive
    static NpcManager* instance_;  // 0x8087F890

private:
    atn::MindowsScopePtr mFolder;        // +0x54
    atn::MindowsFolder* mMindowsFolder;  // +0x58, folder returned by CreateFolder
    boost::array<NpcTask*, 6> mTpcs;     // +0x5C, filled by CreateNpcs (the fourth stays 0), deleted by DeleteNpcs
};

#endif  // NPCMANAGER_H
