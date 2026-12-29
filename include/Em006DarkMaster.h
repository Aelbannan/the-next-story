#pragma once
#ifndef EM006DARKMASTER_H
#define EM006DARKMASTER_H

#include "SpecialEnemyBase.h"
#include "atn/EfpFile.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"

class Em312DarkServant;

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1518 (operator new before 0x805A5BBC). Constructor 0x8025457C, destructor 0x80254648, vtable 0x807844E8.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em006DarkMaster : public SpecialEnemyBase {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_IDLE = 6,
        ACTION_MODE_BATTLE = 7,
        ACTION_MODE_WARP = 8,
        ACTION_MODE_DOWN = 9     // without servants
    };
    Em006DarkMaster(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em006DarkMaster();                 // slot 0  0x80254648
    virtual bool Query();                       // slot 1  0x802546CC
    virtual void Execute();                     // slot 2  0x802548C8
    virtual void Draw();                        // slot 3  0x80254B94
    virtual void DamagedSub(AttackInfo& info);  // slot 14 0x80254C9C
    virtual void StartIdle();                   // slot 61 0x80254F24
    virtual void SetActionMode(int mode);       // slot 62 0x80254F6C
    virtual void UpdateActionMode();            // slot 63 0x80255224
    virtual void UpdateAction();                // slot 64 0x80255458
    virtual int PreDamaged(AttackInfo& info);  // slot 65 0x80254B98

    // The names are descriptive.
    // 0x80254808, name descriptive: goes through the cells of the text file, keeps nothing
    void ReadTextFile(const char* str, unsigned int len);
    // 0x802549C8, name descriptive: counts the active servants; ACTION_MODE_DOWN without any
    void CountServants();

    // Inlined in Em312DarkServant (0x8030E5C8); the name is descriptive.
    atn::static_vector<Em312DarkServant*, 8>& GetServants() { return mServants; }

    int mActiveServantCount;                             // +0x14D4, active servants counted by CountServants
    atn::static_vector<Em312DarkServant*, 8> mServants;  // +0x14D8, filled by Query; capacity up to the next member
    atn::Vector3 mWarpPosition;                          // +0x14FC, position to warp to in ACTION_MODE_WARP
    atn::EfpFile mUnk1508;                               // +0x1508, constructed at 0x802545B8, never used
    // +0x1514: tail padding or an unused member
};

#endif  // EM006DARKMASTER_H
