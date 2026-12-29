#pragma once
#ifndef CROWDSIMULATION_H
#define CROWDSIMULATION_H

#include "atn/MindowsScopePtr.h"
#include "atn/SimpleArray.h"
#include "atn/Task.h"
#include "atn/Vector3.h"

class NpcTask;

namespace gs {

// One kind of people in the crowd of a scene, sizeof 0x20. The name is in LastWorld_tools.rso, whose debug symbols have
// SimpleArray<gs::AiUnit> between the InteractionPointConnect and the ConstrainModel of the GameScene. The names of the
// members are descriptive.
struct AiUnit {
    AiUnit()
        : mCharaId(0), mAiNo(0), mNum(0), mUnk0C(0.0f), mMoveSpeed(0.0f), mAreaID(0), mChapterMin(0), mChapterMax(0) {}

    int mCharaId;             // +0x00, the debug text calls it "Chara"
    int mAiNo;                // +0x04, number in the scene file
    unsigned int mNum;        // +0x08, number of people
    float mUnk0C;             // +0x0C, only set by the constructor
    float mMoveSpeed;         // +0x10, speed of the walk
    int mAreaID;              // +0x14, area in which they walk, becomes CharaAIData::mAreaID
    int mChapterMin;          // +0x18, first GameTask::mChapterNo that shows this kind, negative for always
    int mChapterMax;          // +0x1C, last one
};

}  // namespace gs

// The people of the crowd that walk around; the CrowdManager turns the near ones into characters. Child of the
// CrowdManager. sizeof 0x1640 (allocation in CrowdSimulation::SetTask). Vtable 0x80782A18.
// The names of the members are descriptive, unless a comment says something else.
class CrowdSimulation : public atn::Task {
public:
    // sizeof 0x34. The empty constructor is 0x801EBD7C.
    struct Person {
        Person() {}

        int mTypeNo;              // +0x00, index in mTypes
        int mPoint;               // +0x04, point index (0x801EAEAC, 0x801EB844): debug text "Point: %3d to %3d"
        int mDestPoint;           // +0x08, point index (0x801EAEAC, 0x801EB848): debug text "Point: %3d to %3d"
        atn::Vector3 mPosition;   // +0x0C
        atn::Vector3 mDPos;       // +0x18
        atn::Vector3 mDirection;  // +0x24, direction of the walk
        NpcTask* mNpc;            // +0x30, spawned NPC (0x801EB77C, 0x801EB7EC)
    };

    CrowdSimulation(atn::Task* parent, atn::SimpleArray<gs::AiUnit>* types);  // 0x801EB9B0
    virtual ~CrowdSimulation();                                              // slot 0 0x801EBD80
    virtual bool Query();                                                    // slot 1 0x801EBE34
    virtual void Execute();                                                  // slot 2 0x801EBE38
    virtual void Draw();                                                     // slot 3 0x801EC154

    static CrowdSimulation* SetTask(atn::Task* parent, atn::SimpleArray<gs::AiUnit>* types);  // 0x801EB93C

    bool LoadFile(const char* name);  // removed by the linker, the name is descriptive

    static CrowdSimulation* sInstance;  // 0x8087F130, name inferred from CrowdManager

    atn::SimpleArray<Person>& GetPersons() { return mPersons; }
    int GetPersonNum() const { return mPersons.size(); }  // inlined in CrowdManager::Draw, name descriptive

private:
    int mFileSize;                      // +0x48, size of the data in mFileData
    unsigned char mFileData[0x15E0];    // +0x4C, contents of the file
    atn::SimpleArray<Person> mPersons;  // +0x162C
    atn::SimpleArray<gs::AiUnit>* mTypes;  // +0x1634, owned by the scene
    atn::MindowsScopePtr mFolder;       // +0x1638
};

#endif  // CROWDSIMULATION_H
