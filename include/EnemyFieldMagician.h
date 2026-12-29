#pragma once
#ifndef ENEMYFIELDMAGICIAN_H
#define ENEMYFIELDMAGICIAN_H

#include "EnemyTask.h"
#include "atn/ColliObject.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/static_vector.h"

namespace gs {
struct NpcSetPoint;
struct WarpPoint;
}  // namespace gs

// Magician with a field around him that stops attacks. sizeof 0x1668 (operator new before 0x805A60D0).
// Constructor 0x8032C52C, destructor 0x8032DDD0, vtable 0x80788D20.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class EnemyFieldMagician : public EnemyTask {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum { ACTION_MODE_FIELD_START = 6, ACTION_MODE_FIELD = 7, ACTION_MODE_WARP = 8, ACTION_MODE_APPEAR = 9 };

    EnemyFieldMagician(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~EnemyFieldMagician() {}                // slot 0  0x8032DDD0
    virtual bool Query();                           // slot 1  0x8032C850
    virtual void Execute();                         // slot 2  0x8032CBFC
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13 0x8032D5EC
    virtual void DamagedSub(AttackInfo& info);      // slot 14 0x8032DAA0
    virtual bool IsEnableKyoro() const;             // slot 47 0x8032DDC8

private:
    void ReadParameter();  // 0x8032C964, name descriptive: reads the settings
    void UpdateField();  // 0x8032CF10, name descriptive: ends the weak time and moves the shapes of the field
    void UpdateFieldStart();  // 0x8032D1F4, name descriptive: ACTION_MODE_FIELD_START
    void AppearAtNextPoint();  // 0x8032D48C, name descriptive

    // Always inlined; the names are descriptive.
    void SetFieldColli(bool field, bool weak);
    void PlayFieldEfp(int index);
    void StopFieldSound();
    void SetLocalFlagOnce(int flag);

    atn::ColliObject mFieldColli[2];   // +0x14B0, shapes of the whole and of the weak field; flag 1: in use
    atn::EfpFile mFieldEfps[4];        // +0x15C0, the field: start, weak, break, whole again;
                                       // also the key of the effects
    atn::EfpFile mBs007aEfp;           // +0x15F0, effect of a warp
    atn::EffFile mBu040g01Eff;         // +0x15FC, effect of an attack that hits the field
    int mFieldActive;                  // +0x1608, 1 while there is a field
    int mWeakFieldTimer;               // +0x160C, frames until the weak field is whole again
    int mFieldTimer;                   // +0x1610, frames in ACTION_MODE_FIELD
    int mWarpPointIndex;               // +0x1614, index of the next point in mWarpPoints
    int mWarpAfterDamage;              // +0x1618, 1 after a damage: warps before the next field
    atn::LH_Binary mParamFile;         // +0x161C, settings file
    const gs::NpcSetPoint* mSetPoint;  // +0x1624, the point of the constructor

    // Named after the entries of the settings file, see EnemyFieldMagician::ReadParameter.
    int mFieldWeakTime;                                       // +0x1628
    atn::static_vector<const gs::WarpPoint*, 8> mWarpPoints;  // +0x162C
    int mWarpPointLoop;                                       // +0x1650
    int mFieldExecuteLocalFlag;                               // +0x1654
    int mFieldWeakLocalFlag;                                  // +0x1658
    int mFieldBreakLocalFlag;                                 // +0x165C
    int mFieldUnuseLocalFlag;                                 // +0x1660
    // +0x1664: tail padding or an unused member
};

#endif  // ENEMYFIELDMAGICIAN_H
