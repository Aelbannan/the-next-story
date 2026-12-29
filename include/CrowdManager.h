#pragma once
#ifndef CROWDMANAGER_H
#define CROWDMANAGER_H

#include "CrowdSimulation.h"
#include "atn/MindowsScopePtr.h"
#include "atn/SimpleArray.h"
#include "atn/Task.h"
#include "atn/Vector3.h"

// Makes characters of the people of the CrowdSimulation that are near the camera and removes them again.
// sizeof 0x98 (allocation in CrowdManager::SetTask). Vtable 0x807829E0. The class and sInstance are in
// LastWorld_tools.rso. The names of the members are descriptive, unless a comment says something else.
class CrowdManager : public atn::Task {
public:
    CrowdManager(atn::Task* parent, atn::SimpleArray<gs::AiUnit>* types, int npcNum);  // 0x801EA534
    virtual ~CrowdManager();                                                        // slot 0 0x801EA874
    virtual bool Query();                                                           // slot 1 0x801EA920
    virtual void Execute();                                                         // slot 2 0x801EA924
    virtual void Draw();                                                            // slot 3 0x801EAB24

    static CrowdManager* SetTask(atn::Task* parent, atn::SimpleArray<gs::AiUnit>* types, int npcNum);  // 0x801EA4B0

    void SetPosition(const atn::Vector3& position) { mPosition = position; }  // inlined at 0x803C10D8; descriptive name
    void CreateFirstNpcs();           // 0x801EB078, name descriptive: spawns the initial crowd
    void SetNpcsVisible(int enable);  // 0x801EB8C0, name descriptive: shows or hides crowd NPCs

    static CrowdManager* sInstance;  // 0x8087F128

private:
    void AddNpc();                                     // 0x801EB188, name descriptive: makes one more character
    void RemoveNpc(CrowdSimulation::Person* person);   // 0x801EB7C4, name descriptive: removes one character

    atn::Vector3 mPosition;               // +0x48, point that the camera looks at
    float mInner;                         // +0x54, debug label "Inner", 220
    float mOuter;                         // +0x58, debug label "Outer", 300
    float mKill;                          // +0x5C, debug label "Kill", 330
    int mLimit;                           // +0x60, debug label "Limit"
    int mNpcNum;                          // +0x64, present number of its characters
    int mSizeMax;                         // +0x68, debug label "SizeMax"
    int mSizeMin;                         // +0x6C, debug label "SizeMin"
    int mNpcSizeMax;                      // +0x70, debug label "NpcSizeMax", 100
    int mTpcSize;                         // +0x74, debug label "TpcSize", number of other NPCs
    int mIsFirst;                         // +0x78, 1 until CreateFirstNpcs: near people become characters, too
    atn::SimpleArray<gs::AiUnit>* mTypes;  // +0x7C, owned by the scene
    int mSceneNpcNum;                     // +0x80, GameScene::mNpcNum, only set by the constructor
    atn::SimpleArray<unsigned int> mTypeNums;      // +0x84, one for every type
    int mDebug;                           // +0x8C, debug label "Debug"
    atn::MindowsScopePtr mFolder;         // +0x90
};

#endif  // CROWDMANAGER_H
