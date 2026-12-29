#pragma once
#ifndef EM002_01BLACKSKELTON_H
#define EM002_01BLACKSKELTON_H

#include "EnemyTask.h"
#include "atn/EfpFile.h"
#include "std/vector.h"

class GimmickCommon;
class PlayerTask;

// sizeof 0x14E0 (operator new before 0x805A56DC). Constructor 0x802476D0, destructor 0x80247748, vtable 0x80783E48.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em002_01BlackSkelton : public EnemyTask {
public:
    // Values of mActionMode besides ACTION_MODE_NORMAL, other ones than those of CharaTask. Names descriptive, from the
    // functions that start and update them.
    enum { ACTION_MODE_APPEAR = 1, ACTION_MODE_DRAG = 2, ACTION_MODE_ENTER_COFFIN = 3, ACTION_MODE_VANISH = 4 };

    Em002_01BlackSkelton(atn::Task* parent, int charaId);

    virtual ~Em002_01BlackSkelton();                // slot 0  0x80247748
    virtual bool Query();                           // slot 1  0x802477FC
    virtual void Execute();                         // slot 2  0x802478C4
    virtual void Draw();                            // slot 3  0x80247C08
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13 0x80247C1C
    virtual void DamagedSub(AttackInfo& info);      // slot 14 0x80247C60

    // The names are descriptive.
    void SaveDraggedChara(CharaTask* chara);                        // 0x80247C68, name descriptive
    void UpdateSearch();                                            // 0x80247DA4, name descriptive
    void UpdateDrag();                                              // 0x80247FB0, name descriptive
    void UpdateEnterCoffin();                                       // 0x8024845C, name descriptive
    void StartAppearBefore(PlayerTask* chara, GimmickCommon* gimmick);  // 0x80248854, name descriptive
    void StartVanish(int damaged);  // 0x80248A4C, name descriptive

    // Inlined at the start of every action; the names are descriptive.
    void ChangeAction(int action);
    void StartWait();

    int mActionState;                          // +0x14B0, step of the action (0x80247FCC)
    int mUnk14B4;                              // +0x14B4, 0x80247838, only cleared
    PlayerTask* mDragTargetPlayer;             // +0x14B8, the character to drag away (0x802488B4)
    std::vector<PlayerTask*> mDraggedPlayers;  // +0x14BC, characters that were dragged before (0x80247E20)
    GimmickCommon* mCoffin;                    // +0x14C8, the coffin to drag to (0x802488B8)
    int mSearchTimer;                          // +0x14CC, frames until the next search (0x80247DF8)
    atn::EfpFile mUc023Efp;     // +0x14D0, constructed at 0x80247710
    // +0x14DC: tail padding or an unused member
};

#endif  // EM002_01BLACKSKELTON_H
