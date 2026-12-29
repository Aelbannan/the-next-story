#pragma once
#ifndef EM005DOPPELGANGER_H
#define EM005DOPPELGANGER_H

#include "EnemyTask.h"
#include "GameScene.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"

class CopyRobotTask;

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1558 (operator new before 0x805A5A50). Constructor 0x80250A24, destructor 0x80250D90, vtable 0x807843B8.
// A member typed int that is only ever cleared or tested may be a pointer or a flag; addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em005DoppelGanger : public EnemyTask {
public:
    // Values of mMirrorState. Names descriptive.
    enum { MIRROR_STATE_INSIDE = 0, MIRROR_STATE_COMES_OUT = 1, MIRROR_STATE_OUTSIDE = 2, MIRROR_STATE_DEAD = 3 };
    // Values of mActionMode from 6 on. Names descriptive, from the functions that start and update them.
    enum {
        ACTION_MODE_AFTER_COUNTER = 6,  // CH_SK01B
        ACTION_MODE_SWAP_PLACE = 8,     // UpdateSwapPlace
        ACTION_MODE_THROW = 9,          // ControlThrow
        ACTION_MODE_DAMAGED = 10,
        ACTION_MODE_COPY_IN_AREA = 11   // mCopyRobotInAreaTimer
    };
    Em005DoppelGanger(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em005DoppelGanger();                   // slot 0  0x80250D90
    virtual bool Query();                           // slot 1  0x80250ECC
    virtual void Execute();                         // slot 2  0x80251344
    virtual void Draw();                            // slot 3  0x80252A84
    virtual void Damaged(AttackInfo& info, int unused);  // slot 13 0x80252A90
    virtual void DamagedSub(AttackInfo& info);      // slot 14 0x80252C40
    virtual void SetDead();                         // slot 15 0x80252E48
    virtual void UpdateDamageSphere();              // slot 19 0x802529CC
    virtual void ControlDeadNpc();                  // slot 58 0x80253684

    // These four are inlined in Execute, the names are descriptive.
    void ControlAttackSetup();
    void ControlThrow();
    void PlayTargetOutEfp();
    void UpdateHate();
    void SelectNextAction();  // 0x80252E6C, name descriptive
    void UpdateMirror();  // 0x802531F4, name descriptive
    int GetMirrorState() const { return mMirrorState; }  // inlined in Execute: two compares that are not joined
    void UpdateAttack();  // 0x80253884, name descriptive
    void UpdateSwapPlace();  // 0x80253C9C, name descriptive
    void SetMindows();  // removed by the linker, see the source

    // Inlined at every use; the names are descriptive.
    void ResetAction(int action);
    void ChangeAction(int action);
    void StartMotion(int motionNo, int force, float speed);
    void ChangeState(int state);
    void PlayTargetEfp();  // inlined in Em005DoppelGanger::SelectNextAction
    void ControlMove();

    int mUnk14B0;                   // +0x14B0, 0x80250A5C, only set by the constructor
    int mUnk14B4;                   // +0x14B4, 0x80250A60, only cleared
    int mActionTimer;               // +0x14B8, 0x80250A64, frames since the start of the action, never read
    int mMirrorState;               // +0x14BC, MIRROR_STATE_ (0x80251B30)
    int mNextActionTimer;           // +0x14C0, frames until the next action (0x80252E98)
    int mActionChosen;              // +0x14C4, 0x80250A70
    atn::EfpFile mCm007Efp;         // +0x14C8, constructed at 0x80250A74
    atn::EfpFile mCm007Efp2;        // +0x14D4, constructed at 0x80250A7C
    atn::EfpFile mBs024aEfp;        // +0x14E0, constructed at 0x80250A84
    atn::EfpFile mBs038aEfp;        // +0x14EC, constructed at 0x80250A8C
    int mDstCopyRobotId;            // +0x14F8, "DstCopyRobotId" (0x80251194)
    CopyRobotTask* mCopyRobot;      // +0x14FC, 0x802511A8
    int mSrcCopyCharaId;            // +0x1500, "SrcCopyCharaId" (0x8025114C)
    CharaTask* mCopySource;         // +0x1504, 0x80250AA4
    atn::LH_Binary mParamFile;      // +0x1508, constructed at 0x80250AA8
    int mUnk1510;                   // +0x1510, 0x80250AF0, only set by the constructor
    int mUnk1514;                   // +0x1514, 0x80250AF4, only cleared
    int mAfterCounterRequest;       // +0x1518, the next action is ACTION_MODE_AFTER_COUNTER; nothing sets it
    int mIsFirstFrame;              // +0x151C, 0x80250ADC
    int mSwapHitCount;              // +0x1520, 0x80250AFC: hits with a reaction since the last swap of the places
    int mSwapHitMax;                // +0x1524, 0x80250AE4
    const gs::WarpPoint* mJumpPoint;  // +0x1528, "JumpPoint" (0x802510AC)
    const gs::WarpPoint* mWarpPoint;  // +0x152C, "WarpPoint" (0x80251120)
    atn::Vector3 mMirrorAreaCenter;  // +0x1530, center of the area on the mirror, also the key of its effect
    float mMirrorAreaRadius;         // +0x153C, radius of that area
    int mMirrorAreaTimer;            // +0x1540, frames that the area stays (0x80251868)
    int mCopyRobotInAreaTimer;       // +0x1544, frames that the copy robot was in the area (0x8025156C)
    int mIsRobotInMirror;            // +0x1548, 0x80250B10: the copy robot stands in the area of the mirror
    int mCopyRobotInArea;            // +0x154C, 0x80250B14
    atn::MindowsScopePtr mMindows;   // +0x1550, destroyed at 0x80250DFC
    int mDebugDisp;                  // +0x1554, debug label "DebugDisp", only cleared (0x80250B1C)
};

#endif  // EM005DOPPELGANGER_H
