#ifndef GIMMICKMANAGER_H
#define GIMMICKMANAGER_H

#include "atn/MindowsScopePtr.h"
#include "atn/SimpleArray.h"
#include "atn/SimpleVector.h"
#include "atn/Task.h"
#include "atn/Vector3.h"
#include "atn/static_string.h"

namespace gmk {

// One row of "/database/gimmick/%s_se.csv", filled by GimmickManager::AddSeTable. sizeof 0x4C (0x803EEB38).
struct SeTable {
    SeTable()
        : mGimmickId(0),
          mOldState(0),
          mState(0),
          mFrame(0),
          mName(),
          mOffset(0.0f, 0.0f, 0.0f),
          mVolume(1.0f),
          mNodeCrc(0),
          mFlags(0),
          mDistance(0) {}
    ~SeTable() {}  // 0x803EDF7C

    // Bits of mFlags, tested in GimmickStateCommand::Execute. The names are descriptive.
    enum Flag {
        FLAG_2D = 0x1,          // without a position
        FLAG_LOOP = 0x2,        // stopped with the state
        FLAG_FADE_IN = 0x4,
        FLAG_PITCH_UP = 0x8,
        FLAG_PITCH_DOWN = 0x10,
        FLAG_KEEP = 0x20        // goes on in the next state
    };

    int mGimmickId;                       // +0x00
    int mOldState;                        // +0x04, only after this state, 0 for all
    int mState;                           // +0x08
    int mFrame;                           // +0x0C, frame of the state in which the sound starts
    atn::static_string<32, char> mName;   // +0x10, sound
    atn::Vector3 mOffset;                 // +0x30
    float mVolume;                        // +0x3C
    unsigned int mNodeCrc;                // +0x40, CRC of the node name
    unsigned int mFlags;                  // +0x44, Flag
    unsigned int mDistance;               // +0x48, argument of SoundHandle::SetSoundRange
};

}  // namespace gmk

class CharaTask;
class GimmickCommon;

// sizeof 0x90 (allocation in GimmickManager::SetTask). Constructor 0x803EE024, instance pointer 0x8087F4A0.
// The names of the members are descriptive, unless a comment says something else.
class GimmickManager : public atn::Task {
public:
    explicit GimmickManager(atn::Task* parent);
    virtual ~GimmickManager();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();

    static GimmickManager* SetTask(atn::Task* parent);  // 0x803EDFBC, creates and returns instance_
    void Start(const atn::Task* parent);                // 0x803EE374
    void AddGimmick(GimmickCommon* gimmick);            // 0x803EE3F0, name descriptive, adds it to the list
    void RemoveGimmick(GimmickCommon* gimmick);         // 0x803EE41C, name descriptive, removes it from the list
    // 0x803EE45C, name descriptive: does an active reinforce point bring this summoned enemy back
    bool HasReinforcePoint(const CharaTask* chara);
    void PauseAll();                                    // 0x803EE514, name descriptive, calls Pause on every gimmick
    void ResumeAll();                                   // 0x803EE560, name descriptive, calls Resume on every gimmick
    void LoadSeTable(int mapType, int mapId, int mapSubId);  // 0x803EE5AC
    // 0x803EE7FC, name descriptive, callback of LoadSeTable
    void AddSeTable(const gmk::SeTable& data) { mSeTable.push_back(data); }
    GimmickCommon* FindGimmick(int id, int no);         // 0x803EEE10, name descriptive
    // 0x803EEE44, name descriptive, debug-menu folder of a gimmick kind
    atn::MindowsFolder* GetMindowsFolder(int kind);

    // 0x80279790, name in LastWorld_tools.rso, assigned by elimination
    static GimmickManager* Order() { return instance_; }
    // inlined in GimmickStateCommand::Execute, descriptive
    const atn::SimpleVector<gmk::SeTable>& GetSeTable() const { return mSeTable; }
    GimmickCommon* GetHead() const { return mHead; }  // 0x80279788, inlined in 0x802EB1F4, name descriptive

    static GimmickManager* instance_;  // 0x8087F4A0

private:
    GimmickCommon* mHead;                        // +0x48
    unsigned int mCount;                                 // +0x4C
    int mSeTableMapType;                                 // +0x50, arguments of the last LoadSeTable call
    int mSeTableMapId;                                   // +0x54
    int mSeTableMapSubId;                                // +0x58
    atn::SimpleVector<gmk::SeTable> mSeTable;            // +0x5C
    atn::Task* mLoadSeTableTask;                         // +0x68, a LoadSeTableTask (0x803EEB78)
    int mSeTableLoading;                                 // +0x6C
    atn::MindowsScopePtr mFolder;                        // +0x70
    atn::MindowsFolder* mMindowsFolder;                  // +0x74, folder returned by CreateFolder
    atn::SimpleArray<atn::MindowsFolder*> mKindFolders;  // +0x78, 68 folders "gm%03d", created on demand
    GimmickCommon* mSavePoint;                   // +0x80, gimmick with id 63000
    GimmickCommon* mDropItem;                    // +0x84, gimmick with id 18000
    int mState;                                    // +0x88
    int mUnk8C;                                    // +0x8C, not initialised, never used
};

#endif  // GIMMICKMANAGER_H
