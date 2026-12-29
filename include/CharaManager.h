#ifndef CHARAMANAGER_H
#define CHARAMANAGER_H

#include "CharaTask.h"
#include "EnemyTask.h"
#include "NpcTask.h"
#include "PlayerTask.h"
#include "atn/Task.h"

// Each character task links to the next task of its manager: NpcTask derives from CharaTask directly,
// PlayerTask and EnemyTask through BattleCharaTask.
template <typename T>
class CharaManager : public atn::Task {
public:
    typedef T Chara;  // the name is descriptive

    explicit CharaManager(atn::Task* parent);
    virtual ~CharaManager() {}
    virtual bool Query() { return IsChildTaskAllQueried(); }
    virtual void Execute();
    virtual void Draw();
    virtual void StartAll();  // name descriptive

    void AddChara(T* task);
    void RemoveChara(T* task);
    void DeleteAll();
    T* GetCharaBottom();
    T* FindByCharaId(int value);
    T* FindByScriptId(int value);
    T* GetIndexChara(int index);
    T* FindByPlayerType(int playerType);

    // The names of GetCharaTop and GetCharaBottom are in LastWorld_tools.rso.
    T* GetCharaTop() { return mHead; }
    int GetCount() const { return mCount; }

    // Number for a new character, from 1 to 100000. Inlined in the constructors and SetTask functions
    // (0x8054A54C player, 0x80547CB0 npc, 0x8035B5D4 and 0x8035B6D8 enemy); the name is descriptive.
    int GetNewId() {
        mLastId++;
        if (mLastId > 100000) {
            mLastId -= 100000;
        }
        return mLastId;
    }

protected:
    T* mHead;                // +0x48
    unsigned int mCount;     // +0x4C
    int mLastId;             // +0x50, last number given by GetNewId
};

#endif  // CHARAMANAGER_H
